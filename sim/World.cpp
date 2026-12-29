#include "sim/World.h"

#include "sim/Systems.h"

#include "mealkit/core/Hash.h"
#include "mealkit/core/Log.h"
#include "mealkit/core/Profile.h"

#include <algorithm>
#include <cstring>

namespace racing {
namespace {

using mealkit::physics::BodyDesc;
using mealkit::physics::Motion;
namespace scene = mealkit::scene;

// The scene's static collision (boxes, model hulls, terrain), the track and the match area
void loadScene(World& world, const scene::Scene& level, mealkit::asset::ModelCache& models) {
    for (const scene::Entity& e : level.entities) {
        if (e.is(scene::kTypeSolid)) {
            BodyDesc d;
            d.motion = Motion::Static;
            d.position = e.position;
            d.rotation = e.rotation;
            d.friction = world.tuning.solidFriction;
            const mealkit::asset::Model* model = e.model.empty() ? nullptr : models.get(e.model);
            if (model) {
                std::vector<Vec3> points;
                points.reserve(model->hullPoints.size());
                for (const Vec3& p : model->hullPoints) points.push_back({p.x * e.scale.x, p.y * e.scale.y, p.z * e.scale.z});
                world.physics.createConvexHull(points.data(), static_cast<u32>(points.size()), d);
            } else {
                world.physics.createBox(e.scale * 0.5f, d);
            }
        } else if (e.is(scene::kTypeTerrain)) { // heightmap (rotation ignored: terrain is axis-aligned)
            const mealkit::asset::Terrain* terrain = models.terrain(scene::terrainFile(e));
            if (!terrain) continue;
            const mealkit::asset::Heightmap& map = terrain->map;
            std::vector<f32> heights;
            mealkit::asset::terrainHeights(map, e.scale.y, heights);
            BodyDesc d;
            d.position = e.position;
            d.friction = world.tuning.solidFriction;
            const f32 cells = static_cast<f32>(map.size - 1);
            world.physics.createHeightField(heights.data(), map.size, e.scale * -0.5f, e.scale.x / cells, e.scale.z / cells, d);
        } else if (e.is<MatchArea>()) {
            world.bottom = scene::areaBounds(e).min.y;
        }
    }
    Track settings;
    if (!readTrack(level, world.track, settings)) MEALKIT_WARN("Scene has no Track with a closed path - everyone can drive, but there is no race");
    world.laps = std::max(settings.laps, 1u);
    world.trackWidth = settings.width;
    world.physics.optimize();
}

} // namespace

bool readTrack(const scene::Scene& flatScene, scene::ScenePath& path, Track& settings) {
    path = {};
    for (const scene::Entity& e : flatScene.entities)
        if (e.is<Track>()) {
            settings = scene::readObject<Track>(e);
            break; // one race per scene: the first
        }
    for (const scene::Entity& e : flatScene.entities)
        if (e.is(scene::kTypePath) && !settings.path.empty() && e.name == settings.path) path = scene::readPath(e);
    if (!path.closed) path = {};
    return path.valid();
}

void World::reset(u64 seed, u32 playerCount, const Tuning& tuningValue, const mealkit::sim::Table<VehicleKind>& vehicleTable,
                  const std::vector<u32>& playerVehicles, const scene::Scene& level, mealkit::asset::ModelCache& models, u32 tickRateValue,
                  const mealkit::systems::Composition& composition, const mealkit::sim::Table<FlowRow>& flowRows, u32 physicsThreads) {
    (void)seed; // nothing in a race is left to chance: the grid and the computer drivers are the same every time
    physics.init(1024, physicsThreads);
    tickRate = tickRateValue ? tickRateValue : 30u;
    tickDt = 1.0f / static_cast<f32>(tickRate);
    tuning = tuningValue;
    vehicles = vehicleTable;
    physics.setContactEvents(tuning.impactSpeed, tuning.impactsPerTick);
    physics.setGravity(tuning.gravity);
    track = {};
    laps = 1;
    state = WorldState{};
    events.clear();
    std::vector<std::string> problems;
    std::vector<const char*> kinds = {"Racer"};
    addSceneKinds(kinds);
    systems.stepByGame({"matchflow"}); // updateMatch steps it where the match rule sits among the others
    if (!systems.setup(composition, kinds, state.parts, problems) || !systems.setFlow(flowRows, problems))
        for (const std::string& problem : problems) MEALKIT_ERROR("%s", problem.c_str());

    // Fixed body creation order: scene, then the cars
    loadScene(*this, level, models);
    placeSceneParts(*this, level);
    state.playerCount = playerCount;
    for (u32 i = 0; i < playerCount; ++i)
        state.slots[i].vehicle = i < playerVehicles.size() && playerVehicles[i] < vehicles.size() ? playerVehicles[i] : 0u;
    createRacers(*this);
    state.racers.endTick();
    systems.sync(state.parts, "Racer", state.racers, state.tick);
    startMatch(*this);
    events.clear();
}

void World::setTuning(const Tuning& value) {
    tuning = value;
    physics.setGravity(tuning.gravity);
}

void World::step(const mealkit::session::TickInputs& tickInputs) {
    MEALKIT_ZONE("World::step");
    for (u32 i = 0; i < state.playerCount; ++i) std::memcpy(&inputs[i], tickInputs.players[i].bytes, sizeof(GameInput));
    events.clear();
    systems.clearEvents();

    applyCommands(*this, tickInputs);
    updateMatch(*this); // waiting -> countdown -> race -> result -> results screen
    driveRacers(*this);
    physics.step(tickDt, 2); // 2 physics substeps per tick
    for (const mealkit::physics::ContactEvent& c : physics.contacts()) events.push(makeEvent(EventKind::Impact, kNoPlayer, c.point, c.speed));
    senseRacers(*this);
    u32 everyone[kMaxRacers + mealkit::session::kMaxPlayers]; // every car with where it is: who is in a zone, and the target All of flow rows
    Vec3 positions[kMaxRacers + mealkit::session::kMaxPlayers];
    u32 visitors = 0;
    for (auto [id, racer] : state.racers)
        if (visitors < std::size(everyone)) everyone[visitors] = id.slot, positions[visitors++] = racer.position;
    systems.setVisitors("Racer", everyone, positions, visitors);
    const MatchPhase phase = matchFlow(state).phase;
    systems.step(state.parts, state.tick); // module systems and flow rows, in the order of assets/game.compose
    onPhaseChange(*this, phase);           // a flow row can end the race (matchflow.finishRound)
    state.racers.endTick([this](Racer& racer) { vehicle::remove(physics, racer.drive); });
    systems.sync(state.parts, "Racer", state.racers, state.tick);
    ++state.tick;
}

u64 World::hash() const {
    mealkit::Hasher h;
    mealkit::reflect::hashStruct(mealkit::reflect::typeOf<WorldState>(), &state, h);
    physics.hashState(h);
    return h.value;
}

} // namespace racing

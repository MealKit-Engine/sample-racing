#include "view/Draw.h"

#include "mealkit/render/SceneLights.h"
#include "vehicle/view/VehicleView.h" // source module modules/vehicle

#include <algorithm>
#include <cmath>

using namespace mealkit;

namespace racing {

void Road::build(const scene::Scene& flatScene, const RoadLook& look) {
    pieces.clear();
    scene::ScenePath path;
    Track track;
    if (!readTrack(flatScene, path, track)) return;
    const f32 length = static_cast<f32>(path.length) / 1000.0f;
    const u32 count = std::max(3u, static_cast<u32>(length / std::max(look.piece, 0.5f)));
    const f32 step = length / static_cast<f32>(count), half = track.width * 0.5f;
    const auto at = [&](u32 i) { return static_cast<u32>(static_cast<u64>(path.length) * (i % count) / count); };
    constexpr f32 kThick = 0.04f; // on top of the ground; what lies higher is drawn over what lies lower
    const auto add = [&](Vec3 middle, f32 aside, f32 height, Vec3 along, Vec3 size, Color color) {
        const Vec3 right{along.z, 0.0f, -along.x};
        render::InstanceData piece;
        piece.position = middle + right * aside + Vec3{0.0f, height, 0.0f};
        piece.color = color.value;
        piece.rotation = quatFromAxisAngle({0, 1, 0}, std::atan2(along.x, along.z));
        piece.scale = size;
        pieces.push_back(piece);
    };
    for (u32 i = 0; i < count; ++i) {
        const Vec3 middle = scene::pathPoint(path, at(i)), along = trackDirection(path, at(i));
        const Vec3 before = trackDirection(path, at(i + count - 1)), after = trackDirection(path, at(i + 1));
        const f32 bend = std::asin(std::clamp(before.z * after.x - before.x * after.z, -1.0f, 1.0f)) / (2.0f * step); // to the right is positive
        const f32 stretch = std::abs(bend) * track.width; // the outer side of a bend is longer: pieces overlap instead of leaving gaps
        add(middle, 0.0f, 0.0f, along, {track.width, kThick, step * (1.0f + stretch)}, look.asphalt);
        const bool curbs = std::abs(bend) * look.curbRadius > 1.0f;
        for (const f32 side : {-1.0f, 1.0f}) {
            const f32 longer = step * (1.0f - side * bend * half) + 0.05f;
            if (curbs) add(middle, side * (half + look.curbWidth * 0.5f), 0.02f, along, {look.curbWidth, kThick, longer}, i % 2 ? look.curb : look.line);
            else add(middle, side * (half - look.lineWidth), 0.01f, along, {look.lineWidth, kThick, longer}, look.line);
        }
    }
    const Vec3 start = scene::pathPoint(path, 0), along = trackDirection(path, 0); // the checkered line
    constexpr u32 kSquares = 12;
    const f32 square = track.width / kSquares;
    for (u32 row = 0; row < 3; ++row)
        for (u32 i = 0; i < kSquares; ++i)
            add(start + along * (static_cast<f32>(row) * square), -half + (static_cast<f32>(i) + 0.5f) * square, 0.015f, along, {square, kThick, square},
                (row + i) % 2 ? look.line : Color::rgb(20, 20, 24));
}

void Road::draw(render::MeshId box, render::DrawList& out) const {
    for (const render::InstanceData& piece : pieces) out.add(box, piece);
}

void applyEnvironment(const scene::Scene& scene, asset::ModelCache& models, std::vector<render::PointLight>& lights,
                      std::vector<render::ReflectionProbe>& probes, render::FrameParams& frame) {
    const scene::Environment& env = scene.environment;
    frame.sunDirection = env.sunDirection;
    frame.sunColor = env.sunColor;
    frame.skyColor = env.skyColor;
    frame.groundColor = env.groundColor;
    frame.fogColor = env.fogColor;
    frame.fogDensity = env.fogDensity;
    frame.environment = models.environment(env.hdri);
    frame.environmentIntensity = env.hdriIntensity;
    frame.environmentRotation = env.hdriRotation * (kDetPi / 180.0f);
    frame.post = render::postParams(models, env.post);
    lights.clear();
    render::addSceneLights(scene, lights);
    frame.lights = lights.data();
    frame.lightCount = static_cast<u32>(lights.size());
    render::probes(models, scene, probes);
    frame.probes = probes.data();
    frame.probeCount = static_cast<u32>(probes.size());
}

void drawScene(const scene::Scene& scene, asset::ModelCache& models, const Vec3& eye, f64 viewTime, render::DrawList& out) {
    const render::MeshId box = models.boxMesh();
    for (const scene::Entity& e : scene.entities) {
        if (e.is<Zone>()) { // three stripes on the ground, running forward
            for (u32 i = 0; i < 3; ++i) {
                const f32 along = static_cast<f32>(std::fmod(viewTime * 0.8 + i / 3.0, 1.0)) - 0.5f;
                const Vec3 local{0.0f, 0.06f - e.position.y, along * e.scale.z * 0.8f};
                out.add(box, {e.position + rotate(e.rotation, local), e.color, e.rotation, {e.scale.x, 0.04f, e.scale.z * 0.16f}, 0});
            }
            continue;
        }
        if (!scene::visibleInGame(e, &reflect::moduleObjectTypes())) continue; // areas and markers are invisible in the game
        if (e.is(scene::kTypeScatter)) { // view-only instances painted in the editor
            render::addScatter(out, models, e, eye);
            continue;
        }
        if (e.is(scene::kTypeTerrain)) {
            if (asset::Terrain* terrain = models.terrain(scene::terrainFile(e)))
                render::addTerrain(out, models, *terrain, e.position, e.scale, e.color, e.flags, eye);
            continue;
        }
        const asset::Model* model = e.model.empty() ? nullptr : models.view(e.model);
        const render::MeshId mesh = model ? models.pickLod(*model, eye, e.position, e.scale) : box;
        if (model) render::addModel(out, *model, mesh, {e.position, e.color, e.rotation, e.scale, e.flags}, scene::animField(e), viewTime);
        else out.add(mesh, {e.position, e.color, e.rotation, e.scale, e.flags});
    }
}

// The instance with last frame's pose of the same car or wheel, then remembers this frame's pose
static void trackMotion(render::InstanceData& instance, std::vector<CarPoses::Pose>& poses, u32 slot, u32 generation) {
    if (slot >= poses.size()) poses.resize(slot + 1);
    CarPoses::Pose& last = poses[slot];
    if (last.generation == generation) render::setPreviousTransform(instance, last.position, last.rotation);
    last = {instance.position, instance.rotation, generation};
}

void drawCars(const World& world, const WorldState& previous, const WorldState& current, f32 alpha, const ViewTuning& look,
              asset::ModelCache& models, CarPoses& poses, render::DrawList& out) {
    const auto add = [&](const asset::Model* model, render::InstanceData instance, std::vector<CarPoses::Pose>& list, u32 slot, u32 generation) {
        trackMotion(instance, list, slot, generation);
        if (model) render::addModel(out, *model, model->lods[0], instance);
        else out.add(models.boxMesh(), instance);
    };
    for (auto [id, b] : current.racers) {
        const Racer* before = previous.racers.get(id);
        const Racer& a = before ? *before : b;
        const Vec3 position = lerp(a.position, b.position, alpha);
        const Quat rotation = nlerp(a.rotation, b.rotation, alpha);
        const vehicle::Tuning& tuning = driveOf(world, b);
        const VehicleKind* kind = b.vehicle < world.vehicles.size() ? &world.vehicles[b.vehicle] : nullptr;
        const asset::Model* bodyModel = kind && !kind->body.empty() ? models.view(kind->body) : nullptr;
        const asset::Model* wheelModel = kind && !kind->wheel.empty() ? models.view(kind->wheel) : nullptr;
        const Color color = carColor(look, current, b);
        add(bodyModel, {position, color.value, rotation, bodyModel ? Vec3{1, 1, 1} : tuning.halfSize * 2.0f, 0}, poses.bodies, id.slot, id.generation);
        for (u32 w = 0; w < vehicle::kWheels; ++w) {
            if (!vehicle::hasWheel(tuning, w)) continue; // a motorbike has two
            const vehicle::WheelPose p = vehicle::wheelPose(b.drive, tuning, w, position, rotation);
            const f32 across = tuning.wheelRadius * 2.0f;
            add(wheelModel, {p.position, 0xFFFFFFFFu, p.rotation, wheelModel ? Vec3{1, 1, 1} : Vec3{0.2f, across, across}, 0}, poses.wheels,
                id.slot * vehicle::kWheels + w, id.generation);
        }
    }
}

} // namespace racing

#pragma once

#include "mealkit/asset/ModelCache.h"
#include "mealkit/core/Composition.h"
#include "mealkit/core/Math.h"
#include "mealkit/physics/PhysicsWorld.h"
#include "mealkit/scene/Scene.h"
#include "mealkit/session/Session.h"
#include "mealkit/sim/Pool.h"
#include "mealkit/sim/TickEvents.h"
#include "matchflow/sim/MatchFlowSystem.h" // source module modules/matchflow
#include "sim/Objects.h"
#include "sim/Tables.h"
#include "sim/Tuning.h"

#include <vector>

// Deterministic simulation of the race (physics: Jolt): players and computer drivers go around a closed scene path; the first to finish the laps wins.
// sim/ folder rules (checked by SimCheck at build time): no CRT trig, real time, rand, renderer/platform headers, or mutable global state.
// State is declared with MEALKIT_FIELD: the hash (desync detection), snapshots (rewind/shadow simulation), and the editor [State] panel use the declarations as is.
namespace racing {

using mealkit::f32;
using mealkit::i32;
using mealkit::i8;
using mealkit::Quat;
using mealkit::u32;
using mealkit::u64;
using mealkit::u8;
using mealkit::Vec3;

inline constexpr u8 kButtonHandbrake = 1;
inline constexpr u8 kButtonReset = 2; // back on the track
inline constexpr u8 kButtonAuto = 4;  // the computer drives for the player (test runs with --bot)

// Player input sent over the network (8 bytes)
struct GameInput {
    i8 steer = 0;    // -127..127, right is positive
    i8 throttle = 0; // back is negative
    u8 buttons = 0;
    u8 reserved[5] = {};
};
static_assert(sizeof(GameInput) == mealkit::session::kInputBytes);

using mealkit::sim::Id;
inline constexpr u8 kNoPlayer = 0xFF;
inline constexpr u32 kMaxRacers = 16;

// One car with its driver. Distances along the track are whole millimeters, so who is ahead is an integer comparison
MEALKIT_STRUCT(Racer) {
    MEALKIT_FIELD(u8, player, kNoPlayer, "Player (255: a computer driver)");
    MEALKIT_FIELD(u32, vehicle, 0, "Vehicle (row of tables/vehicles.table)");
    MEALKIT_FIELD(u32, grid, 0, "Place on the grid (0: in front)");
    MEALKIT_FIELD(vehicle::Car, drive, {}, "Driving");
    MEALKIT_FIELD(Vec3, position, {}, "Position");
    MEALKIT_FIELD(Quat, rotation, {}, "Rotation");
    // The race
    MEALKIT_FIELD(u32, at, 0, "Place on the track that counted last (mm from the start line)");
    MEALKIT_FIELD(i32, travelled, 0, "Way made since the start line (mm, below 0: still in front of it)");
    MEALKIT_FIELD(u32, laps, 0, "Laps done");
    MEALKIT_FIELD(u32, lapStart, 0, "This lap began (tick)");
    MEALKIT_FIELD(u32, lastLap, 0, "Last lap (ticks)");
    MEALKIT_FIELD(u32, bestLap, 0, "Best lap (ticks, 0: none)");
    MEALKIT_FIELD(u32, finished, 0, "Finished (tick, 0: still racing)");
    MEALKIT_FIELD(u32, place, 0, "Place in the race (1: first)");
    MEALKIT_FIELD(bool, offRoad, false, "Beside the road");
    MEALKIT_FIELD(u32, lost, 0, "Nowhere near the place that counted last (ticks)");
    MEALKIT_FIELD(bool, backwards, false, "Going the wrong way");
    // Computer driver
    MEALKIT_FIELD(f32, skill, 1.0f, "How close to the limit it takes corners (times aiCorner)");
    MEALKIT_FIELD(f32, line, 0.0f, "Keeps this far right of the middle (m)");
    MEALKIT_FIELD(u32, stuck, 0, "Standing still (ticks)");
};

MEALKIT_STRUCT(PlayerSlot) {
    MEALKIT_FIELD(bool, connected, false, "Connected");
    MEALKIT_FIELD(u32, vehicle, 0, "Vehicle (row of tables/vehicles.table)");
    MEALKIT_FIELD(Id<Racer>, racer, {}, "Car");
};

// Simulation -> view notifications. sim/ only writes them. Kind names are reactions in assets/game.feedback.
MEALKIT_ENUM(EventKind, u8, Countdown, RaceStart, Lap, LastLap, Finish, RaceEnd, Reset, Land, Impact);

MEALKIT_STRUCT(GameEvent) {
    MEALKIT_FIELD(EventKind, kind, EventKind::Countdown, "Kind");
    MEALKIT_FIELD(u8, player, kNoPlayer, "Player (255: none, or a computer driver)");
    MEALKIT_FIELD(Vec3, position, {}, "Position");
    MEALKIT_FIELD(f32, value, 0.0f, "Countdown: seconds left, Lap: seconds it took, Finish: place, Land: seconds in the air, Impact: speed (m/s)");
};

inline GameEvent makeEvent(EventKind kind, u8 player, Vec3 position, f32 value) {
    GameEvent e;
    e.kind = kind;
    e.player = player;
    e.position = position;
    e.value = value;
    return e;
}
inline constexpr u32 kMaxEventsPerTick = 64;

using MatchPhase = matchflow::FlowPhase;

MEALKIT_STRUCT(WorldState) {
    MEALKIT_FIELD(u32, tick, 0, "Tick");
    MEALKIT_FIELD(u32, playerCount, 0, "Players");
    MEALKIT_ARRAY(PlayerSlot, mealkit::session::kMaxPlayers, slots, "Player slots");
    MEALKIT_FIELD(mealkit::sim::Pool<Racer>, racers, {}, "Cars");
    MEALKIT_FIELD(u32, raceStart, 0, "The race began (tick)");
    MEALKIT_FIELD(u32, firstFinish, 0, "The first one finished (tick, 0: nobody yet)");
    MEALKIT_FIELD(mealkit::systems::ComponentStore, parts, {}, "Module components (assets/game.compose)");
};

struct World {
    World() = default;
    World(const World&) = delete;
    World& operator=(const World&) = delete;

    // composition, flowRows: assets/game.compose and tables/flow.table (the app reads them).
    // playerVehicles: vehicles.table row per player (loadout, 0 if none). physicsThreads = 0 matches the core count.
    void reset(u64 seed, u32 playerCount, const Tuning& tuning, const mealkit::sim::Table<VehicleKind>& vehicles,
               const std::vector<u32>& playerVehicles, const mealkit::scene::Scene& scene, mealkit::asset::ModelCache& models, u32 tickRate,
               const mealkit::systems::Composition& composition, const mealkit::sim::Table<FlowRow>& flowRows, u32 physicsThreads = 0);
    void setTuning(const Tuning& value); // editor solo play only
    void step(const mealkit::session::TickInputs& inputs);
    u64 hash() const;
    u32 activeBodies() const { return physics.activeBodyCount(); }

    // Data decided at match start (scene, tuning)
    u32 tickRate = 30;
    f32 tickDt = 1.0f / 30.0f; // const-ok: default (reset sets it from the project tick rate)
    mealkit::scene::ScenePath track; // the Track object's path
    f32 trackWidth = 12.0f;          // const-ok: default (the Track object's)
    u32 laps = 1;
    f32 bottom = -10.0f; // const-ok: default (MatchArea): below it a car is put back on the track
    Tuning tuning;
    // Runs the module systems of state.parts as assets/game.compose says (set up at reset, the same on every peer, not state)
    mealkit::systems::Runner systems;
    mealkit::sim::Table<VehicleKind> vehicles;

    WorldState state;
    GameInput inputs[mealkit::session::kMaxPlayers] = {};
    mealkit::physics::PhysicsWorld physics;
    mealkit::sim::TickEvents<GameEvent, kMaxEventsPerTick> events; // cleared at the start of step, not hashed
};

// Lookups also used by the view side (read only)
// Phase, round and winners. Without matchflow in game.compose the match has no phases: always Playing
matchflow::MatchFlow matchFlow(const WorldState& state);
const Racer* playerRacer(const WorldState& state, u32 slot);
const vehicle::Tuning& driveOf(const World& world, const Racer& racer); // its row of tables/vehicles.table
Vec3 trackDirection(const mealkit::scene::ScenePath& track, u32 at);    // level, length 1
// The scene's Track object and its path (menus draw the road before a World exists). false: no Track with a closed path
bool readTrack(const mealkit::scene::Scene& flatScene, mealkit::scene::ScenePath& path, Track& settings);

} // namespace racing

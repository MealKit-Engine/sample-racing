// Cars on the track: the grid, driving, what counts as way made, laps and places. The vehicle module does the wheels.
#include "sim/Loadout.h"
#include "sim/Systems.h"
#include "vehicle/sim/VehicleSystem.h" // source module modules/vehicle


#include <algorithm>

namespace racing {
namespace {

namespace scene = mealkit::scene;
constexpr f32 kMillimeters = 1000.0f; // const-ok: unit

f32 gravityDown(const World& world) { return -world.tuning.gravity.y; }

// Standing on what is below `at` (the road, a ramp), facing along the track
void placeCar(World& world, Racer& r, Vec3 at, Vec3 facing) {
    const vehicle::Tuning& t = driveOf(world, r);
    mealkit::physics::RayHit hit;
    const Vec3 above = at + Vec3{0.0f, 4.0f, 0.0f}, down{0.0f, -30.0f, 0.0f}; // const-ok: from above any ramp, to below the road
    if (world.physics.castRay(above, down, hit, r.drive.body)) at.y = above.y + down.y * hit.fraction;
    r.position = at + Vec3{0.0f, vehicle::restHeight(t, gravityDown(world)), 0.0f};
    r.rotation = mealkit::detYawQuat(mealkit::detAtan2(facing.x, facing.z));
    if (r.drive.body == mealkit::physics::kInvalidBody) {
        r.drive = vehicle::spawn(world.physics, t, r.position, mealkit::detAtan2(facing.x, facing.z));
    } else {
        world.physics.setTransform(r.drive.body, r.position, r.rotation);
        world.physics.setLinearVelocity(r.drive.body, {});
        world.physics.setAngularVelocity(r.drive.body, {});
        r.drive.steer = r.drive.speed = 0.0f;
        r.drive.airTicks = r.drive.stuckTicks = 0;
    }
    r.lost = r.stuck = 0;
}

// Two cars a row, staggered, behind the start line
void toGrid(World& world, Racer& r) {
    const scene::ScenePath& track = world.track;
    if (!track.valid()) return placeCar(world, r, {static_cast<f32>(r.grid) * world.tuning.gridStep, 0.0f, 0.0f}, {0.0f, 0.0f, 1.0f});
    const u32 back = static_cast<u32>((static_cast<f32>(r.grid) * 0.5f + 1.0f) * world.tuning.gridStep * kMillimeters) % track.length;
    r.at = (track.length - back) % track.length;
    r.travelled = -static_cast<i32>(back);
    const Vec3 along = trackDirection(track, r.at);
    const f32 side = (r.grid % 2 ? 1.0f : -1.0f) * world.trackWidth * 0.2f; // const-ok: a share of the width
    placeCar(world, r, scene::pathPoint(track, r.at) + Vec3{along.z, 0.0f, -along.x} * side, along);
}

Id<Racer> addRacer(World& world, u8 player, u32 vehicle, u32 grid) {
    Racer r;
    r.player = player;
    r.vehicle = vehicle < world.vehicles.size() ? vehicle : 0u;
    r.grid = grid;
    r.place = grid + 1;
    r.lapStart = world.state.tick;
    toGrid(world, r);
    return world.state.racers.create(r);
}

void backOnTrack(World& world, Racer& r) {
    if (!world.track.valid()) return toGrid(world, r);
    placeCar(world, r, scene::pathPoint(world.track, r.at), trackDirection(world.track, r.at));
    world.events.push(makeEvent(EventKind::Reset, r.player, r.position, 0.0f));
}

// Moves `at` to the closest place on the track. A jump further than skipLimit is a shortcut: it doesn't count, and until the car is back
// near the last place that did (or is put there) it makes no way
void measure(World& world, Racer& r) {
    const scene::ScenePath& track = world.track;
    const u32 closest = scene::pathClosest(track, r.position);
    Vec3 off = r.position - scene::pathPoint(track, closest);
    off.y = 0.0f;
    r.offRoad = mealkit::lengthSq(off) > world.trackWidth * world.trackWidth * 0.25f; // const-ok: half the width, squared
    const i32 length = static_cast<i32>(track.length);
    i32 step = static_cast<i32>(closest) - static_cast<i32>(r.at);
    if (step > length / 2) step -= length;
    if (step < -length / 2) step += length;
    const i32 limit = static_cast<i32>(world.tuning.skipLimit * kMillimeters);
    if (step > limit || step < -limit) {
        ++r.lost;
    } else {
        r.at = closest;
        r.travelled += step;
        r.lost = 0;
    }
    r.backwards = r.drive.speed > 2.0f && mealkit::dot(vehicle::forward(r.rotation), trackDirection(track, closest)) < -0.3f; // const-ok: clearly driving, clearly the other way
}

void countLaps(World& world, Racer& r) {
    WorldState& s = world.state;
    if (r.finished || !raceOn(world)) return;
    if (r.travelled < static_cast<i32>(world.track.length) * static_cast<i32>(r.laps + 1)) return;
    ++r.laps;
    r.lastLap = s.tick - r.lapStart;
    r.lapStart = s.tick;
    if (!r.bestLap || r.lastLap < r.bestLap) r.bestLap = r.lastLap;
    world.events.push(makeEvent(EventKind::Lap, r.player, r.position, static_cast<f32>(r.lastLap) * world.tickDt));
    if (r.laps + 1 == world.laps) world.events.push(makeEvent(EventKind::LastLap, r.player, r.position, 0.0f));
    if (r.laps < world.laps) return;
    r.finished = s.tick;
    if (!s.firstFinish) s.firstFinish = s.tick;
}

// Finished cars in the order they did, then by way made. Ties: the lower slot
void rank(World& world) {
    const auto before = [](const Racer& a, const Racer& b) { // a is in front of b
        if (a.finished || b.finished) return a.finished && (!b.finished || a.finished < b.finished || (a.finished == b.finished && a.travelled > b.travelled));
        return a.travelled > b.travelled;
    };
    for (auto [id, r] : world.state.racers) {
        u32 place = 1;
        for (auto [otherId, other] : world.state.racers)
            if (otherId.slot != id.slot && (before(other, r) || (otherId.slot < id.slot && !before(r, other)))) ++place;
        const bool now = r.finished == world.state.tick && r.finished != 0;
        r.place = place;
        if (now) world.events.push(makeEvent(EventKind::Finish, r.player, r.position, static_cast<f32>(place)));
    }
}

} // namespace

const Racer* playerRacer(const WorldState& state, u32 slot) { return slot < state.playerCount ? state.racers.get(state.slots[slot].racer) : nullptr; }

const vehicle::Tuning& driveOf(const World& world, const Racer& racer) {
    static const vehicle::Tuning plain; // an empty table still drives
    return racer.vehicle < world.vehicles.size() ? world.vehicles[racer.vehicle].drive : plain;
}

Vec3 trackDirection(const scene::ScenePath& track, u32 at) {
    constexpr u32 kHalf = 1000; // const-ok: a meter back and ahead, so corners of the path are rounded
    Vec3 d = scene::pathPoint(track, (at + kHalf) % track.length) - scene::pathPoint(track, (at + track.length - kHalf % track.length) % track.length);
    d.y = 0.0f;
    return mealkit::lengthSq(d) > 0.0f ? mealkit::normalize(d) : Vec3{0.0f, 0.0f, 1.0f};
}

void createRacers(World& world) {
    WorldState& s = world.state;
    const u32 count = std::min(std::max(world.tuning.racers, s.playerCount), kMaxRacers);
    s.racers.init(count);
    const u32 computers = count - s.playerCount;
    for (u32 i = 0; i < computers; ++i) { // in front of the players, who then have someone to pass
        const u32 kinds = world.vehicles.size() ? static_cast<u32>(world.vehicles.size()) : 1u;
        Racer* r = s.racers.get(addRacer(world, kNoPlayer, i % kinds, i));
        const f32 rank = computers > 1 ? static_cast<f32>(i) / static_cast<f32>(computers - 1) : 0.0f;
        r->skill = 1.0f - world.tuning.aiSpread * rank;
        r->line = (i % 2 ? 1.0f : -1.0f) * world.trackWidth * 0.12f; // const-ok: a share of the width
    }
    for (u32 i = 0; i < s.playerCount; ++i) {
        s.slots[i].connected = true;
        s.slots[i].racer = addRacer(world, static_cast<u8>(i), s.slots[i].vehicle, computers + i);
    }
}

void placeOnGrid(World& world) {
    WorldState& s = world.state;
    s.firstFinish = 0;
    for (auto [id, r] : s.racers) {
        r.laps = r.lastLap = r.bestLap = r.finished = 0;
        toGrid(world, r);
        r.place = r.grid + 1;
    }
}

void setPresence(World& world, const mealkit::sim::Presence& presence) {
    WorldState& s = world.state;
    if (presence.player >= mealkit::session::kMaxPlayers) return;
    PlayerSlot& slot = s.slots[presence.player];
    slot.connected = presence.connected;
    if (!presence.connected) return; // a computer driver goes on with the car (driveRacers)
    if (presence.player < s.playerCount && s.racers.alive(slot.racer)) return; // rejoined
    s.playerCount = std::max(s.playerCount, presence.player + 1u);
    Loadout l;
    slot.vehicle = presence.readLoadout(l) && l.vehicle < world.vehicles.size() ? l.vehicle : 0u;
    for (auto [id, r] : s.racers) { // takes over the last computer driver's car, so nobody joins far behind in an extra one
        if (r.player != kNoPlayer || r.finished) continue;
        const Racer* chosen = s.racers.get(slot.racer);
        if (!chosen || r.place > chosen->place) slot.racer = id;
    }
    if (Racer* r = s.racers.get(slot.racer)) {
        r->player = presence.player;
        return;
    }
    if (s.racers.count() >= s.racers.capacity()) s.racers.grow(s.racers.capacity() + 1);
    slot.racer = addRacer(world, presence.player, slot.vehicle, s.racers.count());
}

void driveRacers(World& world) {
    WorldState& s = world.state;
    constexpr f32 kAxis = 127.0f; // const-ok: input quantization (i8 -127..127 -> -1..1)
    const bool go = matchFlow(s).phase >= MatchPhase::Playing; // finished cars roll on behind the results
    for (auto [id, r] : s.racers) {
        const bool person = r.player != kNoPlayer && s.slots[r.player].connected && !r.finished;
        const GameInput in = person ? world.inputs[r.player] : GameInput{};
        const bool computer = !person || (in.buttons & kButtonAuto);
        vehicle::Input input;
        if (go && computer) {
            input = driveByComputer(world, id, r);
            r.stuck = r.drive.speed < 1.0f && r.drive.speed > -1.0f ? r.stuck + 1 : 0; // const-ok: as good as standing
        } else if (go) {
            input.throttle = static_cast<f32>(in.throttle) / kAxis;
            input.steer = static_cast<f32>(in.steer) / kAxis;
            input.handbrake = (in.buttons & kButtonHandbrake) != 0;
        }
        const bool lost = world.tuning.lostAfter.value && r.lost >= world.tuning.lostAfter.value;
        if (go && (r.position.y < world.bottom || lost || (computer && r.stuck >= world.tuning.aiStuck.value) || (in.buttons & kButtonReset && r.drive.speed < 8.0f))) { // const-ok: not while driving well
            backOnTrack(world, r);
            input = {};
        }
        f32 power = s.parts.value("Racer", id.slot, "enginePower", 1.0f); // flow rows change it (vehicle.boost)
        if (r.offRoad) power *= world.tuning.offRoadPower;
        vehicle::Tuning t = vehicle::powered(driveOf(world, r), power);
        if (r.offRoad) t.grip *= world.tuning.offRoadGrip;
        const vehicle::DriveResult result = vehicle::drive(world.physics, r.drive, t, input, gravityDown(world), world.tickDt);
        if (auto* rules = s.parts.edit<vehicle::Rules>("Racer", id.slot, "vehicle")) vehicle::report(*rules, r.drive, result, t);
        if (result.landedAfter * 4 >= world.tickRate) // const-ok: a quarter of a second in the air
            world.events.push(makeEvent(EventKind::Land, r.player, r.position, static_cast<f32>(result.landedAfter) * world.tickDt));
    }
}

void senseRacers(World& world) {
    for (auto [id, r] : world.state.racers) {
        r.position = world.physics.position(r.drive.body);
        r.rotation = world.physics.rotation(r.drive.body);
        if (!world.track.valid()) continue;
        measure(world, r);
        countLaps(world, r);
    }
    rank(world);
}

} // namespace racing

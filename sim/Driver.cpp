// Computer drivers: steer at a point ahead on the road, and brake for the tightest bend within sight. They know nothing the players don't:
// the path, their own car and who is right in front of them.
#include "sim/Systems.h"

#include <cmath>

namespace racing {
namespace {


constexpr u32 kMillimeters = 1000; // const-ok: unit
constexpr u32 kSamples = 8;        // const-ok: bends looked at
constexpr f32 kSampleStep = 9.0f;  // const-ok: meters between them

u32 ahead(const mealkit::scene::ScenePath& track, u32 at, f32 meters) {
    return (at + static_cast<u32>(meters * static_cast<f32>(kMillimeters))) % track.length;
}

// Fastest speed now with which every bend ahead can still be taken: v2 = grip / curvature there, plus what braking takes off on the way
f32 cornerSpeed(const World& world, const Racer& r, const vehicle::Tuning& t) {
    const f32 gravity = -world.tuning.gravity.y;
    const f32 grip = t.grip * gravity * world.tuning.aiCorner * r.skill;
    f32 best = t.topSpeed * t.topSpeed;
    Vec3 before = trackDirection(world.track, r.at);
    for (u32 i = 1; i <= kSamples; ++i) {
        const f32 way = kSampleStep * static_cast<f32>(i);
        const Vec3 next = trackDirection(world.track, ahead(world.track, r.at, way));
        const Vec3 turn = next - before;
        const f32 angle = std::sqrt(mealkit::lengthSq(turn)); // for small angles the chord is the angle
        if (angle > 0.01f) {                                  // const-ok: straight
            const f32 speed2 = grip * kSampleStep / angle + 2.0f * t.braking * 0.5f * (way - kSampleStep); // const-ok: half of the brakes, the rest of the grip steers
            if (speed2 < best) best = speed2;
        }
        before = next;
    }
    return std::sqrt(best);
}

// Beside the car right in front, on the side where there is more road
f32 passing(const World& world, Id<Racer> self, const Racer& r) {
    const Vec3 forward = vehicle::forward(r.rotation);
    const Vec3 right{forward.z, 0.0f, -forward.x};
    const f32 room = world.trackWidth * 0.5f - 1.5f; // const-ok: half a car stays on the road
    for (auto [id, other] : world.state.racers) {
        if (id.slot == self.slot) continue;
        const Vec3 to = other.position - r.position;
        const f32 along = mealkit::dot(to, forward), across = mealkit::dot(to, right);
        if (along < 0.0f || along > 14.0f || across > 2.2f || across < -2.2f || other.drive.speed > r.drive.speed + 1.0f) continue; // const-ok: in the way
        const f32 side = across > 0.0f ? -1.0f : 1.0f;
        const f32 line = r.line + side * 3.0f; // const-ok: a car's width and some air
        return line > room ? room : line < -room ? -room : line;
    }
    return r.line;
}

} // namespace

vehicle::Input driveByComputer(const World& world, Id<Racer> id, const Racer& r) {
    vehicle::Input in;
    if (!world.track.valid()) return in;
    const Tuning& tuning = world.tuning;
    const vehicle::Tuning& t = driveOf(world, r);
    const f32 speed = r.drive.speed > 0.0f ? r.drive.speed : 0.0f;
    const u32 look = ahead(world.track, r.at, tuning.aiLook + speed * tuning.aiLookTime);
    const Vec3 along = trackDirection(world.track, look);
    const Vec3 target = mealkit::scene::pathPoint(world.track, look) + Vec3{along.z, 0.0f, -along.x} * passing(world, id, r);
    const Vec3 to = target - r.position, forward = vehicle::forward(r.rotation);
    f32 angle = mealkit::detAtan2(to.x, to.z) - mealkit::detAtan2(forward.x, forward.z);
    if (angle > mealkit::kDetPi) angle -= 2.0f * mealkit::kDetPi;
    if (angle < -mealkit::kDetPi) angle += 2.0f * mealkit::kDetPi;
    // The steering angle whose circle goes through the target, a little more because tires slip, as a share of what the wheels turn at this speed
    const f32 distance = std::sqrt(to.x * to.x + to.z * to.z) + 0.1f; // const-ok: never 0
    const f32 base = t.axleFront + t.axleRear;
    f32 needed = 2.0f * base * mealkit::detSin(angle) / distance * tuning.aiSteer;
    const f32 hold = base * t.grip * -tuning.gravity.y / (speed * speed + 1.0f); // const-ok: never 0. More than this and the tires let go
    needed = needed > hold ? hold : needed < -hold ? -hold : needed;
    const f32 most = mealkit::lerp(t.steering, t.fastSteering, speed < t.topSpeed ? speed / t.topSpeed : 1.0f) + 0.01f; // const-ok: never 0
    const bool turned = angle > 1.2f || angle < -1.2f; // const-ok: the target is beside or behind it: turn as tight as it goes
    in.steer = turned ? (angle > 0.0f ? 1.0f : -1.0f) : needed / most;
    const f32 limit = cornerSpeed(world, r, t);
    const f32 used = in.steer * in.steer; // hard steering leaves the driven wheels less grip
    const f32 gas = 1.0f - 0.6f * (used < 1.0f ? used : 1.0f); // const-ok: shape
    in.throttle = speed > limit + 2.0f ? -1.0f : speed > limit ? 0.0f : turned && speed > 6.0f ? 0.2f : gas; // const-ok: brake, roll, gently, gas
    return in;
}

} // namespace racing

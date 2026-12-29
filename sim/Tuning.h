#pragma once

#include "mealkit/core/Math.h"
#include "mealkit/core/Reflect.h"

// Game tuning values: assets/game.tuning (editor [Tuning] panel). The World copies it at match start and reads it as world.tuning.
// In multiplayer it's fixed at match start and goes into the content hash. Per-map values go in scene objects (sim/Objects.h),
// vehicles in tables/vehicles.table, display-only values in view/ViewTuning.h.
namespace racing {

MEALKIT_STRUCT(Tuning) {
    // Race: countdown and time limit are `use matchflow` in assets/game.compose, laps are the scene's Track object
    MEALKIT_FIELD(mealkit::u32, racers, 6, "Cars on the grid: computer drivers take the places without a player|group=Race|range=1..16");
    MEALKIT_FIELD(mealkit::Ticks, afterWinner, mealkit::Ticks::seconds(30.0f), "The race ends this long after the first one finished (s)");
    MEALKIT_FIELD(mealkit::f32, gridStep, 8.0f, "Grid: one row to the next|range=4..30|unit=m");
    // Track
    MEALKIT_FIELD(mealkit::f32, skipLimit, 25.0f, "A shortcut longer than this doesn't count: back to where it began|group=Track|unit=m");
    MEALKIT_FIELD(mealkit::Ticks, lostAfter, mealkit::Ticks::seconds(5.0f), "Put back on the track after missing it this long (s, 0: never)");
    MEALKIT_FIELD(mealkit::f32, offRoadPower, 0.55f, "Engine power beside the road (1: as on it)|range=0..1");
    MEALKIT_FIELD(mealkit::f32, offRoadGrip, 0.7f, "Tire grip beside the road (1: as on it)|range=0..1");
    // Computer drivers
    MEALKIT_FIELD(mealkit::f32, aiCorner, 0.55f, "How close to the limit they take corners|group=Computer drivers|range=0.2..1.2");
    MEALKIT_FIELD(mealkit::f32, aiSpread, 0.12f, "Difference between the best and the worst|range=0..0.5");
    MEALKIT_FIELD(mealkit::f32, aiLook, 7.0f, "Look ahead when slow|unit=m");
    MEALKIT_FIELD(mealkit::f32, aiLookTime, 0.35f, "Look ahead at speed, added (s)");
    MEALKIT_FIELD(mealkit::f32, aiSteer, 1.3f, "How hard they steer (1: as the bend asks)|range=0.5..3");
    MEALKIT_FIELD(mealkit::Ticks, aiStuck, mealkit::Ticks::seconds(3.0f), "Back on the track after standing still this long (s)");
    // World
    MEALKIT_FIELD(mealkit::Vec3, gravity, (mealkit::Vec3{0.0f, -15.0f, 0.0f}), "Gravity (m/s2)|group=World");
    MEALKIT_FIELD(mealkit::f32, solidFriction, 0.4f, "Friction of the scene's solids");
    MEALKIT_FIELD(mealkit::f32, impactSpeed, 4.0f, "Slowest crash that is reported (m/s)");
    MEALKIT_FIELD(mealkit::u32, impactsPerTick, 6, "Most crashes reported per tick (the hardest ones)");
};

} // namespace racing

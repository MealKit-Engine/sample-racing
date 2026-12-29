#pragma once

#include "sim/World.h"

#include "mealkit/input/Actions.h"

// Local controls (assets/input.bindings) -> GameInput (8 bytes). This is outside the simulation: only the resulting bytes are sent.
namespace racing {

struct LocalInput {
    bool resetLatch = false;

    void poll(const mealkit::input::Actions& actions); // every frame: remembers a button briefly pressed between ticks until the next tick
    GameInput sample(const mealkit::input::Actions& actions) const; // every tick; call clearLatches() after
    void clearLatches() { resetLatch = false; }
};

} // namespace racing

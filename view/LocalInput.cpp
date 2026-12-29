#include "view/LocalInput.h"

#include <algorithm>
#include <cmath>

using namespace mealkit;

namespace racing {

static i8 quantize(f32 v) { return static_cast<i8>(std::lround(std::clamp(v, -1.0f, 1.0f) * 127.0f)); }

void LocalInput::poll(const input::Actions& actions) { resetLatch |= actions.pressed("reset"); }

GameInput LocalInput::sample(const input::Actions& actions) const {
    GameInput g;
    g.steer = quantize(actions.axis2("steer").x);
    g.throttle = quantize((actions.down("gas") ? 1.0f : 0.0f) - (actions.down("brake") ? 1.0f : 0.0f));
    if (actions.down("handbrake")) g.buttons |= kButtonHandbrake;
    if (resetLatch) g.buttons |= kButtonReset;
    return g;
}

} // namespace racing

#pragma once

#include "sim/World.h"
#include "view/ViewTuning.h"

#include "camrig/view/CamrigSystem.h" // source module modules/camrig
#include "mealkit/camera/Brain.h"
#include "mealkit/input/Actions.h"
#include "mealkit/platform/Window.h"
#include "mealkit/render/Renderer.h"

// Game camera: the engine camera brain (mealkit/camera/Brain.h) over the scene's virtual cameras. Without an active one CameraTuning::fallback
// follows my car and swings around behind it. The player can look around while holding a button. Unrelated to the simulation.
namespace racing {

struct GameCamera {
    mealkit::camera::Brain brain;
    camrig::OrbitControl orbit;

    void load(const mealkit::scene::Scene& flat, const CameraTuning& tuning);
    // Every frame: actions orbit (rotate with look while held), turn (rotate immediately, pad), zoom (zoom amount)
    void control(mealkit::Window& window, const mealkit::input::Actions& actions, const mealkit::systems::Runner& systems);
    // Every frame: swings around to behind the car, unless the player is looking around
    void follow(mealkit::Quat car, f32 dt, f32 perSecond);
    void release(mealkit::Window& window); // menus open: no turning
    // Moves the brain. target = my car (nullptr without one), world for spring arm wall rays
    void update(const World& world, const Racer* me, const Vec3* target, f32 dt, f32 fov, Vec3 shake);
    void apply(mealkit::render::Viewport viewport, const CameraTuning& tuning, mealkit::render::FrameParams& frame) const {
        brain.apply(viewport, tuning.nearPlane, tuning.farPlane, frame);
    }

private:
    f32 m_swing = 0.0f;  // yaw follow asked for since the last update (radians)
    bool m_behind = false; // has been behind the car once: at the start it jumps there
};

} // namespace racing

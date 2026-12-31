#include "view/Camera.h"

#include <algorithm>
#include <cmath>

using namespace mealkit;

namespace racing {

void GameCamera::load(const scene::Scene& flat, const CameraTuning& t) {
    brain.load(flat);
    brain.setFallback(t.fallback);
    cutscenes.load();
    m_behind = false;
    m_swing = 0.0f;
}

void GameCamera::control(Window& window, const input::Actions& actions, const systems::Runner& systems) {
    const camrig::Tuning* t = systems.viewSettings<camrig::Tuning>("camrig");
    orbit.control(window, actions, t ? camrig::orbitSettings(*t) : camrig::OrbitSettings{}); // camrig module: orbit/turn/look/zoom actions
}

void GameCamera::follow(Quat car, f32 dt, f32 perSecond) {
    if (orbit.orbiting()) return;
    const Vec3 ahead = vehicle::forward(car), look = brain.flatForward();
    if (ahead.x * ahead.x + ahead.z * ahead.z < 0.1f) return; // standing on its nose
    const f32 turn = std::remainder(std::atan2(ahead.x, ahead.z) - std::atan2(look.x, look.z), 2.0f * kDetPi);
    m_swing = m_behind ? turn * std::min(1.0f, dt * perSecond) : turn;
}

void GameCamera::release(Window& window) { orbit.release(window); }

void GameCamera::update(const World& world, const Racer* me, const Vec3* target, f32 dt, f32 fov, Vec3 shake,
                        std::vector<std::string>& events) {
    cutscenes.poll(dt);
    camera::BrainInput in = orbit.take(dt, target, fov); // the turn and zoom gathered since last frame
    if (m_swing != 0.0f) m_behind = true;
    in.look.x += m_swing;
    m_swing = 0.0f;
    in.shake = shake;
    const physics::BodyId ignore = me ? me->drive.body : physics::kInvalidBody;
    in.ray = [&world, ignore](Vec3 from, Vec3 to, f32& fraction) { // view-side query, changes nothing
        physics::RayHit hit;
        if (!world.physics.castRay(from, to - from, hit, ignore)) return false;
        fraction = hit.fraction;
        return true;
    };
    brain.update(in, &events);
}

} // namespace racing

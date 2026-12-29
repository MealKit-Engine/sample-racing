#pragma once

#include "sim/World.h"

#include "mealkit/core/Reflect.h"
#include "mealkit/scene/Scene.h"

#include <array>

// View tuning: assets/view.tuning (edited in the "View" tab of the editor [Tuning] panel). Holds display-only values (camera, colors, effects).
// Not in the content hash, so it changes immediately even during multiplayer play. The view side (view/) reads it with ctx.viewTuning<ViewTuning>().
// Can't be read from sim/ (SimCheck blocks view/ headers). Game rule values are in sim/Tuning.h.
namespace racing {

using mealkit::Color;

// Behind the car when the scene has no active virtual camera (scene virtual_camera objects override it)
inline mealkit::scene::VirtualCameraFields defaultChaseCamera() {
    mealkit::scene::VirtualCameraFields f;
    f.distance = 7.5f;
    f.minDistance = 4.0f;
    f.maxDistance = 25.0f;
    f.height = 1.1f;
    f.pitch = 14.0f;
    f.minPitch = 2.0f;
    f.collisionRadius = 0.3f;
    return f;
}

// Behind the menu and the lobby: slowly circles the track
inline mealkit::scene::VirtualCameraFields defaultMenuCamera() {
    mealkit::scene::VirtualCameraFields f;
    f.body = mealkit::scene::CameraBody::Orbit;
    f.distance = 75.0f;
    f.pitch = 32.0f;
    f.orbitSpeed = 3.0f;
    return f;
}

MEALKIT_STRUCT(CameraTuning) {
    MEALKIT_FIELD(f32, nearPlane, 0.1f, "Near plane (m)");
    MEALKIT_FIELD(f32, farPlane, 1000.0f, "Far plane (m)");
    MEALKIT_FIELD(mealkit::scene::VirtualCameraFields, fallback, defaultChaseCamera(), "Behind the car (scenes without a virtual camera)");
    MEALKIT_FIELD(mealkit::scene::VirtualCameraFields, menu, defaultMenuCamera(), "Behind the menu");
    MEALKIT_FIELD(f32, turn, 5.0f, "How fast it swings around behind the car (1/s)|range=0..20");
    MEALKIT_FIELD(f32, speedFov, 14.0f, "Wider view at top speed (degrees)|range=0..40");
    MEALKIT_FIELD(std::string, resultsCamera, "Results Camera", "Camera of the result (name of a virtual camera in the scene)");
};

MEALKIT_STRUCT(CarLook) {
    MEALKIT_FIELD(f32, dustEvery, 0.06f, "Tire dust: time between two puffs (s)");
};

// The road is drawn from the Track object's path, nothing of it is in the scene
MEALKIT_STRUCT(RoadLook) {
    MEALKIT_FIELD(f32, piece, 2.5f, "Length of one piece (m, shorter: rounder)|range=0.5..10");
    MEALKIT_FIELD(Color, asphalt, (Color::rgb(104, 104, 108)), "Asphalt");
    MEALKIT_FIELD(Color, line, (Color::rgb(230, 230, 230)), "Road lines");
    MEALKIT_FIELD(Color, curb, (Color::rgb(205, 50, 45)), "Curbs (every other one, the rest have the color of the lines)");
    MEALKIT_FIELD(f32, lineWidth, 0.25f, "Width of the lines (m)");
    MEALKIT_FIELD(f32, curbWidth, 1.0f, "Width of the curbs (m)");
    MEALKIT_FIELD(f32, curbRadius, 60.0f, "Bends tighter than this have curbs (m)");
};

using PlayerColors = std::array<Color, mealkit::session::kMaxPlayers>;

MEALKIT_STRUCT(ViewTuning) {
    MEALKIT_FIELD(CameraTuning, camera, {}, "Camera");
    MEALKIT_FIELD(CarLook, car, {}, "Cars");
    MEALKIT_FIELD(RoadLook, road, {}, "Road");
    MEALKIT_FIELD(PlayerColors, playerColors,
                  (PlayerColors{Color::rgb(66, 135, 245), Color::rgb(235, 64, 52), Color::rgb(52, 199, 89),
                                Color::rgb(250, 204, 21), Color::rgb(168, 85, 247), Color::rgb(236, 72, 153),
                                Color::rgb(20, 184, 166), Color::rgb(249, 115, 22)}),
                  "Player colors");
    MEALKIT_FIELD(f32, nameTagHeight, 1.9f, "Name tags, above the car (m)");
    MEALKIT_FIELD(mealkit::u32, badPingMs, 150, "Ping shown as bad from here (ms)");
};

// A player's own color; computer drivers take the ones that are left, in grid order
inline Color carColor(const ViewTuning& look, const WorldState& state, const Racer& racer) {
    const u32 i = racer.player != kNoPlayer ? racer.player : state.playerCount + racer.grid;
    return look.playerColors[i % look.playerColors.size()];
}

} // namespace racing

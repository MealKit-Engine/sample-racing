#pragma once

#include "app/ProjectSettings.h"
#include "sim/Loadout.h"
#include "sim/World.h"

#include "mealkit/game/Headless.h"

// Headless entry point (mealkit/game/Headless.h): functions the engine calls when running only the World without window/renderer.
// The racing_headless executable is built from sim/ + app/Headless.cpp only, so view/ and renderer headers aren't used here.
// GameSession (windowed game, editor) uses the same functions for match start and bot input.
namespace racing {

struct Headless {
    using World = racing::World;
    using TuningType = Tuning;
    using ProjectSettingsType = ProjectSettings;
    using LoadoutType = Loadout; // balance runs list each player's choice and its win rate

    // Match start: the vehicles from the loadouts, the track from the scene
    static void startWorld(World& world, const mealkit::game::MatchInfo& match, const Tuning& tuning, const mealkit::scene::Scene& flatScene,
                           mealkit::asset::ModelCache& models, u32 physicsThreads);
    // The rule files a match runs on. startWorld reads them for a new match, GameSession::reloadData puts edited ones into a running
    // match (solo play). false: errors say why
    struct Rules {
        mealkit::sim::Table<VehicleKind> vehicles;
        mealkit::sim::Table<FlowRow> flowRows;     // tables/flow.table: what the composed systems' events do
        mealkit::systems::Composition composition; // game.compose: which module systems the match, the cars and the zones have
    };
    static bool loadRules(Rules& rules, std::vector<std::string>& errors);
    // The round of the match for the balance runs (mealkit/game/Rounds.h): the winner is a player, or nobody when a computer driver won
    static void round(const World& world, mealkit::game::RoundInfo& out);
    // Scripted input (--bot): the computer drives for the player
    static mealkit::session::PlayerInput botInput(u32 tick, u8 player);
    // Bot match start data: a different vehicle per player (puts the loadout path into determinism tests)
    static void botLoadout(u8 player, mealkit::session::Session& session);
    // Default port/player count from project settings
    static void defaults(mealkit::game::MatchOptions& options, const ProjectSettings& project);
};

} // namespace racing

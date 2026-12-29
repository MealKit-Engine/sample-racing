#include "app/Headless.h"

#include "sim/Loadout.h"
#include "sim/Systems.h"

#include "mealkit/core/Log.h"
#include "mealkit/data/Tables.h"
#include "mealkit/game/Loadout.h"

#include <cstring>

using namespace mealkit;

namespace racing {

// Tables are read from files every match (per-match loading, docs/CODING_MODEL.md "Asset references and loading").
bool Headless::loadRules(Rules& rules, std::vector<std::string>& errors) {
    data::loadTable(rules.vehicles);
    data::loadTable(rules.flowRows);
    return systems::loadComposition(rules.composition, errors);
}

void Headless::startWorld(World& world, const game::MatchInfo& match, const Tuning& tuning, const scene::Scene& flatScene,
                          asset::ModelCache& models, u32 physicsThreads) {
    Rules rules;
    std::vector<std::string> problems;
    if (!loadRules(rules, problems))
        for (const std::string& problem : problems) MEALKIT_ERROR("%s", problem.c_str());
    std::vector<u32> vehicles(match.playerCount, 0u); // match start data (players who didn't send one get the first vehicle)
    for (u32 p = 0; p < match.playerCount; ++p) {
        Loadout l;
        if (game::readLoadout(match, p, l)) vehicles[p] = l.vehicle;
    }
    world.reset(match.seed, match.playerCount, tuning, rules.vehicles, vehicles, flatScene, models,
                reflect::tickRate(), rules.composition, rules.flowRows, physicsThreads); // tick rate: mealkit.project (goes into the content hash)
}

session::PlayerInput Headless::botInput(u32, u8) {
    GameInput g;
    g.buttons = kButtonAuto;
    session::PlayerInput pi;
    std::memcpy(pi.bytes, &g, sizeof(g));
    return pi;
}

void Headless::botLoadout(u8 player, session::Session& session) {
    Loadout l;
    l.vehicle = player % 3u; // tables/vehicles.table order
    game::setLoadout(session, l);
}

void Headless::round(const World& world, game::RoundInfo& out) {
    const matchflow::MatchFlow flow = matchFlow(world.state);
    out = {flow.round, flow.phase == MatchPhase::Playing, flow.roundWinner}; // kNoSide is game::kNoWinner
}

void Headless::defaults(game::MatchOptions& options, const ProjectSettings& project) {
    if (options.port == 0) options.port = project.defaultPort;
    if (options.maxPlayers == 0) options.maxPlayers = project.defaultMaxPlayers;
}

} // namespace racing

MEALKIT_HEADLESS_GAME(racing::Headless)

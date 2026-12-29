// Match flow: the matchflow module's system under `kind Match` in assets/game.compose gives the phases (countdown, race, result, results screen).
// updateMatch steps it itself (Runner::stepByGame), and ends the round when the race is over: every player finished, or afterWinner
// ran out since the first car crossed the line.
#include "sim/Systems.h"

namespace racing {
namespace {

void onRaceStart(World& world) {
    WorldState& s = world.state;
    if (matchFlow(s).round > 1) placeOnGrid(world);
    s.raceStart = s.tick;
    for (auto [id, r] : s.racers) r.lapStart = s.tick;
    world.events.push(makeEvent(EventKind::RaceStart, kNoPlayer, {}, static_cast<f32>(world.laps)));
}

void stepMatch(World& world) {
    WorldState& s = world.state;
    matchflow::Match* match = s.parts.edit<matchflow::Match>("Match", 0, "matchflow");
    if (!match) return; // not in game.compose: no phases (matchFlow)
    match->present = 0;
    for (u32 i = 0; i < s.playerCount; ++i)
        if (s.slots[i].connected) match->present |= 1u << i;
    match->alive = match->present;
    const MatchPhase before = match->flow.phase;
    world.systems.stepSystem(s.parts, s.tick, "matchflow");
    onPhaseChange(world, before);
}

bool raceOver(const World& world) {
    const WorldState& s = world.state;
    if (!s.firstFinish) return false;
    if (s.tick - s.firstFinish >= world.tuning.afterWinner.value) return true;
    for (u32 i = 0; i < s.playerCount; ++i) {
        const Racer* r = playerRacer(s, i);
        if (s.slots[i].connected && r && !r->finished) return false;
    }
    return true;
}

} // namespace

matchflow::MatchFlow matchFlow(const WorldState& state) {
    if (const matchflow::Match* match = state.parts.find<matchflow::Match>("Match", 0, "matchflow")) return match->flow;
    matchflow::MatchFlow endless;
    endless.phase = MatchPhase::Playing;
    return endless;
}

void onPhaseChange(World& world, MatchPhase before) {
    const MatchPhase phase = matchFlow(world.state).phase;
    if (phase == before) return;
    if (phase == MatchPhase::Playing) onRaceStart(world);
    if (phase == MatchPhase::RoundEnd) world.events.push(makeEvent(EventKind::RaceEnd, kNoPlayer, {}, 0.0f));
}

void startMatch(World& world) { stepMatch(world); } // the first transition (countdown, or straight into the race)

void updateMatch(World& world) {
    WorldState& s = world.state;
    stepMatch(world);
    const matchflow::MatchFlow flow = matchFlow(s);
    if (flow.phase == MatchPhase::Countdown) { // 3, 2, 1
        const u32 left = flow.phaseEnd.remaining(s.tick);
        if (left > 0 && left % world.tickRate == 0)
            world.events.push(makeEvent(EventKind::Countdown, kNoPlayer, {}, static_cast<f32>(left / world.tickRate)));
    }
    if (flow.phase != MatchPhase::Playing || !raceOver(world)) return;
    f32 winner = -1.0f; // a computer driver won: no player did
    for (auto [id, r] : s.racers)
        if (r.place == 1 && r.player != kNoPlayer) winner = static_cast<f32>(r.player);
    if (world.systems.actMatch(s.parts, "matchflow", "finishRound", winner, s.tick)) onPhaseChange(world, flow.phase);
}

bool raceOn(const World& world) { return matchFlow(world.state).phase == MatchPhase::Playing; }

} // namespace racing

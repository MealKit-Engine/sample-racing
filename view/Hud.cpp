#include "view/Hud.h"

#include "vehicle/view/VehicleView.h"

#include <algorithm>
#include <cstdio>

using namespace mealkit;

namespace racing {

std::string raceTime(f32 seconds) {
    const u32 hundredths = static_cast<u32>(std::max(seconds, 0.0f) * 100.0f + 0.5f);
    char text[32];
    std::snprintf(text, sizeof(text), "%u:%02u.%02u", hundredths / 6000, hundredths / 100 % 60, hundredths % 100);
    return text;
}

void fillHud(const World& world, u8 localPlayer, const ViewTuning& look, const std::array<std::string, session::kMaxPlayers>& names,
             const loc::Strings& strings, f32 bestLap, HudVm& vm) {
    const WorldState& state = world.state;
    const matchflow::MatchFlow flow = matchFlow(state);
    const auto seconds = [&](u32 ticks) { return static_cast<f32>(ticks) * world.tickDt; };
    const u32 left = flow.phaseEnd.remaining(state.tick);
    vm.countdown = flow.phase == MatchPhase::Countdown ? (left + world.tickRate - 1) / world.tickRate : 0;
    vm.racers = state.racers.count();
    vm.laps = world.laps;
    vm.record = bestLap > 0.0f ? raceTime(bestLap) : std::string();

    const Racer* me = playerRacer(state, localPlayer);
    const bool race = flow.phase == MatchPhase::Playing;
    const u32 lapTicks = me && race && !me->finished ? state.tick - me->lapStart : 0;
    vm.place = me ? me->place : 0;
    vm.lap = me ? std::min(me->laps + 1, world.laps) : 1;
    vm.time = raceTime(me && me->finished ? seconds(me->lastLap) : seconds(lapTicks));
    vm.best = me && me->bestLap ? raceTime(seconds(me->bestLap)) : std::string();
    vm.speed = me ? static_cast<u32>(vehicle::kmPerHour(me->drive) + 0.5f) : 0;
    vm.speedRatio = me ? vehicle::speedRatio(me->drive, driveOf(world, *me)) : 0.0f;
    vm.boost = me && state.parts.value("Racer", state.slots[localPlayer].racer.slot, "enginePower", 1.0f) > 1.0f;
    vm.go = me && race && me->laps == 0 && lapTicks < world.tickRate;
    vm.lastLap = me && race && world.laps > 1 && me->laps + 1 == world.laps && lapTicks < 2 * world.tickRate;
    vm.lost = me && race && !me->finished && me->lost * 2 > world.tickRate;
    vm.backwards = me && race && !me->finished && me->backwards && !vm.lost;
    vm.finished = me && me->finished;

    // The table by place. With more cars than rows my own takes the last one
    std::array<const Racer*, kMaxRacers + session::kMaxPlayers> order{};
    u32 first = 0;
    for (auto [id, r] : state.racers) {
        if (r.place >= 1 && r.place <= order.size()) order[r.place - 1] = &r;
        if (r.place == 1) first = r.finished;
    }
    vm.rowsCount = 0;
    for (u32 i = 0; i < order.size() && order[i] && vm.rowsCount < vm.rows.size(); ++i) {
        const bool last = vm.rowsCount + 1 == vm.rows.size();
        const Racer& r = last && me && me->place > i + 1 ? *me : *order[i];
        RacerRowVm& row = vm.rows[vm.rowsCount++];
        const bool computer = r.player == kNoPlayer;
        row.place = r.place;
        row.name = computer ? strings.format("hud.computer", {{"number", std::to_string(r.grid + 1)}}) : names[r.player];
        if (!r.finished) row.note = strings.format("hud.rowLap", {{"lap", std::to_string(std::min(r.laps + 1, world.laps))}});
        else row.note = r.place == 1 ? raceTime(seconds(r.finished - state.raceStart)) : "+" + raceTime(seconds(r.finished - first));
        row.you = r.player == localPlayer;
        row.color = carColor(look, state, r);
        row.ping = 0;
        row.pingGood = row.pingBad = false;
    }
}

} // namespace racing

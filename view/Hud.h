#pragma once

#include "sim/World.h"
#include "view/ViewTuning.h"

#include "mealkit/core/Reflect.h"
#include "mealkit/loc/Strings.h"
#include "screens/view/Chat.h" // source module modules/screens

#include <array>
#include <string>

// View models for game screen UI (mealkit/ui/Ui.h). The view side fills state -> view model every frame, and assets/ui/*.ui binds by field name.
// The UI only reads these values.
namespace racing {

MEALKIT_STRUCT(RacerRowVm) {
    MEALKIT_FIELD(mealkit::u32, place, 0, "Place");
    MEALKIT_FIELD(std::string, name, {}, "Name");
    MEALKIT_FIELD(std::string, note, {}, "Lap, or the time after the first when finished");
    MEALKIT_FIELD(bool, you, false, "My row");
    MEALKIT_FIELD(mealkit::Color, color, {}, "Color");
    MEALKIT_FIELD(mealkit::u32, ping, 0, "Round trip to the host (ms)");
    MEALKIT_FIELD(bool, pingGood, false, "Ping is shown (good)");
    MEALKIT_FIELD(bool, pingBad, false, "Ping is shown (bad)");
};

MEALKIT_VIEWMODEL(HudVm) {
    MEALKIT_FIELD(mealkit::u32, place, 1, "My place");
    MEALKIT_FIELD(mealkit::u32, racers, 1, "Cars in the race");
    MEALKIT_FIELD(mealkit::u32, lap, 1, "My lap");
    MEALKIT_FIELD(mealkit::u32, laps, 1, "Laps of the race");
    MEALKIT_FIELD(std::string, time, {}, "This lap");
    MEALKIT_FIELD(std::string, best, {}, "My best lap of this race (empty: none yet)");
    MEALKIT_FIELD(std::string, record, {}, "My best lap ever (save, empty: none yet)");
    MEALKIT_FIELD(mealkit::u32, speed, 0, "Speed (km/h)");
    MEALKIT_FIELD(mealkit::f32, speedRatio, 0.0f, "Speed (0 to 1: top speed)");
    MEALKIT_FIELD(bool, boost, false, "The engine has more power for a moment");
    MEALKIT_FIELD(mealkit::u32, countdown, 0, "Countdown (s, 0: none)");
    MEALKIT_FIELD(bool, go, false, "The race has just begun");
    MEALKIT_FIELD(bool, backwards, false, "Going the wrong way");
    MEALKIT_FIELD(bool, lost, false, "A shortcut that doesn't count: back to the track");
    MEALKIT_FIELD(bool, lastLap, false, "The last lap has just begun");
    MEALKIT_FIELD(bool, finished, false, "I have finished");
    MEALKIT_LIST(RacerRowVm, rows, 8, "Places");
    MEALKIT_LIST(screens::ChatLineVm, chat, 5, "Chat (the newest lines, for a moment)");
    MEALKIT_FIELD(bool, chatOpen, false, "Typing a chat line");
    MEALKIT_FIELD(std::string, chatDraft, {}, "Chat line being typed");
    MEALKIT_FIELD(std::string, waiting, {}, "Whose input the match waits for (a player setting turns it off)");
};

MEALKIT_VIEWMODEL(NameTagVm) {
    MEALKIT_FIELD(std::string, name, {}, "Name");
    MEALKIT_FIELD(bool, you, false, "Me");
    MEALKIT_FIELD(bool, speaking, false, "Speaking in voice chat");
    MEALKIT_FIELD(mealkit::Color, color, {}, "Player color");
};

std::string raceTime(f32 seconds); // 1:02.35

// State -> HUD (every frame). names: a name per player index (set in the lobby). bestLap: from the save, 0 = none
void fillHud(const World& world, u8 localPlayer, const ViewTuning& look, const std::array<std::string, mealkit::session::kMaxPlayers>& names,
             const mealkit::loc::Strings& strings, f32 bestLap, HudVm& vm);

} // namespace racing

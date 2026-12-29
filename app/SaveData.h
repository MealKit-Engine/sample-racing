#pragma once

#include "mealkit/core/Reflect.h"
#include "mealkit/core/Types.h"

#include <array>
#include <string>

// Progress data (mealkit/game/Save.h): saves/progress.save in the user folder. Only records that persist outside matches; the simulation doesn't read it.
// Adding or removing fields still reads old files (missing fields get defaults). When a meaning changes, bump kSaveVersion and move it in migrate.
namespace racing {

inline constexpr mealkit::u32 kSaveVersion = 1;

MEALKIT_STRUCT(SaveData) {
    MEALKIT_FIELD(mealkit::u32, racesStarted, 0, "Races started");
    MEALKIT_FIELD(mealkit::u32, wins, 0, "Races won");
    MEALKIT_FIELD(mealkit::f32, bestLap, 0.0f, "Best lap ever (s, 0: none yet)");
    MEALKIT_FIELD(mealkit::u32, lobbyChoice, 0, "Vehicle picked in the lobby (row of tables/vehicles.table)");
    MEALKIT_FIELD(std::string, playerName, {}, "My name in the lobby (empty: the account's name)");
};

} // namespace racing

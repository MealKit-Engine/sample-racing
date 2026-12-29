#pragma once

#include "mealkit/core/Reflect.h"
#include "mealkit/core/Types.h"

// Match start data (mealkit/game/Loadout.h): each player picks it before the match, and the host confirms it at start and sends it to everyone.
// Match start (Headless::startWorld) and the late join command (sim/Commands.cpp) copy it into the player slot. Sent via memcpy, so no strings.
namespace racing {

MEALKIT_STRUCT(Loadout) {
    MEALKIT_FIELD(mealkit::u32, vehicle, 0, "Vehicle (row of tables/vehicles.table)");
};

} // namespace racing

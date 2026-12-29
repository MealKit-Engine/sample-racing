#pragma once

#include "mealkit/core/Composition.h"
#include "mealkit/core/Reflect.h"
#include "mealkit/sim/Table.h"
#include "vehicle/sim/Vehicle.h" // source module modules/vehicle

// Definition data tables (docs/CODING_MODEL.md "Many items of the same shape"): assets/tables/*.table, editor [Tables] panel.
namespace racing {

// What can be driven: the lobby offers the first three rows (lobby.option1 to 3 in assets/strings)
MEALKIT_STRUCT(VehicleKind) {
    MEALKIT_FIELD(vehicle::Tuning, drive, {}, "Driving");
    MEALKIT_FIELD(std::string, body, "", "Body model (view only, empty: a box)");
    MEALKIT_FIELD(std::string, wheel, "", "Wheel model, its axle along x (view only, empty: a box)");
};
MEALKIT_TABLE(VehicleKind, "tables/vehicles.table", 0);

// Flow rows: one event of a composed system -> one action (engine docs/MODULES.md "Flow rows"): boost pads, a boost for landing a jump
using mealkit::systems::FlowRow;
MEALKIT_TABLE(FlowRow, "tables/flow.table", 0);

} // namespace racing

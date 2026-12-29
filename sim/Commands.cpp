// Confirmed command processing: at the very start of World::step(), this tick's commands in player index -> send order.
#include "sim/Systems.h"

namespace racing {

void applyCommands(World& world, const mealkit::session::TickInputs& inputs) {
    mealkit::sim::forEachCommand(inputs, [&](const mealkit::sim::Command& c) {
        if (mealkit::sim::Presence p; mealkit::sim::readPresence(c, p)) setPresence(world, p);
    });
}

} // namespace racing

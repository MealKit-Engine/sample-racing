#pragma once

#include "sim/World.h"

#include "mealkit/sim/Commands.h"

// sim/ system functions. World::step() calls them directly in a fixed order (World.cpp).
namespace racing {

// Racers.cpp
void createRacers(World& world);  // match start: players in slot order, then computer drivers; everyone on the grid
void placeOnGrid(World& world);   // a new race with the same cars
void driveRacers(World& world);   // input or computer driver -> tires
void senseRacers(World& world);   // physics results -> position, way made, laps, places
void setPresence(World& world, const mealkit::sim::Presence& presence); // connect/disconnect mid-match (engine command)

// Driver.cpp: what a computer driver does this tick
vehicle::Input driveByComputer(const World& world, Id<Racer> id, const Racer& racer);

// Match.cpp
void startMatch(World& world);
void updateMatch(World& world); // phase changes (start of step) and the end of the race
void onPhaseChange(World& world, MatchPhase before); // what the game does when a race starts or ends
bool raceOn(const World& world); // between "go" and the end of the race

// Commands.cpp
void applyCommands(World& world, const mealkit::session::TickInputs& inputs);

// Zones.cpp: scene objects that game.compose gives systems
void addSceneKinds(std::vector<const char*>& kinds);
void placeSceneParts(World& world, const mealkit::scene::Scene& scene);

} // namespace racing

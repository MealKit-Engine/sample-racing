#pragma once

#include "mealkit/core/Reflect.h"

// Scene object kinds declared by the game (editor [Add] menu). The World reads them at match start (sim/World.cpp loadScene).
// Values that differ per map go into these objects instead of code constants (docs/CODING_MODEL.md "Where to put numbers").
namespace racing {

// The race of this scene: laps along a closed `path` object. The first point of the path is the start line and its direction the way around.
// Move the points in the editor and the road, the grid, the laps and the computer drivers follow
MEALKIT_OBJECT(Track) {
    static constexpr const char* kObjectLabel = "Race track";
    static constexpr mealkit::u32 kObjectFlags = mealkit::reflect::kObjectMarker;
    MEALKIT_FIELD(std::string, path, "", "Path to follow (name of a closed path object)");
    MEALKIT_FIELD(mealkit::u32, laps, 3, "Laps|range=1..99");
    MEALKIT_FIELD(mealkit::f32, width, 12.0f, "Road width|range=4..40|unit=m");
};

// Where cars may be: falling below the bottom puts a car back on the track
MEALKIT_OBJECT(MatchArea) {
    static constexpr const char* kObjectLabel = "Match area";
    static constexpr mealkit::u32 kObjectFlags = mealkit::reflect::kObjectArea;
};

// An area whose enter and exit events drive rows of tables/flow.table (a boost pad). Composed as `kind Zone` in assets/game.compose
MEALKIT_OBJECT(Zone) {
    static constexpr const char* kObjectLabel = "Zone";
    static constexpr mealkit::u32 kObjectFlags = mealkit::reflect::kObjectArea;
    MEALKIT_FIELD(std::string, tag, "", "Tag|The name the from column of flow.table uses for this object|pick=list:flow.from");
};

} // namespace racing

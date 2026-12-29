// Zones (source module modules/objects): scene areas composed in assets/game.compose. What happens in one is a row of tables/flow.table.
#include "sim/Systems.h"

#include "mealkit/scene/SceneParts.h"
#include "objects/sim/Objects.h" // source module modules/objects

namespace racing {

namespace scene = mealkit::scene;

MEALKIT_SCENE_PART(zone, Zone, "objects.trigger", objects::Trigger) {
    const scene::Bounds b = scene::areaBounds(entity);
    part.center = (b.min + b.max) * 0.5f;
    part.halfSize = (b.max - b.min) * 0.5f;
    return object.tag;
}

void addSceneKinds(std::vector<const char*>& kinds) { scene::addPartKinds(kinds); }

void placeSceneParts(World& world, const scene::Scene& level) { scene::placeParts(world.systems, world.state.parts, level); }

} // namespace racing

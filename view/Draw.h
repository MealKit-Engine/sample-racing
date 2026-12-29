#pragma once

#include "sim/World.h"
#include "view/ViewTuning.h"

#include "mealkit/render/DrawList.h"
#include "mealkit/render/ModelDraw.h" // asset::ModelCache + its drawing
#include "mealkit/render/Renderer.h"
#include "mealkit/scene/Scene.h"

#include <vector>

// Scene drawing. Simulation state is only read.
namespace racing {

// The road of a scene's Track object as flat boxes along its path, made once per scene (view only: cars drive on the scene's solids)
struct Road {
    std::vector<mealkit::render::InstanceData> pieces;

    void build(const mealkit::scene::Scene& flatScene, const RoadLook& look);
    void draw(mealkit::render::MeshId box, mealkit::render::DrawList& out) const;
};

// The pose each car and wheel was drawn with last frame (generation 0 = none), for the velocity pass of TAA and motion blur
struct CarPoses {
    struct Pose {
        Vec3 position;
        Quat rotation;
        u32 generation = 0;
    };
    std::vector<Pose> bodies, wheels; // wheels: car slot * 4 + wheel
};

// Scene environment, point lights and reflection probes -> view (frame points at the lists: they must live for the frame)
void applyEnvironment(const mealkit::scene::Scene& scene, mealkit::asset::ModelCache& models, std::vector<mealkit::render::PointLight>& lights,
                      std::vector<mealkit::render::ReflectionProbe>& probes, mealkit::render::FrameParams& frame);
// Static scene objects (areas and markers aren't drawn; a Zone is drawn as a pad on the road)
void drawScene(const mealkit::scene::Scene& scene, mealkit::asset::ModelCache& models, const Vec3& eye, mealkit::f64 viewTime,
               mealkit::render::DrawList& out);
// Cars and wheels interpolated by alpha between the previous and current tick, in the driver's color
void drawCars(const World& world, const WorldState& previous, const WorldState& current, f32 alpha, const ViewTuning& look,
              mealkit::asset::ModelCache& models, CarPoses& poses, mealkit::render::DrawList& out);

} // namespace racing

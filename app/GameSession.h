#pragma once

#include "app/ProjectSettings.h"
#include "app/SaveData.h"
#include "dialogue/view/DialogueBox.h" // source module modules/dialogue
#include "screens/app/ScreensSystem.h" // source module modules/screens
#include "sim/World.h"
#include "view/Camera.h"
#include "view/Draw.h"
#include "view/Hud.h"
#include "view/LocalInput.h"
#include "view/ViewTuning.h"

#include "mealkit/asset/ModelCache.h"
#include "mealkit/game/SimulationGame.h"
#include "mealkit/render/DrawList.h"
#include "mealkit/render/Renderer.h"
#include "mealkit/render/SceneDraw.h"
#include "mealkit/scene/Scene.h"
#include "mealkit/session/Session.h"
#if MEALKIT_HAS_AUDIO // the audio engine module is optional (tools/module.ps1 remove audio)
#include "mealkit/audio/Audio.h"
#endif

#include <array>
#include <string>
#include <vector>

// Running one match: runs the simulation (sim/) every confirmed tick, sends local input, and draws the view (view/).
// The shipping game (main.cpp) uses this class directly, and the general-purpose editor uses it through the game DLL (GameModule.cpp).
namespace racing {

class GameSession final : public mealkit::game::SimulationGame<World> {
public:
    using ProjectSettingsType = ProjectSettings; // game items in the editor [Project Settings] window
    using ViewTuningType = ViewTuning;           // view tuning (assets/view.tuning, "View" tab of the [Tuning] panel)
    using EventType = GameEvent;                 // tick events ([Feedback] panel, assets/game.feedback)

    GameSession() = default;
    GameSession(const GameSession&) = delete;
    GameSession& operator=(const GameSession&) = delete;

    void start(mealkit::game::GameContext& ctx, const mealkit::scene::Scene& scene, const mealkit::game::PlayOptions& options) override;
    void stop(mealkit::game::GameContext& ctx) override;
    bool menus() const override { return true; } // title/menu/lobby/results screens (modules/screens)
    void update(mealkit::game::GameContext& ctx, mealkit::f64 dt) override;
    void buildFrame(mealkit::game::GameContext& ctx, mealkit::f64 now, mealkit::render::FrameParams& frame,
                    mealkit::render::DrawList& out) override;
    bool reloadData(std::vector<std::string>& errors) override; // tables and game.compose edited during solo play
    void lobby(mealkit::session::Session& session, const mealkit::game::PlayOptions& options, const std::string& userFolder) override;
    void debugUi(mealkit::game::GameContext& ctx) override;

private:
    void loadSave(const std::string& userFolder);
    void onTick(mealkit::game::GameContext& ctx, const World& world); // events of a confirmed tick -> sounds, effects, save, music
    void updateHud(mealkit::game::GameContext& ctx);
    void tireDust(mealkit::game::GameContext& ctx, const World& world);
    void setScene(const mealkit::scene::Scene& scene, const ViewTuning& look);

    screens::Flow m_flow;                                 // screen flow (menu, lobby, pause, results)
    dialogue::Box m_dialogue;                             // conversations, when assets/game.compose uses them (`use dialogue`)
    mealkit::scene::Scene m_scene;                        // the flattened match scene (also drawn behind menus)
    const mealkit::scene::Scene* m_sceneSource = nullptr; // the source m_scene was made from
    mealkit::render::SceneDraw m_sceneDraw;               // draws m_scene
    Road m_road;                                          // of m_scene
    mealkit::game::PlayOptions m_options;
    GameCamera m_camera;     // the chase camera and the scene's virtual cameras
    GameCamera m_menuCamera; // behind the menu/lobby
    MatchPhase m_lastPhase = MatchPhase::Waiting;
    LocalInput m_input;
    CarPoses m_poses;
    std::vector<mealkit::render::ReflectionProbe> m_probes; // filled every frame
    std::vector<mealkit::render::PointLight> m_lights;      // filled every frame
    mealkit::f64 m_cameraTime = 0.0, m_menuTime = 0.0;      // last buildFrame times (camera dt)
    mealkit::f64 m_viewTime = 0.0, m_nextDust = 0.0;        // clock for view effects (sum of update dt)
    // Game screen UI (assets/ui): HUD and name tags above the cars of the other players (world-space UI)
    mealkit::u32 m_hud = 0, m_nameTag = 0;
    HudVm m_hudVm;
    std::array<NameTagVm, mealkit::session::kMaxPlayers> m_tagVms; // must live until drawAt draws them
    SaveData m_save; // progress data (saves/progress.save)
    bool m_saveLoaded = false;
#if MEALKIT_HAS_AUDIO
    void engineSounds(mealkit::game::GameContext& ctx, bool on);
    std::vector<mealkit::audio::Handle> m_engines; // per car slot
#endif
};

} // namespace racing

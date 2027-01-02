#include "app/GameSession.h"
#include "app/Headless.h"
#include "sim/Loadout.h"

#include "vehicle/view/VehicleView.h" // source module modules/vehicle

#include "mealkit/feedback/Feedback.h"
#include "mealkit/game/GameData.h"
#include "mealkit/game/LiveData.h"
#include "mealkit/game/Loadout.h"
#include "mealkit/game/MatchService.h"
#include "mealkit/game/Save.h"
#include "mealkit/loc/Strings.h"
#include "mealkit/platform/Window.h"
#include "mealkit/settings/Settings.h"
#include "mealkit/sim/Commands.h"
#include "mealkit/ui/Ui.h"

#if MEALKIT_DEBUG_UI
#include <imgui.h>
#endif

#include <algorithm>
#include <cstring>

using namespace mealkit;

namespace racing {
namespace {

// Lobby choice in tables/vehicles.table row order: the screens module's lobby options, named in assets/strings
constexpr const char* kVehicleKeys[] = {"lobby.option1", "lobby.option2", "lobby.option3"};

u32 memberVehicle(const session::LobbyMember& member) {
    Loadout l;
    game::readLobbyLoadout(member, l);
    return l.vehicle;
}

} // namespace

void GameSession::loadSave(const std::string& userFolder) {
    if (m_saveLoaded) return;
    game::readSave(m_save, userFolder, "progress", kSaveVersion);
    m_saveLoaded = true;
}

// Before the match: loadout (bots get a different vehicle per player, people the one chosen in the lobby = save)
void GameSession::lobby(session::Session& session, const game::PlayOptions& options, const std::string& userFolder) {
    if (options.bot) {
        Headless::botLoadout(session.localPlayer(), session);
        return;
    }
    loadSave(userFolder);
    Loadout l;
    l.vehicle = m_save.lobbyChoice;
    game::setLoadout(session, l);
}

bool GameSession::reloadData(std::vector<std::string>& errors) {
    if (!sim().started()) return false;
    Headless::Rules rules;
    if (!Headless::loadRules(rules, errors)) return false;
    bool ok = true;
    sim().modifyWorlds([&](World& world) { // the shadow World comes to the same answer as the real one
        errors.clear();
        ok = world.systems.reload(rules.composition, rules.flowRows, world.state.parts, world.state.tick, errors);
        if (ok) game::updateRows(world.vehicles, rules.vehicles); // cars that exist keep the body they were made with
    });
    return ok;
}

void GameSession::setScene(const scene::Scene& scene, const ViewTuning& look) {
    m_scene = scene::flattened(scene); // parents and children to world coordinates (simulation and drawing only see the flat list)
    m_sceneSource = &scene;
    m_road.build(m_scene, look.road);
    m_sceneDraw.load(m_scene, &reflect::moduleObjectTypes());
}

void GameSession::start(game::GameContext& ctx, const scene::Scene& scene, const game::PlayOptions& options) {
    const ViewTuning& look = ctx.viewTuning<ViewTuning>();
    setScene(scene, look);
    m_options = options;
    Tuning tuning;
    game::loadTuning(reflect::typeOf<Tuning>(), &tuning, options.tuningPath);
    const game::MatchInfo match = game::matchInfo(ctx.session); // seed, player count, match data, per-player loadouts
    sim().start(options, game::tickDt(), [&](World& world, u32 physicsThreads) {
        Headless::startWorld(world, match, tuning, m_scene, ctx.models, physicsThreads); // same match start as headless
    });
    m_camera.load(m_scene, look.camera);
    m_lastPhase = MatchPhase::Waiting;
    m_input.clearLatches();
    m_poses = {};
    m_hudVm = {};
#if MEALKIT_HAS_AUDIO
    ctx.audio.setBanks({"match"});
    ctx.audio.setGlobalParam("tension", 0.0f); // the bass alone until the race starts
    ctx.audio.playMusic("race");
#endif
    loadSave(ctx.userFolder);
    ++m_save.racesStarted;
    game::writeSave(m_save, ctx.userFolder, "progress", kSaveVersion);
    if (!ctx.ui.isOpen(m_hud)) m_hud = ctx.ui.open("ui/hud.ui");
    if (!ctx.ui.isOpen(m_nameTag)) m_nameTag = ctx.ui.openWorld("ui/nametag.ui");
    ctx.ui.bind(m_hud, m_hudVm);
}

// Match end (back to lobby, left, disconnected): discard the World and close match screens. The save remains
void GameSession::stop(game::GameContext& ctx) {
#if MEALKIT_HAS_AUDIO
    engineSounds(ctx, false);
    ctx.audio.stopMusic(1.0f);
    ctx.audio.setSnapshot("pause", false);
#endif
    sim().stop();
    if (m_hud) ctx.ui.close(m_hud);
    if (m_nameTag) ctx.ui.close(m_nameTag);
    m_hud = m_nameTag = 0;
    m_dialogue.stop(ctx.ui);
    m_flow.stop(ctx);
    game::writeSave(m_save, ctx.userFolder, "progress", kSaveVersion);
}

#if MEALKIT_HAS_AUDIO
void GameSession::engineSounds(game::GameContext& ctx, bool on) {
    const World* world = on && sim().started() ? &sim().world() : nullptr;
    m_engines.resize(std::max<size_t>(m_engines.size(), world ? world->state.racers.capacity() : 0));
    if (!world) {
        for (audio::Handle& engine : m_engines) ctx.audio.stop(engine, 0.3f);
        m_engines.clear();
        return;
    }
    for (auto [id, r] : world->state.racers) {
        audio::Handle& engine = m_engines[id.slot];
        if (!ctx.audio.playing(engine)) engine = ctx.audio.play("engine", r.position);
        ctx.audio.setPosition(engine, r.position);
        ctx.audio.setParam(engine, "speed", vehicle::speedRatio(r.drive, driveOf(*world, r)));
    }
}
#endif

// Tires that lost their grip, and every wheel beside the road, throw up dust
void GameSession::tireDust(game::GameContext& ctx, const World& world) {
    if (m_viewTime < m_nextDust) return;
    m_nextDust = m_viewTime + ctx.viewTuning<ViewTuning>().car.dustEvery;
    for (auto [id, r] : world.state.racers) {
        const vehicle::Tuning& t = driveOf(world, r);
        if (vehicle::kmPerHour(r.drive) < 10.0f) continue;
        for (u32 w = 2; w < vehicle::kWheels; ++w) // the rear ones
            if (vehicle::hasWheel(t, w) && r.drive.wheels[w].grounded && (r.offRoad || r.drive.wheels[w].sliding))
                ctx.feedback.play("Dust", vehicle::wheelPose(r.drive, t, w, r.position, r.rotation).position - Vec3{0.0f, t.wheelRadius, 0.0f});
    }
}

void GameSession::onTick(game::GameContext& ctx, const World& world) {
    const u8 me = ctx.session.localPlayer();
    for (const GameEvent& e : world.events) {
        ctx.feedback.trigger(e, me); // sound/shake/flash are decided by the feedback table
        if (e.player != me || m_options.bot) continue;
        if (e.kind == EventKind::Lap && (m_save.bestLap <= 0.0f || e.value < m_save.bestLap)) m_save.bestLap = e.value;
        if (e.kind == EventKind::Finish && e.value == 1.0f) ++m_save.wins;
        if (e.kind == EventKind::Lap || e.kind == EventKind::Finish) game::writeSave(m_save, ctx.userFolder, "progress", kSaveVersion);
    }
    // Cutscenes flow rows ask for (camrig.cutscene in game.compose)
    m_camera.cue.update(world.state.parts, m_camera.brain, m_camera.cutscenes);
    const MatchPhase phase = matchFlow(world.state).phase;
    if (phase == m_lastPhase) return;
    m_lastPhase = phase;
    m_camera.brain.setActive(ctx.viewTuning<ViewTuning>().camera.resultsCamera, phase >= MatchPhase::RoundEnd); // game code only switches cameras on/off
#if MEALKIT_HAS_AUDIO
    ctx.audio.setGlobalParam("tension", phase == MatchPhase::Playing ? 1.0f : phase >= MatchPhase::RoundEnd ? 0.5f : 0.0f); // drums and lead while racing
    if (phase == MatchPhase::Playing) ctx.audio.say2D("line_go");
    if (phase == MatchPhase::RoundEnd) ctx.audio.stinger("stinger", audio::Quantize::Bar);
#endif
}

void GameSession::updateHud(game::GameContext& ctx) {
    session::Session& session = ctx.session;
    const World& world = sim().world();
    const ViewTuning& look = ctx.viewTuning<ViewTuning>();
    std::array<std::string, session::kMaxPlayers> names;
    for (u32 i = 0; i < names.size(); ++i) names[i] = screens::Flow::playerName(session, i);
    fillHud(world, session.localPlayer(), look, names, ctx.strings, m_save.bestLap, m_hudVm);
    // Network display for players (turned off in player settings): per-player ping, and who it is when stalled waiting for input
    const bool showNet = ctx.settings.values().gameplay.showNetwork && !session.isOffline();
    m_hudVm.waiting.clear();
    if (!showNet) return;
    u32 hostPlayer = 0; // not always the first: another player takes over when the host leaves
    for (const session::LobbyMember& member : session.lobbyMembers())
        if (member.host) hostPlayer = member.player;
    u32 row = 0;
    for (; row < m_hudVm.rowsCount; ++row)
        for (u32 i = 0; i < world.state.playerCount; ++i) {
            const Racer* r = i == hostPlayer ? nullptr : playerRacer(world.state, i);
            if (!r || r->place != m_hudVm.rows[row].place) continue;
            m_hudVm.rows[row].ping = session.pingMs(i);
            m_hudVm.rows[row].pingBad = m_hudVm.rows[row].ping >= look.badPingMs;
            m_hudVm.rows[row].pingGood = !m_hudVm.rows[row].pingBad;
        }
    std::string list;
    for (u32 i = 0; i < world.state.playerCount; ++i)
        if (session.waitingFor() & (1u << i)) list += (list.empty() ? "" : ", ") + names[i];
    if (!list.empty()) m_hudVm.waiting = ctx.strings.format("hud.waiting", {{"names", list}});
}

void GameSession::update(game::GameContext& ctx, f64 dt) {
    session::Session& session = ctx.session;
    const ViewTuning& look = ctx.viewTuning<ViewTuning>();
    loadSave(ctx.userFolder);
    // Screen flow: opens screens matching the session phase and handles buttons (menu/lobby/pause/results/chat)
    screens::FlowGame flow;
    flow.playerColors = look.playerColors;
    flow.choices = kVehicleKeys;
    flow.memberChoice = memberVehicle;
    flow.lowestFirst = true; // the results rank by place
    if (sim().started()) {
        const World& world = sim().world();
        if (const screens::Tuning* t = world.systems.viewSettings<screens::Tuning>("screens")) screens::applyTuning(flow, *t);
        flow.inMatch = true;
        flow.results = matchFlow(world.state).phase == MatchPhase::Results;
        flow.playerCount = world.state.playerCount;
        for (u32 i = 0; i < world.state.playerCount; ++i)
            if (const Racer* r = playerRacer(world.state, i)) flow.score[i] = r->place;
    }
    m_flow.update(ctx, flow, screens::saveFields(m_save), screens::hudChat(m_hudVm, m_hud), dt);
    if (m_flow.takeSaveChanged()) game::writeSave(m_save, ctx.userFolder, "progress", kSaveVersion);
    if (!sim().started()) {
        if (ctx.scene && ctx.scene != m_sceneSource) setScene(*ctx.scene, look); // the track behind the menu
        return;
    }

    if (!m_flow.blocksInput()) { // during pause/chat/results: no gas and the camera stays
        m_camera.control(ctx.window, ctx.actions, sim().world().systems);
        m_input.poll(ctx.actions);
        if (ctx.actions.pressed("menu.settings")) ctx.settings.open(); // standard settings screen
    } else
        m_camera.release(ctx.window);

    // Every confirmed tick: build and send local input, and turn tick events into sounds and effects
    auto sample = [&](u32 tick) {
        if (m_options.bot) return Headless::botInput(tick, session.localPlayer());
        // a cutscene blocks only input, never the simulation
        const GameInput input = m_flow.blocksInput() || m_camera.brain.blocksInput() ? GameInput{} : m_input.sample(ctx.actions);
        m_input.clearLatches();
        session::PlayerInput pi;
        std::memcpy(pi.bytes, &input, sizeof(input));
        return pi;
    };
    if (!m_flow.pausesSimulation()) { // pause in solo play halts the match
        m_viewTime += dt;
        sim().update(session, dt, sample, [&](const World& world) { onTick(ctx, world); });
        tireDust(ctx, sim().world());
    }
#if MEALKIT_HAS_AUDIO
    ctx.audio.setSnapshot("pause", m_flow.blocksInput()); // menus over the match: music and effects muffled
    engineSounds(ctx, !m_flow.pausesSimulation());
#endif
    updateHud(ctx);
    // The conversation box: a press goes out as a confirmed command, so everyone sees the same conversation
    const World& world = sim().world();
    if (const auto press = m_dialogue.update(ctx.ui, ctx.strings, world.systems, world.state.parts, dt)) sim::sendCommand(session, *press);
#if MEALKIT_HAS_AUDIO
    m_dialogue.speak(ctx.audio, world.systems, world.state.parts, m_viewTime); // <<voice>> lines
#endif
}

void GameSession::buildFrame(game::GameContext& ctx, f64 now, render::FrameParams& frame, render::DrawList& out) {
    const ViewTuning& look = ctx.viewTuning<ViewTuning>();
    const f32 fov = ctx.settings.values().display.fov;
    if (!sim().started()) { // behind the menu/lobby: slowly circles the track
        camera::Brain& menu = m_menuCamera.brain;
        menu.setFallback(look.camera.menu);
        camera::BrainInput in;
        in.dt = static_cast<f32>(std::clamp(now - m_menuTime, 0.0, 0.1));
        in.defaultFov = fov;
        m_menuTime = now;
        menu.update(in);
        menu.apply(ctx.viewport, look.camera.nearPlane, look.camera.farPlane, frame);
        applyEnvironment(m_sceneDraw.undrawn(), ctx.models, m_lights, m_probes, frame);
        m_sceneDraw.draw(ctx.models, frame, now, out);
        drawZones(m_sceneDraw.undrawn(), now, ctx.models.boxMesh(), out);
        m_road.draw(ctx.models.boxMesh(), out);
        return;
    }
    const World& world = sim().world();
    const WorldState& previous = sim().previous();
    const WorldState& current = world.state;
    const f32 alpha = sim().alpha();
    const f32 dt = static_cast<f32>(std::clamp(now - m_cameraTime, 0.0, 0.1)); // first frame / stalls: no jumps
    m_cameraTime = now;

    const auto drawnAt = [&](const Racer& r, Id<Racer> id) {
        const Racer* before = previous.racers.get(id);
        return lerp(before ? before->position : r.position, r.position, alpha);
    };
    const u8 me = ctx.session.localPlayer();
    const Racer* mine = playerRacer(current, me);
    Vec3 target;
    f32 wide = fov;
    if (mine) {
        target = drawnAt(*mine, current.slots[me].racer);
        m_camera.follow(mine->rotation, dt, look.camera.turn);
        wide += look.camera.speedFov * vehicle::speedRatio(mine->drive, driveOf(world, *mine));
    }
    std::vector<std::string> cutsceneEvents;
    m_camera.update(world, mine, mine ? &target : nullptr, dt, wide, ctx.feedback.cameraShake(mine ? target : m_camera.brain.pose().position),
                    cutsceneEvents);
    m_camera.apply(ctx.viewport, look.camera, frame);
    for (const std::string& row : cutsceneEvents) ctx.feedback.play(row, frame.cameraPos);
    applyEnvironment(m_sceneDraw.undrawn(), ctx.models, m_lights, m_probes, frame);
    m_sceneDraw.draw(ctx.models, frame, m_viewTime, out);
    drawZones(m_sceneDraw.undrawn(), m_viewTime, ctx.models.boxMesh(), out);
    m_road.draw(ctx.models.boxMesh(), out);
    drawCars(world, previous, current, alpha, look, ctx.models, m_poses, out);

    for (u32 slot = 0; slot < current.playerCount && slot < m_tagVms.size(); ++slot) { // name tags over the other players
        const Racer* r = playerRacer(current, slot);
        if (!r || slot == me) continue;
        NameTagVm& tag = m_tagVms[slot];
        tag.name = screens::Flow::playerName(ctx.session, slot);
        tag.color = look.playerColors[slot];
        ctx.ui.drawAt(m_nameTag, drawnAt(*r, current.slots[slot].racer) + Vec3{0.0f, look.nameTagHeight, 0.0f}, tag);
    }
}

// Debug window (F1 in dev builds, during editor play)
void GameSession::debugUi(game::GameContext& ctx) {
#if MEALKIT_DEBUG_UI
    if (!sim().started()) return;
    const World& world = sim().world();
    const WorldState& state = world.state;
    ImGui::SetNextWindowPos(ImVec2(ctx.viewport.x + 10.0f, ctx.viewport.y + ctx.viewport.height * 0.6f), ImGuiCond_FirstUseEver);
    if (ImGui::Begin("Racing", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
        ImGui::Text("tick %u | player %u of %u | phase %u", state.tick, ctx.session.localPlayer() + 1, state.playerCount,
                    static_cast<u32>(matchFlow(state).phase));
        for (auto [id, r] : state.racers)
            ImGui::Text("%u. car %u  %.0f km/h  lap %u  %.1f m  %s%s", r.place, id.slot, static_cast<f64>(r.drive.speed) * 3.6, r.laps + 1,
                        static_cast<f64>(r.travelled) / 1000.0, r.offRoad ? "off road " : "", r.lost ? "lost" : "");
    }
    ImGui::End();
#else
    (void)ctx;
#endif
}

} // namespace racing

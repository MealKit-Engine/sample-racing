// Entry point of the shipping game executable. Window, session, view-side services, and automated test output are handled by the engine (mealkit/game/GameMain.h, --help).
// All this game decides is GameSession (running a match) and Headless (match start, bot input, default port and player count).
//
// Controls: W/S gas and brake, A/D steer, Space handbrake, R back to the track, right drag camera, wheel zoom (engine keys: V vsync, F12 screenshot, Esc pause)

#include "app/GameSession.h"
#include "app/Headless.h"

#include "mealkit/game/GameMain.h"

MEALKIT_GAME_MAIN(racing::GameSession, racing::Headless)

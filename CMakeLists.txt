# Reference sample of the engine repo: racing (project folder = samples/racing: mealkit.project, assets/, art/).
#   Game build:   racing.exe
#   Editor build: racing_game.dll (loaded by MkEditor)
# The "racing" template of New Project: laps on a scene path, three vehicles from a table, computer drivers.
#   sim/  deterministic simulation (SimCheck checks the rules at build time)
#   view/ camera, local input, drawing, HUD
#   app/  main (shipping exe), GameSession (runs one match), GameModule (editor entry point)
mealkit_add_game(racing SOURCE_DIR .)

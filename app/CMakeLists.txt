if(NOT TEMPLATE_YAML_CONFIG)
    message(FATAL_ERROR "Lake Fighter reads its frame data from YAML, so TEMPLATE_YAML_CONFIG must be ON")
endif()

# Game logic with no drawing lives in its own library so the unit tests can link it without the rest of the game
add_library(game_core STATIC
    src/audio/SoundCues.cpp
    src/audio/SoundSettings.cpp
    src/combat/Arena.cpp
    src/combat/MoveData.cpp
    src/ending/Credits.cpp
    src/ending/Dance.cpp
    src/fighters/EnemyAI.cpp
    src/fighters/SenseiAI.cpp
    src/fighters/Fighter.cpp
    src/fighters/FighterPose.cpp
    src/input/Bindings.cpp
    src/input/Direction.cpp
    src/input/InputBuffer.cpp
    src/input/InputHistory.cpp
    src/input/InputTypes.cpp
    src/input/MotionParser.cpp
    src/input/PlayerInput.cpp
    src/input/TouchControls.cpp
    src/input/TouchSurface.cpp
    src/boss/Researcher.cpp
    src/boss/TransectBoss.cpp
    src/stage/ArcadeData.cpp
    src/stage/Encounter.cpp
    src/stage/StageData.cpp
    src/stage/PlayLog.cpp
    src/stage/StageDirector.cpp
    src/ui/Menu.cpp
    src/ui/TitleIntro.cpp
    src/versus/VersusMatch.cpp
    src/online/ArcadeRun.cpp
    src/online/Lobby.cpp
    src/settings/PlayerSettings.cpp
    src/online/MatchNet.cpp
    src/online/RollbackSession.cpp
)
target_include_directories(game_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_link_libraries(game_core PUBLIC engine)
# Online play needs every build to step the fight identically, so no fusing multiplies and adds into one rounding
target_compile_options(game_core PRIVATE $<$<CXX_COMPILER_ID:GNU,Clang,AppleClang>:-ffp-contract=off> $<$<CXX_COMPILER_ID:MSVC>:/fp:precise>)
template_set_warnings(game_core)

add_executable(app
    src/main.cpp
    src/Game.cpp
    src/audio/SoundBank.cpp
    src/scenes/ControllerTestScene.cpp
    src/scenes/MenuScenes.cpp
    src/scenes/MultiplayerScene.cpp
    src/scenes/OnlineScene.cpp
    src/scenes/InputTestScene.cpp
    src/scenes/DojoScene.cpp
    src/scenes/SettingsScene.cpp
    src/online/OnlineHub.cpp
    src/online/OnlineRoom.cpp
    src/scenes/PartyScene.cpp
    src/scenes/SkirmishScene.cpp
    src/scenes/StageScene.cpp
    src/scenes/TrainingScene.cpp
    src/scenes/VersusScene.cpp
    src/ui/BossView.cpp
    src/ui/EncounterView.cpp
    src/ui/FighterView.cpp
    src/ui/Hud.cpp
    src/ui/VersusView.cpp
    src/ui/InputDisplay.cpp
    src/ui/LakeBackdrop.cpp
    src/ui/DojoBackdrop.cpp
    src/ui/ArcadeView.cpp
    src/ui/MenuView.cpp
    src/ui/PartyView.cpp
    src/ui/PixelCanvas.cpp
    src/ui/ResearcherView.cpp
    src/ui/TouchView.cpp
)
target_link_libraries(app PRIVATE engine game_core)
target_link_libraries(app PRIVATE net_relay nlohmann_json::nlohmann_json) # Online play: WebRTC links and the public relays that introduce them
template_set_warnings(app)
template_add_data_dir(app ${CMAKE_CURRENT_SOURCE_DIR}/assets assets)
template_add_data_dir(app ${CMAKE_CURRENT_SOURCE_DIR}/config config)
template_make_web_page(app index)

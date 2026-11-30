# Input handling lives in its own library so the unit tests can link it without the rest of the game
add_library(game_input STATIC
    src/input/Bindings.cpp
    src/input/Direction.cpp
    src/input/InputBuffer.cpp
    src/input/InputHistory.cpp
    src/input/InputTypes.cpp
    src/input/PlayerInput.cpp
)
target_include_directories(game_input PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_link_libraries(game_input PUBLIC engine)
template_set_warnings(game_input)

add_executable(app
    src/main.cpp
    src/Game.cpp
    src/scenes/MenuScenes.cpp
    src/scenes/TrainingScene.cpp
    src/ui/InputDisplay.cpp
)
target_link_libraries(app PRIVATE engine game_input)
template_set_warnings(app)
template_add_data_dir(app ${CMAKE_CURRENT_SOURCE_DIR}/assets assets)
template_add_data_dir(app ${CMAKE_CURRENT_SOURCE_DIR}/config config)
template_make_web_page(app index)

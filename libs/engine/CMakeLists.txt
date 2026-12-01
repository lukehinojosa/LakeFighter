add_library(engine STATIC
    src/Audio.cpp
    src/DrawUtils.cpp
    src/Game.cpp
    src/FrameProfiler.cpp
    src/Scene.cpp
    src/SceneManager.cpp
    src/InputSystem.cpp
    src/SwitchProController.cpp
    src/FlyCamera.cpp
    src/ShaderUtils.cpp
    src/Lighting.cpp
    src/Sky.cpp
    src/Terrain.cpp
    src/GraphicsBuffer.cpp
    src/GraphicsBufferManager.cpp
    src/Animation.cpp
    src/Unit.cpp
)
target_include_directories(engine PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_link_libraries(engine PUBLIC core cyclone cyclone2d raylib imgui rlImGui PRIVATE FastNoiseLite)
if(NOT EMSCRIPTEN)
    # GLFW's header, for controller details raylib doesn't pass on; GLFW itself is built into raylib
    target_include_directories(engine PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../vendor/raylib/src/external/glfw/include)
    target_compile_definitions(engine PRIVATE ENGINE_HAS_GLFW)
endif()
if(WIN32)
    target_link_libraries(engine PRIVATE setupapi hid) # Windows' HID access, for SwitchProController
endif()
template_set_warnings(engine)
template_embed_shaders(engine ${CMAKE_CURRENT_SOURCE_DIR}/shaders)

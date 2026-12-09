#include "engine/Game.h"

#include <algorithm>

#include <imgui.h>
#include <rlImGui.h>

#include <core/EventSystem.h>

#ifdef __EMSCRIPTEN__
#include <emscripten/emscripten.h>

EM_JS(int, jsViewportWidth, (), {
    return window.innerWidth;
});

EM_JS(int, jsViewportHeight, (), {
    return window.innerHeight;
});

// Phones pack 2 to 3 device pixels into each CSS pixel; capped so a huge screen doesn't cost too much fill
EM_JS(double, jsPixelRatio, (), {
    return Math.min(Math.max(window.devicePixelRatio || 1, 1), 3);
});
#endif

namespace engine
{
    Game::Game(GameConfig config) : mConfig(std::move(config))
    {
        mCamera.position = { 0.0f, 6.0f, 14.0f };
        mCamera.target = { 0.0f, 1.0f, 0.0f };
        mCamera.up = { 0.0f, 1.0f, 0.0f };
        mCamera.fovy = 45.0f;
        mCamera.projection = CAMERA_PERSPECTIVE;
    }

    Game::~Game() = default;

    void Game::run()
    {
        init();

#ifdef __EMSCRIPTEN__
        // The browser drives frames; this call never returns
        emscripten_set_main_loop_arg(&Game::webFrame, this, 0, true);
#else
        while (!mShouldQuit && !WindowShouldClose())
        {
            frame();
        }
        shutdown();
#endif
    }

    void Game::init()
    {
        if (core::EventSystem::getInstance() == nullptr)
        {
            core::EventSystem::createInstance();
            core::EventSystem::getInstance()->init();
            mOwnsEventSystem = true;
        }

        unsigned int flags = 0;
        if (mConfig.resizable)
        {
            flags |= FLAG_WINDOW_RESIZABLE;
        }
        if (mConfig.msaa)
        {
            flags |= FLAG_MSAA_4X_HINT;
        }
        if (mConfig.targetFps <= 0)
        {
            flags |= FLAG_VSYNC_HINT;
        }
        SetConfigFlags(flags);
#ifdef __EMSCRIPTEN__
        // In the browser the canvas fills the page in device pixels, whatever size the config asks for
        if (mConfig.resizable)
        {
            mConfig.width = (int)(jsViewportWidth() * jsPixelRatio());
            mConfig.height = (int)(jsViewportHeight() * jsPixelRatio());
        }
#endif
        InitWindow(mConfig.width, mConfig.height, mConfig.title.c_str());
        SetExitKey(KEY_NULL); // Quitting is the game's decision, not a hardcoded Escape
#ifndef __EMSCRIPTEN__
        // The browser paces frames itself, and raylib's frame wait would need ASYNCIFY there
        if (mConfig.targetFps > 0)
        {
            SetTargetFPS(mConfig.targetFps);
        }
#endif

        if (mConfig.audio)
        {
            mAudio.setMasterVolume(mConfig.masterVolume);
            mAudio.init();
        }

        rlImGuiSetup(true);
        onInit();
#ifndef __EMSCRIPTEN__
        mProfiler.start(std::string(GetApplicationDirectory()) + "frame_log.txt", mConfig.fixedHz);
#endif
    }

    void Game::frame()
    {
        mProfiler.beginFrame();
        // Clamped so a breakpoint or a dragged window doesn't trigger hundreds of catch-up steps
        double frameDt = std::min((double)GetFrameTime(), 0.25);
        const double fixedDt = getFixedDt();

#ifdef __EMSCRIPTEN__
        // raylib doesn't follow the browser window, so keep the canvas matched to it at full device resolution.
        // The page's CSS stretches it over the window, and the mouse is scaled back to canvas pixels.
        if (mConfig.resizable)
        {
            int width = (int)(jsViewportWidth() * jsPixelRatio());
            int height = (int)(jsViewportHeight() * jsPixelRatio());
            if (width != GetScreenWidth() || height != GetScreenHeight())
            {
                SetWindowSize(width, height);
            }
        }
#endif

        mInput.update();
        mProfiler.lap("input");
        mProfiler.note("switchpro", mInput.getSwitchProSeconds());
        onBeginFrame(frameDt);
        mAudio.update();
        mCallbacks.update(frameDt);
        mScenes.beginFrame(frameDt);
        mProfiler.lap("begin");

        mAccumulator += frameDt;
        int steps = 0;
        while (mAccumulator >= fixedDt)
        {
            mScenes.fixedUpdate(fixedDt);
            onFixedUpdate(fixedDt);
            mAccumulator -= fixedDt;
            mTime += fixedDt;
            ++steps;
        }
        mProfiler.lap("steps");
        mScenes.update(frameDt, mAccumulator / fixedDt);
        onUpdate(frameDt, mAccumulator / fixedDt);
        mProfiler.lap("update");
        mScenes.renderOffscreen();
        onRenderOffscreen();
        mProfiler.lap("offscreen");

        BeginDrawing();
        ClearBackground(mConfig.clearColor);

        BeginMode3D(mCamera);
        mScenes.draw3D();
        onDraw3D();
        EndMode3D();

        mScenes.draw2D();
        onDraw2D();
        mProfiler.lap("draw");

        rlImGuiBegin();
        mScenes.gui();
        onGui();
        rlImGuiEnd();

        // Over everything, GUI included, so a fade covers the whole screen
        mScenes.drawTransition();
        mProfiler.lap("gui");

        EndDrawing();
        mProfiler.lap("present");
        Scene* pScene = mScenes.getCurrent();
        mProfiler.endFrame(steps, pScene != nullptr ? pScene->getName() : std::string());
    }

    void Game::shutdown()
    {
        mProfiler.stop();
        onShutdown();
        mScenes.unloadAll();
        mCallbacks.clear();
        mAudio.shutdown();
        rlImGuiShutdown();
        CloseWindow();

        if (mOwnsEventSystem)
        {
            core::EventSystem::getInstance()->removeListenerFromAllEvents(this);
            core::EventSystem::destroyInstance();
            mOwnsEventSystem = false;
        }
    }

    void Game::webFrame(void* pGame)
    {
        static_cast<Game*>(pGame)->frame();
    }
}

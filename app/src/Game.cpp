#include "Game.h"

#include <string>
#include <utility>

#include <raylib.h>

#ifdef TEMPLATE_HAS_CONFIG
#include <core/Config.h>
#endif

#include "scenes/ControllerTestScene.h"
#include "scenes/MenuScenes.h"
#include "scenes/MultiplayerScene.h"
#include "scenes/OnlineScene.h"
#include "scenes/VersusScene.h"
#include "scenes/PartyScene.h"
#include "scenes/DojoScene.h"
#include "scenes/InputTestScene.h"
#include "scenes/SettingsScene.h"
#include "scenes/SkirmishScene.h"
#include "scenes/StageScene.h"
#include "scenes/TrainingScene.h"
#include "input/TouchSurface.h"
#include "ui/TouchView.h"

Game::Game(engine::GameConfig config)
    : engine::Game(std::move(config)), mPlayerInput(getInput()), mSecondInput(getInput()), mThirdInput(getInput()), mFourthInput(getInput()),
      mInputs{ &mPlayerInput, &mSecondInput, &mThirdInput, &mFourthInput }, mSounds(getAudio())
{
    for (int player = 1; player < 4; ++player)
    {
        mInputs[player]->setDevice(InputDevice{ InputDevice::Kind::Gamepad, -1 }); // Nothing until a seat is taken
    }
}

void Game::onInit()
{
#ifdef TEMPLATE_HAS_CONFIG
    Bindings bindings = Bindings::defaults();
    bindings.load(core::Config::findFile("controls.yaml", "CONTROLS_CONFIG"));
    mPlayerInput.setBindings(std::move(bindings));

    // Extra controller layouts in SDL's format, for pads GLFW doesn't already know
    std::string mappings = core::Config::findFile("gamecontrollerdb.txt");
    if (FileExists(mappings.c_str()))
    {
        char* pText = LoadFileText(mappings.c_str());
        if (pText != nullptr)
        {
            SetGamepadMappings(pText);
            UnloadFileText(pText);
        }
    }
#endif

    mSounds.load();
    mSession.settings = PlayerSettings::load();
    mSounds.setVolumes(mSession.settings.masterLevel(), mSession.settings.musicLevel(), mSession.settings.effectsLevel());
    mSounds.playBackground();
    mCanvas.load();
    installTouchSurface();
    getScenes().add<TitleScene>("title", mSession, mPlayerInput, mCanvas, mSounds);
    getScenes().add<ControllerTestScene>("controllertest", mPlayerInput, mCanvas);
    getScenes().add<DojoScene>("dojo", mSession, mPlayerInput, mCanvas, mSounds);
    getScenes().add<SettingsScene>("settings", mSession, mPlayerInput, mCanvas, mSounds);
    getScenes().add<InputTestScene>("inputtest", mSession, mInputs, mCanvas, mSounds);
    getScenes().add<TrainingScene>("training", mSession, mPlayerInput, mCanvas, mSounds);
    getScenes().add<StageScene>("arcade", mSession, mPlayerInput, mSecondInput, mCanvas, mSounds);
    getScenes().add<MultiplayerScene>("multiplayer", mSession, mInputs, mCanvas, mSounds);
    getScenes().add<VersusScene>("versus", mInputs, mCanvas, mSounds);
    getScenes().add<OnlineScene>("online", mSession, mInputs, mCanvas, mSounds);
    getScenes().add<PartyScene>("party", mPlayerInput, mCanvas, mSounds);
    getScenes().add<SkirmishScene>("skirmish", mPlayerInput, mCanvas, mSounds);
    getScenes().switchTo("title", engine::SceneTransition{ 0.0f, 0.5f });
}

void Game::onShutdown()
{
    mCanvas.unload();
}

void Game::onBeginFrame(double frameDt)
{
    mSounds.update((float)frameDt);
    for (int player = 0; player < 4; ++player)
    {
        if (player >= mSession.players && player > 0 && mInputs[player]->getDevice() != InputDevice{ InputDevice::Kind::Gamepad, -1 })
        {
            mInputs[player]->setDevice(InputDevice{ InputDevice::Kind::Gamepad, -1 });
        }
        mInputs[player]->beginFrame();
    }
}

void Game::onDraw2D()
{
    for (PlayerInput* pInput : mInputs)
    {
        drawTouchControls(pInput->getTouch());
    }
}

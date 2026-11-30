#include "Game.h"

#include <utility>

#ifdef TEMPLATE_HAS_CONFIG
#include <core/Config.h>
#endif

#include "scenes/MenuScenes.h"
#include "scenes/TrainingScene.h"

Game::Game(engine::GameConfig config) : engine::Game(std::move(config)), mPlayerInput(getInput())
{
}

void Game::onInit()
{
#ifdef TEMPLATE_HAS_CONFIG
    Bindings bindings = Bindings::defaults();
    bindings.load(core::Config::findFile("controls.yaml", "CONTROLS_CONFIG"));
    mPlayerInput.setBindings(std::move(bindings));
#endif

    mCanvas.load();
    getScenes().add<TitleScene>("title", mPlayerInput, mCanvas);
    getScenes().add<TrainingScene>("training", mSession, mPlayerInput, mCanvas);
    getScenes().add<PauseScene>("pause", mPlayerInput);
    getScenes().switchTo("title", engine::SceneTransition{ 0.0f, 0.5f });
}

void Game::onShutdown()
{
    mCanvas.unload();
}

void Game::onBeginFrame(double)
{
    mPlayerInput.beginFrame();
}

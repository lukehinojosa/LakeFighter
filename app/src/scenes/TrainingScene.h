#pragma once

#include <engine/Scene.h>

#include "../Session.h"
#include "../input/PlayerInput.h"
#include "../ui/InputDisplay.h"

// An empty stretch of lake bed with the input display, for checking controls. Fighters arrive here in M1.
class TrainingScene : public engine::Scene
{
public:
    TrainingScene(Session& session, PlayerInput& input) : mSession(session), mInput(input) {}

private:
    void onEnter() override;
    void onResume() override;
    void onFixedUpdate(double dt) override;
    void onUpdate(double frameDt, double alpha) override;
    void onDraw2D() override;

    Session& mSession;
    PlayerInput& mInput;
    InputDisplay mDisplay;
    long long mTicks = 0;
};

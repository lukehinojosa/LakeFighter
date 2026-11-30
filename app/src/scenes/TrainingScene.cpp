#include "TrainingScene.h"

#include <algorithm>
#include <cmath>
#include <string>

#include <imgui.h>
#include <raylib.h>

#include <core/Config.h>

#include "../ui/FighterView.h"
#include "../ui/LakeBackdrop.h"

namespace
{
    const FighterLook kPlayerLook{ Color{ 178, 150, 72, 255 }, Color{ 70, 105, 45, 255 }, false };
    const FighterLook kDummyLook{ Color{ 214, 196, 150, 255 }, Color{ 80, 60, 40, 255 }, true };
    const int kComboShowFrames = 120;

    void drawHealthBar(float x, float y, float width, float ratio, bool fillFromRight, const char* name)
    {
        const float height = 7.0f;
        DrawRectangleRec({ x - 1, y - 1, width + 2, height + 2 }, Color{ 30, 22, 40, 255 });
        DrawRectangleRec({ x, y, width, height }, Color{ 120, 30, 30, 255 });
        float fill = std::round(width * std::clamp(ratio, 0.0f, 1.0f));
        float fillX = fillFromRight ? x + width - fill : x;
        DrawRectangleRec({ fillX, y, fill, height }, Color{ 250, 210, 70, 255 });
        DrawRectangleRec({ fillX, y, fill, 1 }, Color{ 255, 240, 160, 255 });
        int nameX = fillFromRight ? (int)x : (int)(x + width - MeasureText(name, 10));
        DrawText(name, nameX + 1, (int)(y + height + 4), 10, Color{ 30, 22, 40, 255 });
        DrawText(name, nameX, (int)(y + height + 3), 10, RAYWHITE);
    }
}

void TrainingScene::onLoad()
{
    loadData();
}

void TrainingScene::onEnter()
{
    ++mSession.trainingVisits;
    mInput.resetTicks();
    mInput.takeGamepadLost(); // A controller unplugged back on the title screen is old news
    mDisplay.clear();
    mTicks = 0;
    if (mArena)
    {
        mArena->reset();
    }
}

void TrainingScene::onResume()
{
    mInput.resetTicks();
}

void TrainingScene::loadData()
{
    CharacterData loaded;
    std::string error = loadCharacterFile(core::Config::findFile("characters/lampsilis.yaml"), loaded);
    if (!error.empty())
    {
        mLoadError = error;
        return;
    }

    mLoadError.clear();
    mData = std::move(loaded);
    if (mArena)
    {
        mArena->reset(); // The fighters point into the old move list, so they start over
    }
    else
    {
        mArena = std::make_unique<Arena>(mData, mData);
    }
    mLoadMessage = "Frame data loaded";
    mLoadMessageFrames = 120;
}

void TrainingScene::onFixedUpdate(double)
{
    if (mFrozen && !mStepRequested)
    {
        return;
    }
    mStepRequested = false;

    mInput.sampleTick();
    mDisplay.record(mInput.getCurrent());
    ++mTicks;
    if (mLoadMessageFrames > 0)
    {
        --mLoadMessageFrames;
    }

    if (mArena)
    {
        mArena->tick(mInput.getCurrent(), makeDummyInput());
        trackCombo();
    }
}

InputFrame TrainingScene::makeDummyInput() const
{
    const Fighter& dummy = mArena->getFighter(1);
    const Fighter& player = mArena->getFighter(0);

    int x = 0;
    int y = 0;
    if (mDummyStance == DummyStance::Crouch)
    {
        y = -1;
    }
    else if (mDummyStance == DummyStance::Jump)
    {
        y = 1;
    }

    bool threatened = player.isThreatening() || dummy.getState() == FighterState::Blockstun;
    if (mDummyBlock == DummyBlock::All && threatened)
    {
        x = -dummy.getFacing();
        const MoveData* pMove = player.getCurrentMove();
        if (pMove != nullptr && pMove->guard == Guard::Low)
        {
            y = -1;
        }
        else if (pMove != nullptr && pMove->guard == Guard::High)
        {
            y = 0;
        }
        else
        {
            y = mDummyStance == DummyStance::Crouch ? -1 : 0;
        }
    }

    InputFrame frame;
    frame.direction = 5 + x + 3 * y;
    return frame;
}

void TrainingScene::trackCombo()
{
    Fighter& dummy = mArena->getFighter(1);
    int hits = dummy.getComboHits();
    if (hits > 0)
    {
        mShownComboHits = hits;
        mShownComboDamage = dummy.getComboDamage();
        mComboShowFrames = kComboShowFrames;
    }
    else if (mComboShowFrames > 0)
    {
        --mComboShowFrames;
    }

    if (mRefillHealth && mPrevDummyHits > 0 && hits == 0)
    {
        dummy.setHealth(dummy.getMaxHealth());
    }
    mPrevDummyHits = hits;
}

void TrainingScene::onUpdate(double, double)
{
    if (mInput.takeGamepadLost())
    {
        push("pause", std::string("Controller disconnected"));
        return;
    }
    if (mInput.pressedThisFrame(Button::Start))
    {
        push("pause");
        return;
    }

    if (IsKeyPressed(KEY_F1))
    {
        mShowBoxes = !mShowBoxes;
    }
    if (IsKeyPressed(KEY_F2))
    {
        mFrozen = !mFrozen;
    }
    if (IsKeyPressed(KEY_F3) && mFrozen)
    {
        mStepRequested = true;
    }
    if (IsKeyPressed(KEY_F4) && mArena)
    {
        mArena->reset();
    }
    if (IsKeyPressed(KEY_F5))
    {
        loadData();
    }
}

void TrainingScene::onRenderOffscreen()
{
    mCanvas.begin();
    float stageWidth = mArena ? mArena->getSettings().stageWidth : 1536.0f;
    float focus = stageWidth / 2;
    if (mArena)
    {
        focus = (mArena->getFighter(0).getX() + mArena->getFighter(1).getX()) / 2;
    }
    StageView view = StageView::follow(focus, stageWidth, PixelCanvas::WIDTH);
    LakeBackdrop::draw(view.cameraX, (float)getTime());

    if (mArena)
    {
        int hitstop = mArena->getHitstop();
        for (int index = 1; index >= 0; --index)
        {
            const Fighter& fighter = mArena->getFighter(index);
            FighterState state = fighter.getState();
            bool reacting = state == FighterState::Hitstun || state == FighterState::Blockstun || state == FighterState::AirHit;
            float shake = (hitstop > 0 && reacting) ? ((hitstop % 2 == 0) ? 1.0f : -1.0f) : 0.0f;
            drawFighter(fighter, view, index == 0 ? kPlayerLook : kDummyLook, shake);
        }
        if (mShowBoxes)
        {
            drawFighterBoxes(mArena->getFighter(1), view);
            drawFighterBoxes(mArena->getFighter(0), view);
        }
    }

    drawGameHud();
    mCanvas.end();
}

void TrainingScene::onDraw2D()
{
    mCanvas.present();
    drawTrainingOverlay();
}

void TrainingScene::drawGameHud() const
{
    if (!mArena)
    {
        return;
    }
    const Fighter& player = mArena->getFighter(0);
    const Fighter& dummy = mArena->getFighter(1);
    const float barWidth = 168.0f;
    drawHealthBar(8.0f, 6.0f, barWidth, (float)player.getHealth() / player.getMaxHealth(), true, player.getData().name.c_str());
    drawHealthBar(PixelCanvas::WIDTH - 8.0f - barWidth, 6.0f, barWidth, (float)dummy.getHealth() / dummy.getMaxHealth(), false, "Dummy");

    if (mComboShowFrames > 0 && mShownComboHits > 0)
    {
        float alpha = std::min(1.0f, mComboShowFrames / 30.0f);
        const char* hits = TextFormat(mShownComboHits == 1 ? "%d HIT" : "%d HITS", mShownComboHits);
        DrawText(hits, 9, 77, 20, Fade(Color{ 60, 30, 20, 255 }, alpha));
        DrawText(hits, 8, 76, 20, Fade(Color{ 255, 220, 90, 255 }, alpha));
        DrawText(TextFormat("%d DAMAGE", mShownComboDamage), 8, 96, 10, Fade(RAYWHITE, alpha));
    }
}

void TrainingScene::drawTrainingOverlay() const
{
    Rectangle canvas = mCanvas.getScreenRect();
    const float scale = canvas.width / PixelCanvas::WIDTH;
    const int centerX = (int)(canvas.x + canvas.width / 2);
    int y = (int)(canvas.y + 28.0f * scale);

    if (mArena)
    {
        const Fighter& player = mArena->getFighter(0);
        const Arena::Advantage& advantage = mArena->getAdvantage();
        if (advantage.valid)
        {
            const char* text = TextFormat("%+d on %s", advantage.frames, advantage.blocked ? "block" : "hit");
            Color color = advantage.frames > 0 ? Color{ 120, 230, 120, 255 } : (advantage.frames < 0 ? Color{ 255, 120, 110, 255 } : RAYWHITE);
            DrawText(text, centerX - MeasureText(text, 24) / 2 + 2, y + 2, 24, Fade(BLACK, 0.6f));
            DrawText(text, centerX - MeasureText(text, 24) / 2, y, 24, color);
        }

        std::string status = std::string(stateName(player.getState()));
        if (const MoveData* pMove = player.getCurrentMove())
        {
            int frame = player.getMoveFrame();
            const char* phase = frame <= pMove->startup ? "startup" : (frame <= pMove->lastActive() ? "active" : "recovery");
            status = TextFormat("%s  %d/%d  %s", pMove->name.c_str(), frame, pMove->totalFrames(), phase);
        }
        DrawText(status.c_str(), centerX - MeasureText(status.c_str(), 18) / 2 + 1, y + 29, 18, Fade(BLACK, 0.6f));
        DrawText(status.c_str(), centerX - MeasureText(status.c_str(), 18) / 2, y + 28, 18, RAYWHITE);
    }
    if (mFrozen)
    {
        DrawText("FROZEN", centerX - MeasureText("FROZEN", 20) / 2, y + 50, 20, Color{ 140, 210, 255, 255 });
    }

    const int width = GetScreenWidth();
    const int height = GetScreenHeight();
    if (!mLoadError.empty())
    {
        DrawText(TextFormat("Frame data error: %s", mLoadError.c_str()), 20, height - 30, 18, Color{ 255, 120, 110, 255 });
    }
    else if (mLoadMessageFrames > 0)
    {
        DrawText(mLoadMessage.c_str(), 20, height - 30, 18, Fade(RAYWHITE, mLoadMessageFrames / 120.0f));
    }

    int pad = mInput.getGamepad();
    std::string device = pad >= 0 ? std::string("Controller: ") + GetGamepadName(pad) : "Keyboard";
    std::string footer = device + TextFormat("   %.0f Hz   %d fps   tick %lld", 1.0 / getFixedDt(), GetFPS(), mTicks);
    DrawText(footer.c_str(), width - MeasureText(footer.c_str(), 14) - 12, height - 20, 14, Fade(RAYWHITE, 0.8f));
    const char* keys = "F1 boxes   F2 freeze   F3 step   F4 reset   F5 reload frame data";
    DrawText(keys, width - MeasureText(keys, 14) - 12, height - 38, 14, Fade(RAYWHITE, 0.8f));

    // Up in the sky, clear of the beach where the fighters stand
    float panelTop = canvas.y + 26.0f * scale;
    mDisplay.drawHistory({ (float)width - 210.0f, panelTop }, 8);
    mDisplay.drawLive(mInput.getCurrent(), { 20.0f, panelTop });
}

void TrainingScene::onGui()
{
    ImGui::SetNextWindowPos({ GetScreenWidth() / 2.0f, 132.0f }, ImGuiCond_FirstUseEver, { 0.5f, 0.0f });
    ImGui::SetNextWindowCollapsed(true, ImGuiCond_FirstUseEver);
    if (ImGui::Begin("Training options", nullptr, ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoNav))
    {
        int stance = (int)mDummyStance;
        ImGui::TextUnformatted("Dummy");
        ImGui::RadioButton("Stand", &stance, 0);
        ImGui::SameLine();
        ImGui::RadioButton("Crouch", &stance, 1);
        ImGui::SameLine();
        ImGui::RadioButton("Jump", &stance, 2);
        mDummyStance = (DummyStance)stance;

        int block = (int)mDummyBlock;
        ImGui::RadioButton("No block", &block, 0);
        ImGui::SameLine();
        ImGui::RadioButton("Block all", &block, 1);
        mDummyBlock = (DummyBlock)block;

        ImGui::Checkbox("Refill health after combos", &mRefillHealth);
        ImGui::Separator();
        ImGui::Checkbox("Show boxes (F1)", &mShowBoxes);
        ImGui::Checkbox("Freeze (F2)", &mFrozen);
        ImGui::SameLine();
        if (ImGui::Button("Step (F3)") && mFrozen)
        {
            mStepRequested = true;
        }
        if (ImGui::Button("Reset positions (F4)") && mArena)
        {
            mArena->reset();
        }
        ImGui::SameLine();
        if (ImGui::Button("Reload frame data (F5)"))
        {
            loadData();
        }
    }
    ImGui::End();
}

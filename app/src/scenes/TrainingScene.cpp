#include "TrainingScene.h"

#include <algorithm>
#include <cmath>
#include <string>

#include <imgui.h>
#include <raylib.h>

#include <core/Config.h>

#include "../ui/FighterView.h"

namespace
{
    const FighterLook kPlayerLook{ Color{ 178, 150, 72, 255 }, Color{ 70, 105, 45, 255 }, false };
    const FighterLook kDummyLook{ Color{ 214, 196, 150, 255 }, Color{ 80, 60, 40, 255 }, true };
    const int kComboShowFrames = 120;

    void drawHealthBar(float x, float y, float width, float ratio, bool fillFromRight, const char* name)
    {
        const float height = 22.0f;
        DrawRectangleRec({ x - 3, y - 3, width + 6, height + 6 }, Fade(BLACK, 0.6f));
        DrawRectangleRec({ x, y, width, height }, Color{ 120, 30, 30, 255 });
        float fill = width * std::clamp(ratio, 0.0f, 1.0f);
        float fillX = fillFromRight ? x + width - fill : x;
        DrawRectangleRec({ fillX, y, fill, height }, Color{ 250, 210, 70, 255 });
        int nameX = fillFromRight ? (int)x : (int)(x + width - MeasureText(name, 18));
        DrawText(name, nameX, (int)(y + height + 6), 18, RAYWHITE);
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

void TrainingScene::drawStage(const StageView& view) const
{
    const int width = GetScreenWidth();
    const int height = GetScreenHeight();
    const int floorY = (int)view.floorY;

    DrawRectangleGradientV(0, 0, width, floorY, { 30, 110, 140, 255 }, { 8, 40, 64, 255 });
    float time = (float)getTime();
    for (int ray = 0; ray < 7; ++ray)
    {
        float worldX = 120.0f + ray * 240.0f;
        float x = view.toScreen(worldX, 0.0f).x * 0.6f + width * 0.2f + std::sin(time * 0.4f + ray) * 30.0f;
        DrawTriangle({ x - 20.0f, 0.0f }, { x - 140.0f, (float)floorY }, { x + 60.0f, (float)floorY }, Fade(WHITE, 0.035f));
    }
    DrawRectangleGradientV(0, floorY, width, height - floorY, { 120, 105, 70, 255 }, { 60, 50, 35, 255 });

    // Pebbles at fixed spots on the lake bed, so the camera's movement is visible
    float stageWidth = mArena ? mArena->getSettings().stageWidth : 1600.0f;
    for (int i = 0; i * 37.0f < stageWidth; ++i)
    {
        float worldX = i * 37.0f + (float)((i * 73) % 23);
        float depth = (float)((i * 41) % 60);
        Vector2 point = view.toScreen(worldX, 0.0f);
        float size = (3.0f + (float)((i * 17) % 6)) * view.scale;
        DrawEllipse((int)point.x, (int)(point.y + (8.0f + depth) * view.scale), size * 1.6f, size, Color{ 90, 80, 60, 255 });
    }

    Vector2 leftWall = view.toScreen(0.0f, 0.0f);
    Vector2 rightWall = view.toScreen(stageWidth, 0.0f);
    if (leftWall.x > 0.0f)
    {
        DrawRectangle(0, 0, (int)leftWall.x, height, Fade(BLACK, 0.5f));
    }
    if (rightWall.x < width)
    {
        DrawRectangle((int)rightWall.x, 0, width - (int)rightWall.x, height, Fade(BLACK, 0.5f));
    }
}

void TrainingScene::onDraw2D()
{
    float focus = 800.0f;
    float stageWidth = 1600.0f;
    if (mArena)
    {
        focus = (mArena->getFighter(0).getX() + mArena->getFighter(1).getX()) / 2;
        stageWidth = mArena->getSettings().stageWidth;
    }
    StageView view = StageView::follow(focus, stageWidth, GetScreenWidth(), GetScreenHeight());
    drawStage(view);

    if (mArena)
    {
        int hitstop = mArena->getHitstop();
        for (int index = 1; index >= 0; --index)
        {
            const Fighter& fighter = mArena->getFighter(index);
            FighterState state = fighter.getState();
            bool reacting = state == FighterState::Hitstun || state == FighterState::Blockstun || state == FighterState::AirHit;
            float shake = (hitstop > 0 && reacting) ? ((hitstop % 2 == 0) ? 4.0f : -4.0f) : 0.0f;
            drawFighter(fighter, view, index == 0 ? kPlayerLook : kDummyLook, shake);
        }
        if (mShowBoxes)
        {
            drawFighterBoxes(mArena->getFighter(1), view);
            drawFighterBoxes(mArena->getFighter(0), view);
        }
    }

    drawHud();
}

void TrainingScene::drawHud() const
{
    const int width = GetScreenWidth();
    const int height = GetScreenHeight();
    const float barWidth = width / 2.0f - 90.0f;

    if (mArena)
    {
        const Fighter& player = mArena->getFighter(0);
        const Fighter& dummy = mArena->getFighter(1);
        drawHealthBar(40.0f, 24.0f, barWidth, (float)player.getHealth() / player.getMaxHealth(), true, player.getData().name.c_str());
        drawHealthBar(width - 40.0f - barWidth, 24.0f, barWidth, (float)dummy.getHealth() / dummy.getMaxHealth(), false, "Dummy");

        if (mComboShowFrames > 0 && mShownComboHits > 0)
        {
            float alpha = std::min(1.0f, mComboShowFrames / 30.0f);
            const char* hits = TextFormat(mShownComboHits == 1 ? "%d HIT" : "%d HITS", mShownComboHits);
            DrawText(hits, 40, 110, 40, Fade(Color{ 255, 220, 90, 255 }, alpha));
            DrawText(TextFormat("%d damage", mShownComboDamage), 42, 152, 20, Fade(RAYWHITE, alpha));
        }

        const Arena::Advantage& advantage = mArena->getAdvantage();
        if (advantage.valid)
        {
            const char* text = TextFormat("%+d on %s", advantage.frames, advantage.blocked ? "block" : "hit");
            Color color = advantage.frames > 0 ? Color{ 120, 230, 120, 255 } : (advantage.frames < 0 ? Color{ 255, 120, 110, 255 } : RAYWHITE);
            DrawText(text, (width - MeasureText(text, 24)) / 2, 74, 24, color);
        }

        std::string status = std::string(stateName(player.getState()));
        if (const MoveData* pMove = player.getCurrentMove())
        {
            int frame = player.getMoveFrame();
            const char* phase = frame <= pMove->startup ? "startup" : (frame <= pMove->lastActive() ? "active" : "recovery");
            status = TextFormat("%s  %d/%d  %s", pMove->name.c_str(), frame, pMove->totalFrames(), phase);
        }
        DrawText(status.c_str(), (width - MeasureText(status.c_str(), 18)) / 2, 52, 18, Fade(RAYWHITE, 0.8f));
    }

    int pad = mInput.getGamepad();
    std::string device = pad >= 0 ? std::string("Controller: ") + GetGamepadName(pad) : "Keyboard";
    DrawText(device.c_str(), 40, 76, 16, Fade(RAYWHITE, 0.7f));
    const char* keys = "F1 boxes   F2 freeze   F3 step   F4 reset   F5 reload frame data";
    DrawText(keys, width - 40 - MeasureText(keys, 16), 76, 16, Fade(RAYWHITE, 0.7f));
    if (mFrozen)
    {
        DrawText("FROZEN", (width - MeasureText("FROZEN", 20)) / 2, 104, 20, Color{ 140, 210, 255, 255 });
    }
    if (!mLoadError.empty())
    {
        DrawText(TextFormat("Frame data error: %s", mLoadError.c_str()), 40, height - 180, 18, Color{ 255, 120, 110, 255 });
    }
    else if (mLoadMessageFrames > 0)
    {
        DrawText(mLoadMessage.c_str(), 40, height - 180, 18, Fade(RAYWHITE, mLoadMessageFrames / 120.0f));
    }

    std::string stats = TextFormat("%.0f Hz   %d fps   tick %lld", 1.0 / getFixedDt(), GetFPS(), mTicks);
    DrawText(stats.c_str(), width - MeasureText(stats.c_str(), 14) - 12, height - 20, 14, Fade(RAYWHITE, 0.5f));

    mDisplay.drawHistory({ (float)width - 210.0f, 110.0f }, 12);
    mDisplay.drawLive(mInput.getCurrent(), { 20.0f, (float)height - 145.0f });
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

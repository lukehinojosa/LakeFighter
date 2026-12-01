#include "TrainingScene.h"

#include <algorithm>
#include <cmath>
#include <string>

#include "../input/Direction.h"

#include <raylib.h>

#include <core/Config.h>

#include "../ui/FighterView.h"
#include "../ui/LakeBackdrop.h"

namespace
{
    const FighterLook kPlayerLook{ Color{ 178, 150, 72, 255 }, Color{ 70, 105, 45, 255 }, false };
    const FighterLook kDummyLook{ Color{ 214, 196, 150, 255 }, Color{ 80, 60, 40, 255 }, true };
    const int kComboShowFrames = 120;
    const int kCommandRows = 12; // Command list rows on screen at once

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

    // Lure meter along the bottom; it flashes once a full bar is ready for Lure Frenzy
    void drawMeterBar(float x, float y, float width, int meter, bool fillFromRight, int tick)
    {
        const float height = 4.0f;
        float ratio = (float)meter / (float)Fighter::METER_MAX;
        DrawRectangleRec({ x - 1, y - 1, width + 2, height + 2 }, Color{ 30, 22, 40, 255 });
        DrawRectangleRec({ x, y, width, height }, Color{ 40, 50, 80, 255 });
        float fill = std::round(width * std::clamp(ratio, 0.0f, 1.0f));
        float fillX = fillFromRight ? x + width - fill : x;
        bool full = meter >= Fighter::METER_MAX;
        Color color = full ? ((tick / 6) % 2 == 0 ? Color{ 255, 170, 80, 255 } : Color{ 255, 236, 200, 255 }) : Color{ 90, 190, 255, 255 };
        DrawRectangleRec({ fillX, y, fill, height }, color);
        const char* label = full ? "LURE READY" : "LURE";
        int labelX = fillFromRight ? (int)(x - 4 - MeasureText(label, 10)) : (int)(x + width + 4);
        DrawText(label, labelX + 1, (int)y - 2, 10, Color{ 30, 22, 40, 255 });
        DrawText(label, labelX, (int)y - 3, 10, full ? color : RAYWHITE);
    }
}

void TrainingScene::onLoad()
{
    loadData();
}

void TrainingScene::onEnter()
{
    mPaused = false;
    ++mSession.trainingVisits;
    mInput.resetTicks();
    mInput.takeGamepadLost(); // A controller unplugged back on the title screen is old news
    mDisplay.clear();
    mTicks = 0;
    mTechShowFrames = 0;
    mRecent.clear();
    if (!mLog.is_open())
    {
        mLogPath = std::string(GetApplicationDirectory()) + "input_log.txt";
        mLog.open(mLogPath, std::ios::trunc);
        mLog << "Each entry is one attack press, written a few frames after it with the move that came out.\n"
             << "Directions are relative to facing (6 = toward the dummy), oldest first, written direction:frames,\n"
             << "with s when it came from the stick and [button] where it was pressed. Angles are the stick's, in\n"
             << "degrees (0 = toward the dummy, -90 = down), for the last 20 frames.\n\n";
    }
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
    if (mPaused || (mFrozen && !mStepRequested))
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
        if (mInfiniteMeter)
        {
            mArena->getFighter(0).setMeter(Fighter::METER_MAX);
        }
        recordForLog();
        mArena->tick(mInput.getCurrent(), makeDummyInput());
        writeLog();
        trackCombo();
        if (mArena->getThrowTechs() != mThrowTechsSeen)
        {
            mThrowTechsSeen = mArena->getThrowTechs();
            mTechShowFrames = 60;
        }
        else if (mTechShowFrames > 0)
        {
            --mTechShowFrames;
        }
    }
}

InputFrame TrainingScene::makeDummyInput() const
{
    const Fighter& dummy = mArena->getFighter(1);
    const Fighter& player = mArena->getFighter(0);

    int x = 0;
    int y = 0;
    if (mDummyStance == (int)DummyStance::Crouch)
    {
        y = -1;
    }
    else if (mDummyStance == (int)DummyStance::Jump)
    {
        y = 1;
    }

    bool threatened = mArena->isThreatened(1) || dummy.getState() == FighterState::Blockstun;
    if (mDummyBlock == (int)DummyBlock::All && threatened)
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
            y = mDummyStance == (int)DummyStance::Crouch ? -1 : 0;
        }
    }

    InputFrame frame;
    frame.direction = 5 + x + 3 * y;
    if (mDummyTechs && dummy.getState() == FighterState::Grabbed && dummy.getStateFrame() == 3)
    {
        frame.pressed = maskOf(Button::Throw);
        frame.held = frame.pressed;
    }
    return frame;
}

void TrainingScene::recordForLog()
{
    const InputFrame& current = mInput.getCurrent();
    int facing = mArena->getFighter(0).getFacing();
    LoggedFrame frame;
    frame.direction = facing > 0 ? current.direction : mirrorDirection(current.direction);
    frame.fromStick = mInput.isCurrentFromStick();
    Vector2 stick = mInput.getCurrentStick();
    frame.stickAngle = std::atan2(-stick.y, stick.x * (float)facing) * RAD2DEG;
    frame.pressed = current.pressed;
    mRecent.push_back(frame);
    while (mRecent.size() > 48)
    {
        mRecent.pop_front();
    }
}

void TrainingScene::writeLog()
{
    const ButtonMask attacks = maskOf(Button::LS) | maskOf(Button::MS) | maskOf(Button::HS) | maskOf(Button::LF) |
                               maskOf(Button::MF) | maskOf(Button::HF);
    if (!mLog.is_open() || mRecent.empty())
    {
        return;
    }

    // Each press is written a few frames later, once a motion finished after the button has had its chance
    if (mLogCountdown == 0)
    {
        if ((mInput.getCurrent().pressed & attacks) != 0)
        {
            mLogCountdown = Fighter::EARLY_PRESS_FRAMES + 2;
        }
        return;
    }
    if (--mLogCountdown > 0)
    {
        return;
    }

    // Runs of the same direction, oldest first, with each press marked where it happened
    std::string runs;
    std::string firstPress;
    size_t index = 0;
    while (index < mRecent.size())
    {
        size_t end = index + 1;
        while (end < mRecent.size() && mRecent[end].direction == mRecent[index].direction && mRecent[end].fromStick == mRecent[index].fromStick &&
               (mRecent[end - 1].pressed & attacks) == 0)
        {
            ++end;
        }
        runs += TextFormat("%d%s:%d ", mRecent[index].direction, mRecent[index].fromStick ? "s" : "", (int)(end - index));
        ButtonMask pressed = mRecent[end - 1].pressed & attacks;
        if (pressed != 0)
        {
            std::string buttons;
            for (int button = 0; button < 6; ++button)
            {
                if ((pressed & maskOf((Button)button)) != 0)
                {
                    buttons += std::string(buttons.empty() ? "" : "+") + buttonLabel((Button)button);
                }
            }
            runs += "[" + buttons + "] ";
            if (firstPress.empty())
            {
                firstPress = buttons;
            }
        }
        index = end;
    }

    std::string angles;
    for (size_t i = mRecent.size() > 20 ? mRecent.size() - 20 : 0; i < mRecent.size(); ++i)
    {
        angles += mRecent[i].fromStick ? TextFormat("%.0f ", mRecent[i].stickAngle) : "- ";
    }

    const Fighter& player = mArena->getFighter(0);
    std::string result = stateName(player.getState());
    if (const MoveData* pMove = player.getCurrentMove())
    {
        result = TextFormat("%s (frame %d)", pMove->name.c_str(), player.getMoveFrame());
    }
    ++mLoggedPresses;
    mLog << "#" << mLoggedPresses << "  " << firstPress << " -> " << result << "\n"
         << "   " << runs << "\n"
         << "   angles: " << angles << "\n";
    mLog.flush();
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

    // Once the dummy can act again the combo or blockstring is over, chip damage included
    if (mRefillHealth && dummy.wasActionableThisStep() && dummy.getHealth() < dummy.getMaxHealth())
    {
        dummy.setHealth(dummy.getMaxHealth());
    }
}

void TrainingScene::onUpdate(double, double)
{
    ++mUiTick;
    if (mNoteFrames > 0)
    {
        --mNoteFrames;
    }
    if (mInput.takeGamepadLost())
    {
        openPause("Controller disconnected");
        return;
    }
    if (mPaused)
    {
        updatePause();
        return;
    }
    if (mInput.pressedThisFrame(Button::Start))
    {
        openPause("");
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
    if (IsKeyPressed(KEY_F6) && mArena)
    {
        mArena->getFighter(0).setMeter(Fighter::METER_MAX);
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

    int freeze = mArena ? mArena->getSuperFreeze() : 0;
    if (freeze > 0)
    {
        DrawRectangle(0, 0, PixelCanvas::WIDTH, PixelCanvas::HEIGHT, Fade(Color{ 10, 6, 30, 255 }, 0.55f));
    }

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
        for (const Arena::Projectile& projectile : mArena->getProjectiles())
        {
            drawProjectile(projectile, view, (int)mTicks);
        }
        if (freeze > 0)
        {
            drawLureFlash(mArena->getFighter(mArena->getFreezeOwner()), view, (int)mTicks);
        }
        if (mShowBoxes)
        {
            drawFighterBoxes(mArena->getFighter(1), view);
            drawFighterBoxes(mArena->getFighter(0), view);
            for (const Arena::Projectile& projectile : mArena->getProjectiles())
            {
                Rectangle rect = view.toScreen(projectile.bounds());
                DrawRectangleRec(rect, Fade(RED, 0.35f));
                DrawRectangleLinesEx(rect, 1.0f, RED);
            }
        }
    }

    drawGameHud();
    if (mPaused)
    {
        drawPause();
    }
    mCanvas.end();
}

void TrainingScene::onDraw2D()
{
    mCanvas.present();
    if (!mPaused)
    {
        drawTrainingOverlay();
    }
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
    const float meterWidth = 72.0f;
    const float meterY = PixelCanvas::HEIGHT - 8.0f;
    drawMeterBar(8.0f, meterY, meterWidth, player.getMeter(), false, (int)mTicks);
    drawMeterBar(PixelCanvas::WIDTH - 8.0f - meterWidth, meterY, meterWidth, dummy.getMeter(), true, (int)mTicks);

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
        DrawText("FROZEN", centerX - MeasureText("FROZEN", 20) / 2, y + 52, 20, Color{ 140, 210, 255, 255 });
    }
    if (mTechShowFrames > 0)
    {
        const char* tech = "THROW TECH";
        DrawText(tech, centerX - MeasureText(tech, 24) / 2 + 2, y + 78, 24, Fade(BLACK, 0.6f));
        DrawText(tech, centerX - MeasureText(tech, 24) / 2, y + 76, 24, Fade(Color{ 255, 220, 90, 255 }, std::min(1.0f, mTechShowFrames / 20.0f)));
    }
    const char* keyLines[2] = { "Start: menu   F1 boxes   F2 freeze   F3 step", "F4 reset   F5 reload data   F6 fill meter" };
    for (int line = 0; line < 2; ++line)
    {
        DrawText(keyLines[line], centerX - MeasureText(keyLines[line], 14) / 2, y + 108 + line * 17, 14, Fade(RAYWHITE, 0.7f));
    }

    // Along the bottom, between the two meters
    const int width = GetScreenWidth();
    const int bottom = (int)(canvas.y + canvas.height);
    if (!mLoadError.empty())
    {
        const char* error = TextFormat("Frame data error: %s", mLoadError.c_str());
        DrawText(error, centerX - MeasureText(error, 18) / 2, bottom - 44, 18, Color{ 255, 120, 110, 255 });
    }
    else if (mLoadMessageFrames > 0)
    {
        DrawText(mLoadMessage.c_str(), centerX - MeasureText(mLoadMessage.c_str(), 18) / 2, bottom - 44, 18, Fade(RAYWHITE, mLoadMessageFrames / 120.0f));
    }
    int pad = mInput.getGamepad();
    const char* const styles[4] = { "Keyboard", "Xbox", "PlayStation", "Switch" };
    std::string device = pad >= 0 ? TextFormat("Controller: %s (%s)", GetGamepadName(pad), styles[(int)mInput.getPadStyle()]) : "Keyboard";
    std::string footer = device + TextFormat("   %.0f Hz   %d fps   tick %lld", 1.0 / getFixedDt(), GetFPS(), mTicks);
    DrawText(footer.c_str(), centerX - MeasureText(footer.c_str(), 14) / 2, bottom - 20, 14, Fade(RAYWHITE, 0.8f));

    // Up in the sky, clear of the beach where the fighters stand
    float panelTop = canvas.y + 26.0f * scale;
    mDisplay.drawHistory({ (float)width - 210.0f, panelTop }, 8);
    mDisplay.drawLive(mInput.getCurrent(), { 20.0f, panelTop });
}

void TrainingScene::openPause(const std::string& reason)
{
    if (!mPaused)
    {
        mLastMouse = GetMousePosition();
    }
    mPaused = true;
    mPauseReason = reason;
    showPage(PausePage::Main);
}

void TrainingScene::closePause()
{
    mPaused = false;
    mInput.resetTicks(); // The button that closed the menu shouldn't also attack
}

void TrainingScene::showNote(const std::string& note)
{
    mNote = note;
    mNoteFrames = 90;
}

void TrainingScene::showPage(PausePage page, int selected)
{
    mPage = page;
    mMenu.clear();
    mMenuLayout = MenuLayout{};
    switch (page)
    {
    case PausePage::Main:
        mMenuLayout.top = 54.0f;
        mMenuLayout.width = 140.0f;
        mMenu.addAction("Resume", [this]() { closePause(); });
        mMenu.addAction("Training options", [this]() { showPage(PausePage::Options); });
        mMenu.addAction("Command list", [this]() { showPage(PausePage::Commands); });
        mMenu.addAction("Back to title", [this]() { switchTo("title", engine::SceneTransition::fade(0.6f)); });
#ifndef __EMSCRIPTEN__
        mMenu.addAction("Quit", [this]() { requestQuit(); });
#endif
        break;

    case PausePage::Options:
        mMenuLayout.top = 24.0f;
        mMenuLayout.width = 210.0f;
        mMenu.addChoice("Dummy", { "Stand", "Crouch", "Jump" }, &mDummyStance);
        mMenu.addChoice("Dummy guard", { "Off", "Block all" }, &mDummyBlock);
        mMenu.addToggle("Dummy breaks throws", &mDummyTechs);
        mMenu.addToggle("Refill health", &mRefillHealth);
        mMenu.addToggle("Infinite meter", &mInfiniteMeter);
        mMenu.addToggle("Show hitboxes", &mShowBoxes);
        mMenu.addAction("Fill meter", [this]() {
            if (mArena)
            {
                mArena->getFighter(0).setMeter(Fighter::METER_MAX);
            }
            showNote("Meter filled");
        });
        mMenu.addAction("Reset positions", [this]() {
            if (mArena)
            {
                mArena->reset();
            }
            showNote("Positions reset");
        });
        mMenu.addAction("Reload frame data", [this]() {
            loadData();
            showNote(mLoadError.empty() ? "Frame data loaded" : "Frame data error: " + mLoadError);
        });
        mMenu.addAction("Back", [this]() { showPage(PausePage::Main, 1); });
        break;

    case PausePage::Commands:
        mCommandScroll = 0;
        if (mArena)
        {
            mCommandRows = buildCommandRows(mData, mArena->getFighter(0).getCommandMoves(), mInput.getBindings(), mInput.getPadStyle());
        }
        break;
    }
    mMenu.select(selected);
}

void TrainingScene::updatePause()
{
    const MenuInput& input = mInput.getMenuInput();
    if (mPage == PausePage::Commands)
    {
        if (mInput.pressedThisFrame(Button::Start) && !input.back)
        {
            closePause();
            return;
        }
        if (input.back || input.confirm || IsMouseButtonPressed(MOUSE_BUTTON_RIGHT))
        {
            showPage(PausePage::Main, 2);
            return;
        }

        // Up and down scroll a row, left and right a page, and so does the mouse wheel
        if (mArena)
        {
            mCommandRows = buildCommandRows(mData, mArena->getFighter(0).getCommandMoves(), mInput.getBindings(), mInput.getPadStyle());
        }
        int scroll = mCommandScroll + (input.down ? 1 : 0) - (input.up ? 1 : 0) + (input.right ? kCommandRows : 0) - (input.left ? kCommandRows : 0);
        float wheel = GetMouseWheelMove();
        if (wheel != 0.0f)
        {
            scroll -= wheel > 0.0f ? 2 : -2;
        }
        int maxScroll = std::max(0, (int)mCommandRows.size() - kCommandRows);
        mCommandScroll = std::clamp(scroll, 0, maxScroll);
        return;
    }

    // Start resumes from anywhere; Escape is bound to Start too, so there it only means back
    bool backPressed = input.back || IsMouseButtonPressed(MOUSE_BUTTON_RIGHT);
    if (mInput.pressedThisFrame(Button::Start) && !input.back)
    {
        closePause();
        return;
    }
    if (backPressed)
    {
        if (mPage == PausePage::Options)
        {
            showPage(PausePage::Main, 1);
        }
        else
        {
            closePause();
        }
        return;
    }
    mMenu.update(input);
    handleMenuMouse(mMenu, mMenuLayout, mCanvas, mLastMouse);
}

void TrainingScene::drawPause() const
{
    DrawRectangle(0, 0, PixelCanvas::WIDTH, PixelCanvas::HEIGHT, Fade(Color{ 8, 4, 20, 255 }, 0.55f));
    PadStyle style = mInput.getPadStyle();
    std::string select = confirmLabel(style) + ": select";
    std::string back = backLabel(style) + ": back";
    const Color text{ 255, 240, 214, 255 };
    const Color shadow{ 20, 14, 34, 255 };
    auto centred = [&](const std::string& line, int y, Color color) {
        int x = (PixelCanvas::WIDTH - MeasureText(line.c_str(), 10)) / 2;
        DrawText(line.c_str(), x + 1, y + 1, 10, shadow);
        DrawText(line.c_str(), x, y, 10, color);
    };

    std::string hint;
    if (mPage == PausePage::Commands)
    {
        Rectangle panel{ 20.0f, 16.0f, PixelCanvas::WIDTH - 40.0f, 26.0f + kCommandRows * 12.0f };
        drawPanel(panel);
        centred("COMMAND LIST", (int)panel.y + 5, Color{ 255, 200, 90, 255 });
        const char* toward = "toward opponent";
        int towardX = (int)(panel.x + panel.width) - 8 - MeasureText(toward, 10);
        drawDirectionIcon(6, towardX - 10, (int)panel.y + 6, Color{ 170, 160, 190, 255 });
        DrawText(toward, towardX + 1, (int)panel.y + 6, 10, shadow);
        DrawText(toward, towardX, (int)panel.y + 5, 10, Color{ 170, 160, 190, 255 });
        DrawRectangle((int)panel.x + 6, (int)panel.y + 17, (int)panel.width - 12, 1, Color{ 90, 74, 120, 255 });
        drawCommandRows(mCommandRows, Rectangle{ panel.x + 12, panel.y + 22, panel.width - 20, kCommandRows * 12.0f }, mCommandScroll, kCommandRows);
        hint = std::string(style == PadStyle::Keyboard ? "Up/Down or wheel: scroll   " : "Up/Down: scroll   ") + back;
    }
    else
    {
        drawMenu(mMenu, mPage == PausePage::Main ? "PAUSED" : "TRAINING OPTIONS", mMenuLayout, mUiTick);
        Rectangle panel = mMenuLayout.panel(mMenu.size());
        if (!mPauseReason.empty() && mPage == PausePage::Main)
        {
            centred(mPauseReason, (int)panel.y - 14, Color{ 255, 170, 110, 255 });
        }
        if (mNoteFrames > 0)
        {
            centred(mNote, (int)(panel.y + panel.height + 4), Color{ 130, 230, 130, 255 });
        }
        if (mPage == PausePage::Options)
        {
            hint = select + "   Left/Right: change   " + back;
        }
        else
        {
            hint = select + "   " + (style == PadStyle::Keyboard ? "Esc" : backLabel(style) + " or " + startLabel(style)) + ": resume";
        }
    }
    drawCentredLabel(hint, PixelCanvas::HEIGHT - 14, text);
}

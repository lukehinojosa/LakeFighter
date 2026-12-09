#include "DojoScene.h"

#include <algorithm>

#include <raylib.h>

#include <core/Config.h>
#include <engine/SceneManager.h>

#include "../ui/DojoBackdrop.h"
#include "../ui/FighterView.h"
#include "../ui/Hud.h"

namespace
{
    const FighterLook kPlayerLook{ Color{ 178, 150, 72, 255 }, Color{ 70, 105, 45, 255 }, false };
    const FighterLook kSenseiLook{ Color{ 64, 56, 52, 255 }, Color{ 232, 222, 196, 255 }, false }; // Dark shell with pale rays
    const char* const kPaces[] = { "Often", "Normal", "Rarely" };
    const int kPaceFrames[] = { 45, 90, 160 };
    const Color kText{ 255, 240, 214, 255 };
    const Color kMuted{ 170, 160, 190, 255 };
    const Color kGold{ 255, 200, 90, 255 };
    const Rectangle kPanel{ 20.0f, 14.0f, PixelCanvas::WIDTH - 40.0f, 28.0f + 12 * 12.0f };

    Rectangle rowArea()
    {
        return Rectangle{ kPanel.x + 26, kPanel.y + 24, kPanel.width - 34, 12 * 12.0f };
    }

    bool isFree(const Fighter& fighter)
    {
        FighterState state = fighter.getState();
        return state == FighterState::Idle || state == FighterState::Walk || state == FighterState::Crouch;
    }
}

void DojoScene::onLoad()
{
    std::string error = loadCharacterFile(core::Config::findFile("characters/lampsilis.yaml"), mData);
    if (!error.empty())
    {
        mLoadError = error;
        return;
    }
    mArena = std::make_unique<Arena>(mData, mData);
    mFullHealth = mArena->getFighter(0).getHealth();
}

void DojoScene::onEnter()
{
    ++mSession.trainingVisits;
    mCues.reset();
    mInput.resetTicks();
    mInput.takeGamepadLost();
    mTicks = 0;
    mLastMouse = GetMousePosition();
    if (mArena)
    {
        mArena->reset();
    }
    mSensei.setInterval(kPaceFrames[mPace]);
    mSensei.reset();
    showPage(Page::Moves); // The first thing to do is pick what to learn
}

void DojoScene::onResume()
{
    mInput.resetTicks();
}

bool DojoScene::isChoosable(int row) const
{
    return row >= 0 && row < (int)mRows.size() && !mRows[row].heading && !mRows[row].moves.empty();
}

void DojoScene::applyChoices()
{
    std::vector<std::vector<std::string>> choices;
    for (const CommandRow& row : mRows)
    {
        if (!row.heading && mChosen.count(row.name) != 0)
        {
            choices.push_back(row.moves);
        }
    }
    mSensei.setChoices(std::move(choices));
    mSensei.setInterval(kPaceFrames[mPace]);
}

void DojoScene::showPage(Page page, int selected)
{
    if (mPage == Page::None && page != Page::None)
    {
        mSounds.play("pause");
        mLastMouse = GetMousePosition();
    }
    mPage = page;
    mMenu.clear();
    mMenuLayout = MenuLayout{};
    if (page == Page::Main)
    {
        mMenuLayout.top = 54.0f;
        mMenuLayout.width = 170.0f;
        mMenu.addAction("Resume", [this]() { closePause(); });
        mMenu.addAction("Choose moves", [this]() { showPage(Page::Moves); });
        mMenu.addChoice("Sensei shows a move", { kPaces[0], kPaces[1], kPaces[2] }, &mPace);
        mMenu.addAction("Reset positions", [this]() {
            if (mArena)
            {
                mArena->reset();
            }
            closePause();
        });
        mMenu.addAction("Back to title", [this]() { switchTo("title", engine::SceneTransition::fade(0.6f)); });
        mMenu.select(selected);
    }
    else if (page == Page::Moves && mArena)
    {
        mRows = buildCommandRows(mData, mArena->getFighter(0).getCommandMoves(), mInput.getBindings(), mInput.getPadStyle());
        if (!isChoosable(mCursor))
        {
            mCursor = 0;
            moveCursor(1);
        }
    }
}

void DojoScene::closePause()
{
    applyChoices();
    mPage = Page::None;
    mInput.resetTicks(); // The button that closed the menu shouldn't also attack
}

void DojoScene::moveCursor(int step)
{
    int count = (int)mRows.size();
    for (int tries = 0; tries < count; ++tries)
    {
        mCursor = (mCursor + step + count) % count;
        if (isChoosable(mCursor))
        {
            break;
        }
    }
    // Headings just above the cursor come into view with it
    int top = mCursor;
    while (top > 0 && mRows[top - 1].heading)
    {
        --top;
    }
    mScroll = std::min(mScroll, top);
    mScroll = std::max(mScroll, mCursor - VISIBLE_ROWS + 1);
    mScroll = std::clamp(mScroll, 0, std::max(0, count - VISIBLE_ROWS));
}

void DojoScene::updateMoves()
{
    const MenuInput& input = mInput.getMenuInput();
    if (mInput.pressedThisFrame(Button::Start) && !input.back)
    {
        closePause();
        return;
    }
    if (input.back || IsMouseButtonPressed(MOUSE_BUTTON_RIGHT))
    {
        mSounds.play("menu_back");
        closePause(); // Done choosing; the pause menu is a Start press away
        return;
    }
    mRows = buildCommandRows(mData, mArena->getFighter(0).getCommandMoves(), mInput.getBindings(), mInput.getPadStyle());
    if (input.up || input.down)
    {
        moveCursor(input.up ? -1 : 1);
        mSounds.play("menu_move");
    }
    float wheel = GetMouseWheelMove();
    int dragged = mTouchScroll.rows(mInput.getTouch(), mCanvas, 12.0f);
    if (wheel != 0.0f || dragged != 0)
    {
        mScroll = std::clamp(mScroll - (int)wheel + dragged, 0, std::max(0, (int)mRows.size() - VISIBLE_ROWS));
    }

    // Pointing at a row moves the cursor there; clicking or tapping it picks it too
    Rectangle area = rowArea();
    const TouchControls& touch = mInput.getTouch();
    Vector2 mouse = GetMousePosition();
    bool clicked = IsMouseButtonPressed(MOUSE_BUTTON_LEFT) || touch.wasTapped();
    Vector2 point = mCanvas.toCanvas(touch.wasTapped() ? Vector2{ touch.getTapX(), touch.getTapY() } : mouse);
    bool moved = mouse.x != mLastMouse.x || mouse.y != mLastMouse.y;
    mLastMouse = mouse;
    bool toggle = input.confirm;
    if ((moved || clicked) && point.x >= area.x - 14 && point.x < area.x + area.width && point.y >= area.y && point.y < area.y + area.height)
    {
        int row = mScroll + (int)((point.y - area.y) / 12.0f);
        if (isChoosable(row))
        {
            mCursor = row;
            toggle = toggle || clicked;
        }
    }
    if (toggle && isChoosable(mCursor))
    {
        const std::string& name = mRows[mCursor].name;
        if (mChosen.count(name) != 0)
        {
            mChosen.erase(name);
            mSounds.play("menu_back");
        }
        else
        {
            mChosen.insert(name);
            mSounds.play("menu_select");
        }
    }
}

void DojoScene::onFixedUpdate(double)
{
    if (mPage != Page::None || !mArena)
    {
        return;
    }
    mInput.sampleTick();
    mInput.markFighting();
    ++mTicks;
    for (int index = 0; index < 2; ++index)
    {
        mArena->getFighter(index).setMeter(Fighter::METER_MAX);
    }
    mArena->tick(mInput.getCurrent(), mSensei.think(*mArena, 1));
    mCues.watch(*mArena);
    mSounds.play(mCues.take());
    if (isFree(mArena->getFighter(0)) && isFree(mArena->getFighter(1)))
    {
        mArena->getFighter(0).setHealth(mFullHealth); // Nobody gets knocked out in the dojo
        mArena->getFighter(1).setHealth(mFullHealth);
    }
}

void DojoScene::onUpdate(double, double)
{
    ++mUiTick;
    if (mInput.takeGamepadLost() && mPage == Page::None)
    {
        showPage(Page::Main);
        return;
    }
    if (mPage == Page::Moves)
    {
        updateMoves();
        return;
    }
    if (mPage == Page::Main)
    {
        const MenuInput& input = mInput.getMenuInput();
        if ((mInput.pressedThisFrame(Button::Start) && !input.back) || input.back || IsMouseButtonPressed(MOUSE_BUTTON_RIGHT))
        {
            if (input.back)
            {
                mSounds.play("menu_back");
            }
            closePause();
            return;
        }
        mMenu.update(input);
        handleMenuMouse(mMenu, mMenuLayout, mCanvas, mLastMouse, mInput.getTouch());
        mSounds.playMenu(mMenu);
        return;
    }
    if (mInput.pressedThisFrame(Button::Start))
    {
        showPage(Page::Main);
    }
}

std::string DojoScene::describe(const std::string& moveName) const
{
    const char* const strengths[] = { "light", "medium", "heavy" };
    for (const CommandRow& row : mRows)
    {
        for (size_t index = 0; index < row.moves.size(); ++index)
        {
            if (row.moves[index] == moveName)
            {
                if (row.moves.size() == 3)
                {
                    return row.name + " (" + strengths[index] + ")";
                }
                const char* stance = moveName.rfind("crouch_", 0) == 0 ? "Crouching " : (moveName.rfind("jump_", 0) == 0 ? "Jumping " : (moveName.rfind("stand_", 0) == 0 ? "Standing " : ""));
                return stance + row.name;
            }
        }
    }
    return moveName;
}

void DojoScene::drawHud(const StageView& view) const
{
    drawShadowText("DOJO", 8, 6, kGold);
    const Fighter& sensei = mArena->getFighter(1);
    drawPlayerTag(mArena->getFighter(0), view, 0, "You");
    drawPlayerTag(sensei, view, 3, "Sensei");
    const std::string& showing = mSensei.getShowing();
    if (!showing.empty())
    {
        drawShadowTextCentred("Watch: " + describe(showing), 30, kText);
    }
    else if (mSensei.getChoices().empty())
    {
        drawShadowTextCentred("The Sensei is only guarding. Pause to choose moves.", 30, kMuted);
    }
    std::string hint = startLabel(mInput.getPadStyle()) + ": choose moves and pace";
    drawCentredLabel(hint, PixelCanvas::HEIGHT - 12, kText);
}

void DojoScene::drawMoves() const
{
    DrawRectangle(0, 0, PixelCanvas::WIDTH, PixelCanvas::HEIGHT, Fade(Color{ 8, 4, 20, 255 }, 0.55f));
    drawPanel(kPanel);
    drawShadowTextCentred("CHOOSE MOVES FOR THE SENSEI", (int)kPanel.y + 5, kGold);
    std::string count = std::to_string(mChosen.size()) + " chosen";
    drawShadowText(count, (int)(kPanel.x + kPanel.width) - 8 - MeasureText(count.c_str(), 10), (int)kPanel.y + 5, kMuted);
    DrawRectangle((int)kPanel.x + 6, (int)kPanel.y + 17, (int)kPanel.width - 12, 1, Color{ 90, 74, 120, 255 });

    Rectangle area = rowArea();
    int cursorY = (int)area.y + (mCursor - mScroll) * 12;
    if (mCursor >= mScroll && mCursor < mScroll + VISIBLE_ROWS)
    {
        DrawRectangle((int)area.x - 16, cursorY - 1, (int)area.width + 14, 11, Fade(kGold, 0.18f));
    }
    for (int row = mScroll; row < (int)mRows.size() && row < mScroll + VISIBLE_ROWS; ++row)
    {
        if (!isChoosable(row))
        {
            continue;
        }
        int y = (int)area.y + (row - mScroll) * 12;
        bool chosen = mChosen.count(mRows[row].name) != 0;
        DrawRectangleLines((int)area.x - 13, y + 1, 8, 8, row == mCursor ? kGold : kMuted);
        if (chosen)
        {
            DrawRectangle((int)area.x - 11, y + 3, 4, 4, kGold);
        }
    }
    drawCommandRows(mRows, area, mScroll, VISIBLE_ROWS);

    PadStyle style = mInput.getPadStyle();
    std::string hint = confirmLabel(style) + ": pick   " + backLabel(style) + ": start training";
    drawCentredLabel(hint, PixelCanvas::HEIGHT - 14, kText);
}

void DojoScene::onRenderOffscreen()
{
    mCanvas.begin();
    float stageWidth = mArena ? mArena->getSettings().stageWidth : 1536.0f;
    float focus = stageWidth / 2;
    if (mArena)
    {
        focus = (mArena->getFighter(0).getX() + mArena->getFighter(1).getX()) / 2;
    }
    StageView view = StageView::follow(focus, stageWidth, PixelCanvas::WIDTH);
    DojoBackdrop::draw(view.cameraX, stageWidth, (float)getTime());

    if (!mArena)
    {
        drawShadowTextCentred("Couldn't load the fighters: " + mLoadError, 100, kHudWarning);
        mCanvas.end();
        return;
    }
    int freeze = mArena->getSuperFreeze();
    if (freeze > 0)
    {
        DrawRectangle(0, 0, PixelCanvas::WIDTH, PixelCanvas::HEIGHT, Fade(Color{ 10, 6, 30, 255 }, 0.55f));
    }
    int hitstop = mArena->getHitstop();
    for (int index = 1; index >= 0; --index)
    {
        const Fighter& fighter = mArena->getFighter(index);
        FighterState state = fighter.getState();
        bool reacting = state == FighterState::Hitstun || state == FighterState::Blockstun || state == FighterState::AirHit;
        float shake = (hitstop > 0 && reacting) ? ((hitstop % 2 == 0) ? 1.0f : -1.0f) : 0.0f;
        drawFighter(fighter, view, index == 0 ? kPlayerLook : kSenseiLook, shake);
    }
    for (const Arena::Projectile& projectile : mArena->getProjectiles())
    {
        drawProjectile(projectile, view, (int)mTicks);
    }
    if (freeze > 0)
    {
        drawLureFlash(mArena->getFighter(mArena->getFreezeOwner()), view, (int)mTicks);
    }

    if (mPage == Page::None)
    {
        drawHud(view);
    }
    else if (mPage == Page::Main)
    {
        DrawRectangle(0, 0, PixelCanvas::WIDTH, PixelCanvas::HEIGHT, Fade(Color{ 8, 4, 20, 255 }, 0.55f));
        drawMenu(mMenu, "DOJO", mMenuLayout, mUiTick);
        PadStyle style = mInput.getPadStyle();
        drawCentredLabel(confirmLabel(style) + ": select   Left/Right: change   " + resumeLabel(style) + ": resume", PixelCanvas::HEIGHT - 14, kText);
    }
    else
    {
        drawMoves();
    }
    mCanvas.end();
}

void DojoScene::onDraw2D()
{
    mCanvas.present();
}

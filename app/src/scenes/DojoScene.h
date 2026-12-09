#pragma once

#include <memory>
#include <set>
#include <string>
#include <vector>

#include <engine/Scene.h>

#include "../Session.h"
#include "../audio/SoundBank.h"
#include "../audio/SoundCues.h"
#include "../combat/Arena.h"
#include "../fighters/SenseiAI.h"
#include "../input/PlayerInput.h"
#include "../ui/FighterView.h"
#include "../ui/Menu.h"
#include "../ui/MenuView.h"
#include "../ui/PixelCanvas.h"

// The dojo: the player picks moves from their command list and the Sensei shows them, one after another, in a
// dance studio. Between moves the Sensei only defends, guarding most attacks but not all of them.
class DojoScene : public engine::Scene
{
public:
    DojoScene(Session& session, PlayerInput& input, PixelCanvas& canvas, SoundBank& sounds) : mSession(session), mInput(input), mCanvas(canvas), mSounds(sounds) {}

private:
    enum class Page
    {
        None, // Training, not paused
        Main,
        Moves
    };

    static constexpr int VISIBLE_ROWS = 12;

    void onLoad() override;
    void onEnter() override;
    void onResume() override;
    void onFixedUpdate(double dt) override;
    void onUpdate(double frameDt, double alpha) override;
    void onRenderOffscreen() override;
    void onDraw2D() override;

    void showPage(Page page, int selected = 0);
    void closePause();
    void updateMoves();
    void moveCursor(int step);
    void applyChoices();
    bool isChoosable(int row) const;
    std::string describe(const std::string& moveName) const; // Such as "Glochidia Burst (heavy)"
    void drawMoves() const;
    void drawHud(const StageView& view) const;

    Session& mSession;
    PlayerInput& mInput;
    PixelCanvas& mCanvas;
    SoundBank& mSounds;
    SoundCues mCues;

    CharacterData mData;
    std::unique_ptr<Arena> mArena;
    std::string mLoadError;
    SenseiAI mSensei{ 0x5E15E1u };
    int mFullHealth = 0;
    long long mTicks = 0;

    Page mPage = Page::Moves;
    Menu mMenu;
    MenuLayout mMenuLayout;
    Vector2 mLastMouse{};
    int mUiTick = 0;
    int mPace = 1; // Index into the pace choices
    std::vector<CommandRow> mRows;
    std::set<std::string> mChosen; // Row names, which stay the same when the rows are rebuilt for another device
    int mCursor = 0;
    int mScroll = 0;
    TouchScroller mTouchScroll;
};

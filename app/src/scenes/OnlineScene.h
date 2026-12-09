#pragma once

#include <array>
#include <functional>
#include <string>
#include <vector>

#include <engine/Scene.h>

#include "../Session.h"
#include "../audio/SoundBank.h"
#include "../audio/SoundCues.h"
#include "../input/PlayerInput.h"
#include "../online/OnlineRoom.h"
#include "../stage/ArcadeData.h"
#include "../ui/EncounterView.h"
#include "../ui/Menu.h"
#include "../ui/MenuView.h"
#include "../ui/PixelCanvas.h"

// Online play: host a lobby and share its code, or join with one. The host sets the mode, lives, time and teams;
// anyone can bring a second player, and after each match everyone goes back to the lobby.
class OnlineScene : public engine::Scene
{
public:
    OnlineScene(Session& session, PlayerInputs& inputs, PixelCanvas& canvas, SoundBank& sounds)
        : mSession(session), mInputs(inputs), mCanvas(canvas), mSounds(sounds)
    {
    }

private:
    enum class Stage
    {
        Menu, // Host or Join
        Code, // Typing a code to join
        Room // Connecting, the lobby, a match, or why it failed: whatever the room is doing
    };

    void onLoad() override;
    void onEnter() override;
    void onExit() override;
    void onFixedUpdate(double dt) override;
    void onUpdate(double frameDt, double alpha) override;
    void onRenderOffscreen() override;
    void onDraw2D() override;

    void openMenu();
    void openCode();
    void updateCode(const MenuInput& input);
    void pressCodeCell(int cell);
    void join();
    void updateLobby(const MenuInput& input);
    void buildLobbyMenu();
    void syncLobbyChoices();
    void applyLobbyChoices();
    void updateSecondPlayer();
    void watchFirstPlayer();
    void seatLocalPlayers();
    void updateMatch(const MenuInput& input);
    void openMatchMenu();
    void leaveRoom();
    void copyCode();
    void notice(const std::string& text);
    MenuInput menuInput() const;
    bool startPressed() const;
    int startPresser() const; // Which of this device's players pressed Start, or -1
    std::vector<CommandRow> commandRows() const;
    std::vector<std::string> playerNames() const;

    void drawCode() const;
    void drawLobby() const;
    void drawConnecting() const;
    void drawFailed() const;
    void drawMatch() const;
    void stepArcade();
    void drawArcade() const;

    Session& mSession;
    PlayerInputs& mInputs;
    PixelCanvas& mCanvas;
    SoundBank& mSounds;
    SoundCues mCues;

    CharacterData mFighter;
    std::string mLoadError;
    ArcadeData mArcade; // Arcade runs are offered only if this loaded
    CollectPopup mPopup;
    OnlineRoom mRoom{ mFighter };
    OnlineRoom::State mSeenState = OnlineRoom::State::Idle;

    Stage mStage = Stage::Menu;
    Menu mMenu;
    MenuLayout mMenuLayout;
    Vector2 mLastMouse{};
    int mTick = 0;
    bool mRebuild = false;
    std::function<void()> mPending;

    std::string mCode;
    int mCodeCursor = 0; // Which letter or button the controller is on

    int mModeIndex = 0;
    int mLivesIndex = 2;
    int mTimeIndex = 1;
    int mStageIndex = 0;
    bool mBuiltArcade = false;
    std::array<int, 4> mTeamIndex{};
    int mBuiltPlayers = -1;
    int mBuiltLocal = -1;

    bool mAwaitingSecond = false; // Waiting for a second player here to press something
    int mAwaitFrames = 0;
    InputDevice mFirstLast{ InputDevice::Kind::Keyboard }; // What the first player here last pressed
    InputDevice mFirstDevice{ InputDevice::Kind::Any };
    InputDevice mSecondDevice{ InputDevice::Kind::Gamepad, -1 };

    bool mMatchMenu = false;
    CommandListPage mCommands;
    int mMenuOwner = 0; // Which of this device's players opened the match menu
    VersusMatch::Phase mSeenPhase = VersusMatch::Phase::RoundIntro;
    long long mMatchTicks = 0;
    int mResultsShown = 0;
    int mWaitingFrames = 0;

    std::string mNotice;
    int mNoticeFrames = 0;
};

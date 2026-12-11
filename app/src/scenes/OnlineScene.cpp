#include "OnlineScene.h"

#include <algorithm>
#include <iterator>
#include <random>
#include <string>

#include <raylib.h>

#include <core/Config.h>
#include <engine/SceneManager.h>

#ifdef __EMSCRIPTEN__
#include <emscripten/emscripten.h>

EM_JS(void, jsCopyText, (const char* text), {
    if (navigator.clipboard)
    {
        navigator.clipboard.writeText(UTF8ToString(text)).catch(() => {});
    }
});
#endif

#include "../audio/SoundCues.h"
#include "../ui/ArcadeView.h"
#include "../ui/FighterView.h"
#include "../ui/Hud.h"
#include "../ui/LakeBackdrop.h"
#include "../ui/VersusView.h"

namespace
{
    using State = OnlineRoom::State;
    using Phase = VersusMatch::Phase;
    const engine::SceneTransition kFade = engine::SceneTransition::fade(0.6f);
    const Color kDimText{ 190, 180, 210, 255 };
    const Color kPanelEdge{ 90, 74, 120, 255 };
    const Color kLeftTeam{ 120, 200, 255, 255 };
    const Color kRightTeam{ 255, 150, 130, 255 };
    const InputDevice kNoDevice{ InputDevice::Kind::Gamepad, -1 };
    const int kGamepads = 4;
    const int kCodeColumns = 8;
    const int kCodeRows = 4;
    const int kCodeCells = kCodeColumns * kCodeRows;
    const int kCodeButtons = 3; // Delete, Join, Back under the letters
    const int kCellWidth = 24;
    const int kCellHeight = 16;
    const int kGridTop = 76;
    const int kAwaitLimit = 600;
    const char* const kTimeNames[] = { "60", "99", "120", "180", "300", "None" };

    const int kNoticeWidth = PixelCanvas::WIDTH - 32;

    // How many lines drawShadowTextWrapped breaks text into
    int wrappedLines(const std::string& text, int maxWidth)
    {
        int lines = 1;
        std::string line;
        for (char c : text)
        {
            if (!line.empty() && MeasureText((line + c).c_str(), 10) > maxWidth)
            {
                ++lines;
                line.clear();
            }
            line += c;
        }
        return lines;
    }

    int gridLeft()
    {
        return (PixelCanvas::WIDTH - kCodeColumns * kCellWidth) / 2;
    }

    Rectangle codeCellRect(int cell)
    {
        if (cell < kCodeCells)
        {
            float x = (float)(gridLeft() + (cell % kCodeColumns) * kCellWidth);
            float y = (float)(kGridTop + (cell / kCodeColumns) * kCellHeight);
            return Rectangle{ x, y, (float)kCellWidth - 2, (float)kCellHeight - 2 };
        }
        int button = cell - kCodeCells;
        float width = (float)(kCodeColumns * kCellWidth) / kCodeButtons;
        return Rectangle{ gridLeft() + button * width, (float)(kGridTop + kCodeRows * kCellHeight + 4), width - 2, (float)kCellHeight };
    }

    const char* codeButtonName(int button)
    {
        static const char* const kNames[] = { "Delete", "Join", "Back" };
        return kNames[button];
    }

    bool anyKeyboardPress()
    {
        static const int kKeys[] = { KEY_ENTER, KEY_SPACE, KEY_F, KEY_G, KEY_H, KEY_J, KEY_K, KEY_L, KEY_U, KEY_I, KEY_O, KEY_W, KEY_A, KEY_S,
                                     KEY_D, KEY_UP, KEY_DOWN, KEY_LEFT, KEY_RIGHT, KEY_KP_ENTER };
        for (int key : kKeys)
        {
            if (IsKeyPressed(key))
            {
                return true;
            }
        }
        return false;
    }

    bool anyGamepadPress(const engine::InputSystem& system, int gamepad)
    {
        if (!system.isGamepadConnected(gamepad))
        {
            return false;
        }
        for (int button = GAMEPAD_BUTTON_LEFT_FACE_UP; button <= GAMEPAD_BUTTON_RIGHT_THUMB; ++button)
        {
            if (system.isGamepadButtonPressed(gamepad, button))
            {
                return true;
            }
        }
        return false;
    }
}

void OnlineScene::onLoad()
{
    mLoadError = loadCharacterFile(core::Config::findFile("characters/lampsilis.yaml"), mFighter);
    if (mArcade.load([](const std::string& file) { return core::Config::findFile(file); }).empty())
    {
        mRoom.setArcadeData(&mArcade);
    }
}

void OnlineScene::onEnter()
{
    mRoom.leave();
    mAwaitingSecond = false;
    mFirstDevice = InputDevice{ InputDevice::Kind::Any };
    mSecondDevice = kNoDevice;
    seatLocalPlayers();
    openMenu();
}

void OnlineScene::onExit()
{
    mRoom.leave();
    mSession.players = 1;
    mInputs[0]->setDevice(InputDevice{ InputDevice::Kind::Any });
}

void OnlineScene::openMenu()
{
    mStage = Stage::Menu;
    mMenu.clear();
    mMenuLayout = MenuLayout{};
    mMenuLayout.top = 84.0f;
    mMenuLayout.width = 150.0f;
    mMenu.addAction("Host a lobby", [this]() {
        mPending = [this]() {
            mRoom.host();
            mStage = Stage::Room;
            mRebuild = true;
        };
    });
    mMenu.addAction("Join with a code", [this]() { mPending = [this]() { openCode(); }; });
    mMenu.addAction("Back", [this]() { switchTo("multiplayer", kFade); });
}

void OnlineScene::openCode()
{
    mStage = Stage::Code;
    mCode.clear();
    mCodeCursor = 0;
}

void OnlineScene::join()
{
    if ((int)mCode.size() != OnlineHub::CODE_LENGTH)
    {
        mSounds.play("menu_back");
        return;
    }
    mSounds.play("menu_confirm");
    mRoom.join(mCode);
    mStage = Stage::Room;
    mRebuild = true;
}

void OnlineScene::pressCodeCell(int cell)
{
    if (cell < kCodeCells)
    {
        if ((int)mCode.size() < OnlineHub::CODE_LENGTH)
        {
            mCode += net::Rendezvous::CODE_LETTERS[cell];
            mSounds.play("menu_move");
        }
        if ((int)mCode.size() == OnlineHub::CODE_LENGTH)
        {
            mCodeCursor = kCodeCells + 1; // Straight to Join
        }
        return;
    }
    int button = cell - kCodeCells;
    if (button == 0 && !mCode.empty())
    {
        mCode.pop_back();
        mSounds.play("menu_move");
    }
    else if (button == 1)
    {
        join();
    }
    else if (button == 2)
    {
        mSounds.play("menu_back");
        openMenu();
    }
}

void OnlineScene::updateCode(const MenuInput& input)
{
    bool typed = false;
    for (int letter = GetCharPressed(); letter != 0; letter = GetCharPressed())
    {
        typed = true;
        std::string one = OnlineHub::normalizeCode(std::string(1, (char)letter));
        if (!one.empty() && (int)mCode.size() < OnlineHub::CODE_LENGTH)
        {
            mCode += one;
            mSounds.play("menu_move");
            if ((int)mCode.size() == OnlineHub::CODE_LENGTH)
            {
                mCodeCursor = kCodeCells + 1;
            }
        }
    }
    if ((IsKeyDown(KEY_LEFT_CONTROL) || IsKeyDown(KEY_RIGHT_CONTROL)) && IsKeyPressed(KEY_V))
    {
        const char* pClip = GetClipboardText();
        if (pClip != nullptr)
        {
            mCode = OnlineHub::normalizeCode(pClip);
        }
        return;
    }
    if (IsKeyPressed(KEY_BACKSPACE))
    {
        if (!mCode.empty())
        {
            mCode.pop_back();
            mSounds.play("menu_move");
        }
        return;
    }
    if (IsKeyPressed(KEY_ESCAPE) || IsMouseButtonPressed(MOUSE_BUTTON_RIGHT))
    {
        mSounds.play("menu_back");
        openMenu();
        return;
    }
    if ((IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_KP_ENTER)) && (int)mCode.size() == OnlineHub::CODE_LENGTH)
    {
        join();
        return;
    }

    const TouchControls& touch = mInputs[0]->getTouch();
    if (touch.wasTapped() || IsMouseButtonPressed(MOUSE_BUTTON_LEFT))
    {
        Vector2 point = mCanvas.toCanvas(touch.wasTapped() ? Vector2{ touch.getTapX(), touch.getTapY() } : GetMousePosition());
        for (int cell = 0; cell < kCodeCells + kCodeButtons; ++cell)
        {
            if (CheckCollisionPointRec(point, codeCellRect(cell)))
            {
                mCodeCursor = cell;
                pressCodeCell(cell);
                return;
            }
        }
    }
    if (typed)
    {
        return; // Letters typed on the keyboard shouldn't also move the cursor or press a cell
    }

    bool onButtons = mCodeCursor >= kCodeCells;
    int row = onButtons ? kCodeRows : mCodeCursor / kCodeColumns;
    int column = onButtons ? (mCodeCursor - kCodeCells) * kCodeColumns / kCodeButtons + 1 : mCodeCursor % kCodeColumns;
    if (input.left || input.right)
    {
        if (onButtons)
        {
            int button = (mCodeCursor - kCodeCells + (input.left ? kCodeButtons - 1 : 1)) % kCodeButtons;
            column = button * kCodeColumns / kCodeButtons + 1;
        }
        else
        {
            column = (column + (input.left ? kCodeColumns - 1 : 1)) % kCodeColumns;
        }
        mSounds.play("menu_move");
    }
    if (input.up || input.down)
    {
        row = (row + (input.up ? kCodeRows : 1)) % (kCodeRows + 1);
        mSounds.play("menu_move");
    }
    if (row < kCodeRows)
    {
        mCodeCursor = row * kCodeColumns + column;
    }
    else
    {
        mCodeCursor = kCodeCells + std::min(kCodeButtons - 1, column * kCodeButtons / kCodeColumns);
    }
    if (input.confirm)
    {
        pressCodeCell(mCodeCursor);
    }
    else if (input.back)
    {
        if (mCode.empty())
        {
            mSounds.play("menu_back");
            openMenu();
        }
        else
        {
            mCode.pop_back();
        }
    }
}

void OnlineScene::seatLocalPlayers()
{
    int local = mRoom.getState() == State::Idle ? 1 : std::max(1, mRoom.getLocalCount());
    if (local < 2)
    {
        mFirstDevice = InputDevice{ InputDevice::Kind::Any };
        mSecondDevice = kNoDevice;
    }
    mSession.players = local;
    mSession.devices[0] = mFirstDevice;
    mSession.devices[1] = local > 1 ? mSecondDevice : kNoDevice;
    for (int player = 0; player < 2; ++player)
    {
        if (mInputs[player]->getDevice() != mSession.devices[player])
        {
            mInputs[player]->setDevice(mSession.devices[player]);
        }
    }
}

void OnlineScene::watchFirstPlayer()
{
    if (mRoom.getLocalCount() > 1)
    {
        return;
    }
    const engine::InputSystem& system = mInputs[0]->getSystem();
    for (int gamepad = 0; gamepad < kGamepads; ++gamepad)
    {
        if (anyGamepadPress(system, gamepad))
        {
            mFirstLast = InputDevice{ InputDevice::Kind::Gamepad, gamepad };
        }
    }
    if (anyKeyboardPress() || IsMouseButtonPressed(MOUSE_BUTTON_LEFT))
    {
        mFirstLast = InputDevice{ InputDevice::Kind::Keyboard };
    }
    if (mInputs[0]->getTouch().wasTapped())
    {
        mFirstLast = InputDevice{ InputDevice::Kind::Touch };
    }
}

void OnlineScene::updateSecondPlayer()
{
    if (!mAwaitingSecond)
    {
        return;
    }
    if (++mAwaitFrames > kAwaitLimit || mRoom.getLocalCount() > 1)
    {
        mAwaitingSecond = false;
        return;
    }
    if (mAwaitFrames < 3)
    {
        return; // The press that asked for a second player isn't that player
    }
    if (IsKeyPressed(KEY_ESCAPE) || IsMouseButtonPressed(MOUSE_BUTTON_RIGHT))
    {
        mAwaitingSecond = false;
        mSounds.play("menu_back");
        return;
    }
    InputDevice chosen = kNoDevice;
    InputDevice first = mFirstLast;
    const engine::InputSystem& system = mInputs[0]->getSystem();
    for (int gamepad = 0; gamepad < kGamepads; ++gamepad)
    {
        if (anyGamepadPress(system, gamepad) && first != InputDevice{ InputDevice::Kind::Gamepad, gamepad })
        {
            chosen = InputDevice{ InputDevice::Kind::Gamepad, gamepad };
        }
    }
    if (chosen == kNoDevice && anyKeyboardPress())
    {
        if (first.isKeyboard())
        {
            first = InputDevice{ InputDevice::Kind::KeyboardLeft }; // One keyboard, split in half between the two
            chosen = InputDevice{ InputDevice::Kind::KeyboardRight };
        }
        else
        {
            chosen = InputDevice{ InputDevice::Kind::Keyboard };
        }
    }
    if (chosen == kNoDevice && mInputs[0]->getTouch().wasTapped() && first.kind != InputDevice::Kind::Touch)
    {
        chosen = InputDevice{ InputDevice::Kind::Touch };
    }
    if (chosen == kNoDevice)
    {
        return;
    }
    mFirstDevice = first;
    mSecondDevice = chosen;
    mAwaitingSecond = false;
    mSounds.play("menu_confirm");
    mRoom.addLocalPlayer();
}

void OnlineScene::syncLobbyChoices()
{
    const Lobby& lobby = mRoom.getLobby();
    mModeIndex = lobby.arcade ? 2 : (lobby.twoOnTwo ? 1 : 0);
    mStageIndex = lobby.stage;
    mLivesIndex = lobby.lives - 1;
    mTimeIndex = 0;
    for (int index = 0; index < (int)std::size(Lobby::TIME_CHOICES); ++index)
    {
        if (Lobby::TIME_CHOICES[index] == lobby.seconds)
        {
            mTimeIndex = index;
        }
    }
    for (int index = 0; index < (int)lobby.players.size() && index < 4; ++index)
    {
        mTeamIndex[index] = lobby.players[index].team;
    }
}

void OnlineScene::applyLobbyChoices()
{
    if (!mRoom.isHost())
    {
        return;
    }
    Lobby& lobby = mRoom.editLobby();
    bool changed = false;
    if (lobby.twoOnTwo != (mModeIndex == 1))
    {
        lobby.setTwoOnTwo(mModeIndex == 1);
        changed = true;
    }
    if (lobby.arcade != (mModeIndex == 2))
    {
        lobby.setArcade(mModeIndex == 2);
        changed = true;
    }
    if (lobby.stage != mStageIndex)
    {
        lobby.setStage(mStageIndex, mRoom.getStageCount());
        changed = true;
    }
    if (lobby.lives != mLivesIndex + 1)
    {
        lobby.lives = mLivesIndex + 1;
        changed = true;
    }
    if (lobby.seconds != Lobby::TIME_CHOICES[mTimeIndex])
    {
        lobby.seconds = Lobby::TIME_CHOICES[mTimeIndex];
        changed = true;
    }
    for (int index = 0; index < (int)lobby.players.size() && index < 4; ++index)
    {
        if (lobby.players[index].team != mTeamIndex[index])
        {
            lobby.setTeam(index, mTeamIndex[index]);
            changed = true;
        }
    }
    if (changed)
    {
        mRoom.lobbyChanged();
    }
}

void OnlineScene::buildLobbyMenu()
{
    const Lobby& lobby = mRoom.getLobby();
    int selected = mMenu.getSelected();
    mMenu.clear();
    mMenuLayout = MenuLayout{};
    mMenuLayout.centerX = 290.0f;
    mMenuLayout.top = 24.0f;
    mMenuLayout.width = 176.0f;
    mMenuLayout.rowHeight = 11.0f;
    syncLobbyChoices();
    if (mRoom.isHost())
    {
        mMenu.addAction("Start", [this]() {
            if (mRoom.startMatch())
            {
                mSounds.play("menu_confirm");
            }
            else
            {
                notice(mRoom.getLobby().startProblem());
            }
        });
        std::vector<std::string> modes = { "1v1", "2v2" };
        if (mRoom.getStageCount() > 0)
        {
            modes.push_back("Arcade");
        }
        mMenu.addChoice("Mode", modes, &mModeIndex);
        if (lobby.arcade)
        {
            std::vector<std::string> stages;
            for (int stage = 0; stage < mRoom.getStageCount(); ++stage)
            {
                stages.push_back(std::to_string(stage + 1));
            }
            mMenu.addChoice("Start at stage", stages, &mStageIndex);
        }
        else
        {
            mMenu.addChoice("Lives", { "1", "2", "3", "4", "5", "6", "7", "8", "9" }, &mLivesIndex);
            mMenu.addChoice("Time", std::vector<std::string>(std::begin(kTimeNames), std::end(kTimeNames)), &mTimeIndex);
            for (int index = 0; index < (int)lobby.players.size(); ++index)
            {
                mMenu.addChoice("P" + std::to_string(index + 1) + " team", { "Left", "Right" }, &mTeamIndex[index]);
            }
            mMenu.addAction("Shuffle teams", [this]() {
                mRoom.editLobby().randomizeTeams(std::random_device{}());
                mRoom.lobbyChanged();
            });
        }
    }
    if (mRoom.getLocalCount() < Lobby::MAX_LOCAL)
    {
        mMenu.addAction("Add a player here", [this]() {
            if ((int)mRoom.getLobby().players.size() >= mRoom.getLobby().maxPlayers())
            {
                notice("The lobby is full");
                return;
            }
            mAwaitingSecond = true;
            mAwaitFrames = 0;
        });
    }
    else
    {
        mMenu.addAction("Remove my 2nd player", [this]() { mRoom.removeLocalPlayer(); });
    }
    if (mRoom.isHost())
    {
        mMenu.addAction("Copy the code", [this]() { copyCode(); });
    }
    mMenu.addAction("Leave", [this]() { mPending = [this]() { leaveRoom(); }; });
    mMenu.select(std::clamp(selected, 0, mMenu.size() - 1));
    mBuiltPlayers = (int)lobby.players.size();
    mBuiltLocal = mRoom.getLocalCount();
    mBuiltArcade = lobby.arcade;
}

void OnlineScene::copyCode()
{
    std::string text = mRoom.getCode();
#ifdef __EMSCRIPTEN__
    jsCopyText(text.c_str());
#else
    SetClipboardText(text.c_str());
#endif
    notice("Code copied: " + text);
}

void OnlineScene::leaveRoom()
{
    mRoom.leave();
    mAwaitingSecond = false;
    seatLocalPlayers();
    openMenu();
}

void OnlineScene::notice(const std::string& text)
{
    if (text.empty())
    {
        return;
    }
    mNotice = text;
    mNoticeFrames = 200 + 4 * (int)text.size(); // Long ones stay up long enough to read
}

MenuInput OnlineScene::menuInput() const
{
    MenuInput input;
    for (int player = 0; player < std::max(1, mSession.players); ++player)
    {
        const MenuInput& one = mInputs[player]->getMenuInput();
        input.up = input.up || one.up;
        input.down = input.down || one.down;
        input.left = input.left || one.left;
        input.right = input.right || one.right;
        input.confirm = input.confirm || one.confirm;
        input.back = input.back || one.back;
    }
    return input;
}

bool OnlineScene::startPressed() const
{
    return startPresser() >= 0;
}

int OnlineScene::startPresser() const
{
    for (int player = 0; player < std::max(1, mSession.players); ++player)
    {
        if (mInputs[player]->pressedThisFrame(Button::Start))
        {
            return player;
        }
    }
    return -1;
}

std::vector<CommandRow> OnlineScene::commandRows() const
{
    std::vector<int> mine = mRoom.getMyPlayers();
    int slot = mMenuOwner < (int)mine.size() ? mine[mMenuOwner] : 0;
    const PlayerInput& owner = *mInputs[std::min(mMenuOwner, 1)];
    if (const ArcadeRun* pRun = mRoom.getArcade())
    {
        const Fighter& fighter = pRun->getDirector().getEncounter().getArena().getFighter(slot);
        return buildCommandRows(mArcade.player, fighter.getCommandMoves(), owner.getBindings(), owner.getPadStyle());
    }
    if (const VersusMatch* pMatch = mRoom.getMatch())
    {
        const Fighter& fighter = pMatch->getArena().getFighter(slot);
        return buildCommandRows(mFighter, fighter.getCommandMoves(), owner.getBindings(), owner.getPadStyle());
    }
    return {};
}

std::vector<std::string> OnlineScene::playerNames() const
{
    std::vector<std::string> names;
    std::vector<int> mine = mRoom.getMyPlayers();
    for (int index = 0; index < (int)mRoom.getLobby().players.size(); ++index)
    {
        bool local = std::find(mine.begin(), mine.end(), index) != mine.end();
        names.push_back(local && mine.size() == 1 ? "YOU" : "P" + std::to_string(index + 1));
    }
    return names;
}

void OnlineScene::updateLobby(const MenuInput& input)
{
    watchFirstPlayer();
    updateSecondPlayer();
    if (mAwaitingSecond)
    {
        return;
    }
    if (mRebuild || mBuiltPlayers != (int)mRoom.getLobby().players.size() || mBuiltLocal != mRoom.getLocalCount() ||
        mBuiltArcade != mRoom.getLobby().arcade)
    {
        mRebuild = false;
        buildLobbyMenu();
    }
    syncLobbyChoices();
    if (input.back || IsMouseButtonPressed(MOUSE_BUTTON_RIGHT))
    {
        mMenu.select(mMenu.size() - 1); // Back moves to Leave rather than leaving at once
        mSounds.play("menu_move");
        return;
    }
    mMenu.update(input);
    handleMenuMouse(mMenu, mMenuLayout, mCanvas, mLastMouse, mInputs[0]->getTouch());
    mSounds.playMenu(mMenu);
    applyLobbyChoices();
    if (mBuiltArcade != mRoom.getLobby().arcade)
    {
        buildLobbyMenu(); // Arcade has its own rows
    }
}

void OnlineScene::openMatchMenu()
{
    mMatchMenu = true;
    mMenu.clear();
    mMenuLayout = MenuLayout{};
    mMenuLayout.top = 70.0f;
    mMenuLayout.width = 150.0f;
    mMenu.addAction("Keep playing", [this]() { mMatchMenu = false; });
    mMenu.addAction("Command list", [this]() { mCommands.open(); });
    mMenu.addAction("Leave the lobby", [this]() { mPending = [this]() { leaveRoom(); }; });
    mSounds.play("pause");
}

void OnlineScene::updateMatch(const MenuInput& input)
{
    if (mMatchMenu && mCommands.isOpen())
    {
        if (startPressed() && !input.back)
        {
            mCommands.close();
            mMatchMenu = false;
            return;
        }
        if (!mCommands.update(commandRows(), input, mInputs[0]->getTouch(), mCanvas))
        {
            mSounds.play("menu_back");
        }
        return;
    }
    if (mMatchMenu)
    {
        if (startPressed() || input.back || IsMouseButtonPressed(MOUSE_BUTTON_RIGHT))
        {
            mMatchMenu = false;
            mSounds.play("menu_back");
            return;
        }
        mMenu.update(input);
        handleMenuMouse(mMenu, mMenuLayout, mCanvas, mLastMouse, mInputs[0]->getTouch());
        mSounds.playMenu(mMenu);
        return;
    }
    int presser = startPresser();
    if (presser >= 0)
    {
        mMenuOwner = presser;
        mCommands.close();
        openMatchMenu(); // The match carries on underneath: nobody can pause an online match
    }
}

void OnlineScene::stepArcade()
{
    using ArcadePhase = StageDirector::Phase;
    ArcadePhase phase = mRoom.getArcade()->getDirector().getPhase();
    bool inControl = phase == ArcadePhase::Fighting || phase == ArcadePhase::Moving || phase == ArcadePhase::Dueling || phase == ArcadePhase::BossFight;
    int local = (int)mRoom.getMyPlayers().size();
    std::vector<InputFrame> inputs((std::size_t)local);
    for (int index = 0; index < local && index < 2; ++index)
    {
        mInputs[index]->sampleTick();
        if (inControl)
        {
            mInputs[index]->markFighting();
        }
        if (!mMatchMenu)
        {
            inputs[index] = mInputs[index]->getCurrent(); // Presses outside the fight continue or skip the tally
        }
    }
    mRoom.stepMatch(inputs);
    ArcadeRun* pRun = mRoom.getArcadeForSounds();
    if (pRun == nullptr)
    {
        return;
    }
    mWaitingFrames = mRoom.isWaiting() ? mWaitingFrames + 1 : 0;
    StageDirector& director = pRun->getDirectorForSounds();
    mPopup.tick(director.getEncounter());
    mCues.watch(director);
    mSounds.play(mCues.take());
    mSounds.playMusicFor(musicMoodFor(director));
    if (pRun->isOver())
    {
        ++mResultsShown;
    }
    else
    {
        mResultsShown = 0;
    }
}

void OnlineScene::onFixedUpdate(double)
{
    if (mRoom.getState() == State::Match && mRoom.getArcade() != nullptr)
    {
        ++mMatchTicks;
        stepArcade();
        return;
    }
    if (mRoom.getState() != State::Match || mRoom.getMatch() == nullptr)
    {
        return;
    }
    ++mMatchTicks;
    bool fighting = mRoom.getMatch()->getPhase() == Phase::Fighting;
    int local = (int)mRoom.getMyPlayers().size();
    std::vector<InputFrame> inputs((std::size_t)local);
    for (int index = 0; index < local && index < 2; ++index)
    {
        mInputs[index]->sampleTick();
        if (fighting && !mMatchMenu)
        {
            mInputs[index]->markFighting();
            inputs[index] = mInputs[index]->getCurrent();
        }
    }
    mRoom.stepMatch(inputs);
    const VersusMatch* pMatch = mRoom.getMatch();
    if (pMatch == nullptr)
    {
        return;
    }
    mWaitingFrames = mRoom.isWaiting() ? mWaitingFrames + 1 : 0;
    mCues.watch(mRoom.getMatchForSounds()->getArena());
    mSounds.play(mCues.take());
    mSounds.playMusicFor(MusicMood::Battle);
    Phase phase = pMatch->getPhase();
    if (phase != mSeenPhase)
    {
        mSeenPhase = phase;
        if (phase == Phase::RoundIntro)
        {
            mSounds.play("round_start");
        }
        else if (phase == Phase::Fighting)
        {
            mSounds.play("fight");
        }
        else if (phase == Phase::RoundOver)
        {
            mSounds.play("ko");
        }
        else if (phase == Phase::MatchOver)
        {
            mSounds.play("victory");
            mResultsShown = 0;
        }
    }
    if (phase == Phase::MatchOver)
    {
        ++mResultsShown;
    }
}

void OnlineScene::onUpdate(double, double)
{
    ++mTick;
    if (mNoticeFrames > 0)
    {
        --mNoticeFrames;
    }
    mRoom.update(GetTime());
    seatLocalPlayers();
    notice(mRoom.takeNotice());

    State state = mRoom.getState();
    if (state != mSeenState)
    {
        if (state == State::Match)
        {
            mMatchMenu = false;
            mMatchTicks = 0;
            mCues.reset();
            mSeenPhase = Phase::RoundIntro;
            mResultsShown = 0;
            if (mRoom.getArcade() != nullptr)
            {
                mPopup.reset(mRoom.getArcade()->getDirector().getEncounter());
            }
            else
            {
                mSounds.play("round_start");
            }
            for (PlayerInput* pInput : mInputs)
            {
                pInput->resetTicks();
            }
        }
        if (state == State::Lobby)
        {
            mRebuild = true;
            mMatchMenu = false;
            mSounds.playMusicFor(MusicMood::Background);
        }
        if (state == State::Failed)
        {
            mSounds.play("menu_back");
        }
        mSeenState = state;
    }

    MenuInput input = menuInput();
    if (!mLoadError.empty())
    {
        if (input.confirm || input.back)
        {
            switchTo("multiplayer", kFade);
        }
        return;
    }
    if (mStage == Stage::Menu)
    {
        if (input.back || IsMouseButtonPressed(MOUSE_BUTTON_RIGHT))
        {
            mSounds.play("menu_back");
            switchTo("multiplayer", kFade);
            return;
        }
        mMenu.update(input);
        handleMenuMouse(mMenu, mMenuLayout, mCanvas, mLastMouse, mInputs[0]->getTouch());
        mSounds.playMenu(mMenu);
    }
    else if (mStage == Stage::Code)
    {
        updateCode(input);
    }
    else if (state == State::Connecting)
    {
        if (input.back || IsMouseButtonPressed(MOUSE_BUTTON_RIGHT) || IsKeyPressed(KEY_ESCAPE))
        {
            mSounds.play("menu_back");
            leaveRoom();
            openCode();
        }
    }
    else if (state == State::Failed)
    {
        if (input.confirm || input.back || IsMouseButtonPressed(MOUSE_BUTTON_LEFT) || mInputs[0]->getTouch().wasTapped())
        {
            mSounds.play("menu_back");
            leaveRoom();
        }
    }
    else if (state == State::Lobby)
    {
        updateLobby(input);
    }
    else if (state == State::Match)
    {
        updateMatch(input);
    }
    else if (state == State::Idle)
    {
        openMenu();
    }

    if (mPending)
    {
        std::function<void()> pending = std::move(mPending);
        mPending = nullptr;
        pending();
    }
}

void OnlineScene::drawCode() const
{
    drawShadowTextCentred("JOIN A LOBBY", 18, kHudHighlight, 20);
    drawShadowTextCentred("Type the code the host gave you", 42, kDimText);
    int boxWidth = 22;
    int left = (PixelCanvas::WIDTH - OnlineHub::CODE_LENGTH * boxWidth) / 2;
    for (int index = 0; index < OnlineHub::CODE_LENGTH; ++index)
    {
        Rectangle box{ (float)(left + index * boxWidth), 54.0f, (float)boxWidth - 4, 16.0f };
        drawPanel(box);
        if (index < (int)mCode.size())
        {
            drawShadowText(std::string(1, mCode[index]), (int)box.x + 6, (int)box.y + 4, kHudText);
        }
        else if (index == (int)mCode.size() && (mTick / 20) % 2 == 0)
        {
            DrawRectangle((int)box.x + 5, (int)box.y + 12, 8, 1, kHudHighlight);
        }
    }
    for (int cell = 0; cell < kCodeCells + kCodeButtons; ++cell)
    {
        Rectangle rect = codeCellRect(cell);
        bool selected = cell == mCodeCursor;
        DrawRectangleRec(rect, Fade(selected ? kHudHighlight : Color{ 18, 12, 36, 255 }, selected ? 0.35f : 0.85f));
        DrawRectangleLinesEx(rect, 1.0f, selected ? kHudHighlight : kPanelEdge);
        std::string label = cell < kCodeCells ? std::string(1, net::Rendezvous::CODE_LETTERS[cell]) : codeButtonName(cell - kCodeCells);
        bool enabled = cell != kCodeCells + 1 || (int)mCode.size() == OnlineHub::CODE_LENGTH;
        int width = MeasureText(label.c_str(), 10);
        drawShadowText(label, (int)(rect.x + (rect.width - width) / 2), (int)rect.y + 3, enabled ? kHudText : kDimText);
    }
    drawShadowTextCentred("Codes never use 0, O, 1 or I", PixelCanvas::HEIGHT - 14, kDimText);
}

void OnlineScene::drawConnecting() const
{
    drawShadowTextCentred("JOINING " + mRoom.getCode(), 60, kHudHighlight, 20);
    const char* const dots[] = { "", ".", "..", "..." };
    std::string line = mRoom.getHub().isGuestConnected() ? "Connected. Waiting to be let in" : "Looking for the lobby";
    drawShadowTextCentred(line + dots[(mTick / 20) % 4], 96, kHudText);
    if (mRoom.getHub().getRelayCount() > 0)
    {
        std::string relays = "Relays reached: " + std::to_string(mRoom.getHub().getRelaysUp()) + " of " + std::to_string(mRoom.getHub().getRelayCount());
        drawShadowTextCentred(relays, 112, kDimText);
    }
    drawShadowTextCentred("Back to cancel", PixelCanvas::HEIGHT - 14, kDimText);
}

void OnlineScene::drawFailed() const
{
    drawShadowTextCentred(mRoom.wasConnected() ? "CONNECTION LOST" : "COULDN'T CONNECT", 60, kHudWarning, 20);
    drawShadowTextWrapped(mRoom.getFailure(), 40, 96, PixelCanvas::WIDTH - 80, kHudText);
    drawShadowTextCentred("Press any button", PixelCanvas::HEIGHT - 14, kDimText);
}

void OnlineScene::drawLobby() const
{
    const Lobby& lobby = mRoom.getLobby();
    drawPanel(Rectangle{ 8.0f, 24.0f, 186.0f, 152.0f });
    drawShadowText("LOBBY", 16, 8, kHudHighlight, 10);
    drawShadowText("CODE", 16, 32, kDimText);
    drawShadowText(mRoom.getCode(), 50, 28, kHudHighlight, 20);
    std::string lives = std::to_string(lobby.lives) + (lobby.lives == 1 ? " life" : " lives");
    std::string time = lobby.seconds == 0 ? "no time limit" : std::to_string(lobby.seconds) + " seconds";
    if (lobby.arcade)
    {
        drawShadowText("Arcade together, from stage " + std::to_string(lobby.stage + 1), 16, 52, kHudText);
    }
    else
    {
        drawShadowText(std::string(lobby.twoOnTwo ? "2v2" : "1v1") + "   " + lives + "   " + time, 16, 52, kHudText);
    }
    DrawRectangle(14, 65, 174, 1, kPanelEdge);

    std::vector<int> mine = mRoom.getMyPlayers();
    for (int index = 0; index < (int)lobby.players.size(); ++index)
    {
        const LobbyPlayer& player = lobby.players[index];
        int y = 72 + index * 18;
        DrawRectangle(16, y, 10, 10, playerColor(index));
        drawShadowText("P" + std::to_string(index + 1), 30, y + 1, kHudText);
        bool local = std::find(mine.begin(), mine.end(), index) != mine.end();
        std::string who = player.device == 0 ? "Host" : "Guest";
        if (local)
        {
            who += mine.size() > 1 && player.local == 1 ? ", your 2nd" : ", you";
        }
        drawShadowText(who, 52, y + 1, local ? kHudHighlight : kDimText);
        if (!lobby.arcade)
        {
            const char* team = player.team == 0 ? "LEFT" : "RIGHT";
            drawShadowText(team, 186 - MeasureText(team, 10), y + 1, player.team == 0 ? kLeftTeam : kRightTeam);
        }
    }
    if (lobby.arcade && (int)lobby.players.size() < Lobby::MAX_ARCADE_PLAYERS)
    {
        drawShadowText("room for one more...", 30, 73 + (int)lobby.players.size() * 18, kDimText);
    }
    for (int index = (int)lobby.players.size(); index < lobby.neededPlayers(); ++index)
    {
        drawShadowText("waiting for a player...", 30, 73 + index * 18, kDimText);
    }

    std::string problem = lobby.startProblem();
    if (!problem.empty())
    {
        drawShadowText(problem, 16, 162, kHudWarning);
    }
    else
    {
        drawShadowText(mRoom.isHost() ? "Ready: pick Start" : "Ready: waiting for the host", 16, 162, kHudText);
    }
    float ping = mRoom.getPingMs();
    if (ping > 0.0f)
    {
        std::string pingText = "Ping " + std::to_string((int)ping) + "ms" + (mRoom.getHub().isRelayed() ? " (relayed)" : "");
        drawShadowText(pingText, PixelCanvas::WIDTH - 8 - MeasureText(pingText.c_str(), 10), 8, kDimText);
    }

    if (mAwaitingSecond)
    {
        drawPanel(Rectangle{ 202.0f, 60.0f, 174.0f, 74.0f });
        drawShadowTextWrapped("Second player: press a button on another controller, or any key to split the keyboard in half.", 210, 66, 160,
                              kHudText);
        drawShadowText("Esc to cancel", 210, 120, kDimText);
    }
    else
    {
        drawMenu(mMenu, mRoom.isHost() ? "HOST" : "GUEST", mMenuLayout, mTick);
    }
    const char* hint = mRoom.isHost() ? "Friends pick Online, then Join, and type the code." : "The host sets the rules and starts the match.";
    drawShadowTextCentred(hint, PixelCanvas::HEIGHT - 14, kDimText);
}

void OnlineScene::drawArcade() const
{
    const StageDirector& director = mRoom.getArcade()->getDirector();
    ArcadeViewOptions options;
    options.ticks = mMatchTicks;
    options.uiTick = mTick;
    options.time = (float)getTime();
    options.advanceLabel = "Attack";
    options.continueHint = "Attack: continue   Throw: give up";
    drawArcadeWorld(director, mPopup, options);
    drawArcadeHud(director, options);
    drawArcadePhase(director, options);
    float ping = mRoom.getPingMs();
    if (ping > 0.0f)
    {
        std::string pingText = std::to_string((int)ping) + "ms" + (mRoom.getHub().isRelayed() ? " relayed" : "");
        drawShadowText(pingText, PixelCanvas::WIDTH - 4 - MeasureText(pingText.c_str(), 10), 4, kDimText);
    }
    if (mWaitingFrames > 20)
    {
        drawShadowTextCentred("Waiting for the host...", 60, kHudWarning);
    }
    if (mRoom.getArcade()->isOver() && mResultsShown > 120)
    {
        drawShadowTextCentred("Back to the lobby in a moment", PixelCanvas::HEIGHT - 26, kHudText);
    }
    if (mMatchMenu && mCommands.isOpen())
    {
        mCommands.draw(mInputs[std::min(mMenuOwner, 1)]->getPadStyle());
    }
    else if (mMatchMenu)
    {
        DrawRectangle(0, 0, PixelCanvas::WIDTH, PixelCanvas::HEIGHT, Fade(Color{ 8, 4, 20, 255 }, 0.5f));
        drawMenu(mMenu, "ONLINE ARCADE", mMenuLayout, mTick);
        drawShadowTextCentred("The run keeps going while this is open", 50, kHudWarning);
    }
}

void OnlineScene::drawMatch() const
{
    if (mRoom.getArcade() != nullptr)
    {
        drawArcade();
        return;
    }
    const VersusMatch* pMatch = mRoom.getMatch();
    if (pMatch == nullptr)
    {
        return;
    }
    std::vector<std::string> names = playerNames();
    drawVersusWorld(*pMatch, (int)mMatchTicks, names);
    drawVersusHud(*pMatch, (int)mMatchTicks, names);
    drawVersusText(*pMatch, names);
    float ping = mRoom.getPingMs();
    if (ping > 0.0f)
    {
        std::string pingText = std::to_string((int)ping) + "ms" + (mRoom.getHub().isRelayed() ? " relayed" : "");
        drawShadowText(pingText, PixelCanvas::WIDTH - 4 - MeasureText(pingText.c_str(), 10), PixelCanvas::HEIGHT - 12, kDimText);
    }
    if (mWaitingFrames > 20)
    {
        drawShadowTextCentred("Waiting for the host...", 60, kHudWarning);
    }
    if (pMatch->getPhase() == Phase::MatchOver && mResultsShown > 120)
    {
        drawShadowTextCentred("Back to the lobby in a moment", PixelCanvas::HEIGHT - 26, kHudText);
    }
    if (mMatchMenu && mCommands.isOpen())
    {
        mCommands.draw(mInputs[std::min(mMenuOwner, 1)]->getPadStyle());
    }
    else if (mMatchMenu)
    {
        DrawRectangle(0, 0, PixelCanvas::WIDTH, PixelCanvas::HEIGHT, Fade(Color{ 8, 4, 20, 255 }, 0.5f));
        drawMenu(mMenu, "ONLINE MATCH", mMenuLayout, mTick);
        drawShadowTextCentred("The match keeps going while this is open", 50, kHudWarning);
    }
}

void OnlineScene::onRenderOffscreen()
{
    mCanvas.begin();
    State state = mRoom.getState();
    if (state == State::Match)
    {
        drawMatch();
    }
    else
    {
        LakeBackdrop::draw(0.0f, (float)getTime());
        DrawRectangle(0, 0, PixelCanvas::WIDTH, PixelCanvas::HEIGHT, Fade(Color{ 8, 4, 20, 255 }, 0.5f));
        if (!mLoadError.empty())
        {
            drawShadowText("Couldn't load Lampsilis:", 8, 8, kHudWarning);
            drawShadowTextWrapped(mLoadError, 8, 22, PixelCanvas::WIDTH - 16, kHudWarning);
        }
        else if (mStage == Stage::Menu)
        {
            drawShadowTextCentred("ONLINE", 40, kHudHighlight, 20);
            drawMenu(mMenu, "PLAY ONLINE", mMenuLayout, mTick);
            drawShadowTextCentred("Host to get a code to share, or join with a friend's code.", PixelCanvas::HEIGHT - 14, kDimText);
        }
        else if (mStage == Stage::Code)
        {
            drawCode();
        }
        else if (state == State::Connecting)
        {
            drawConnecting();
        }
        else if (state == State::Failed)
        {
            drawFailed();
        }
        else if (state == State::Lobby)
        {
            drawLobby();
        }
    }
    if (mNoticeFrames > 0 && !mNotice.empty())
    {
        int textWidth = std::min(MeasureText(mNotice.c_str(), 10), kNoticeWidth);
        int lines = wrappedLines(mNotice, kNoticeWidth);
        float height = 4.0f + 12.0f * (float)lines;
        Rectangle box{ (float)(PixelCanvas::WIDTH - textWidth - 16) / 2, 198.0f - height, (float)textWidth + 16, height };
        drawPanel(box);
        drawShadowTextWrapped(mNotice, (int)box.x + 8, (int)box.y + 3, kNoticeWidth, kHudHighlight);
    }
    mCanvas.end();
}

void OnlineScene::onDraw2D()
{
    mCanvas.present();
}

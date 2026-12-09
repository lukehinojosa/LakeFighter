#include "MultiplayerScene.h"

#include <algorithm>
#include <string>

#include <raylib.h>

#include <core/Config.h>
#include <engine/SceneManager.h>

#include "../ui/FighterView.h"
#include "../ui/Hud.h"
#include "../ui/LakeBackdrop.h"

namespace
{
    const engine::SceneTransition kFade = engine::SceneTransition::fade(0.6f);
    const FighterLook kEmptyLook{ Color{ 44, 40, 64, 255 }, Color{ 30, 26, 46, 255 }, false };
    const Color kDimText{ 190, 180, 210, 255 };
    const int kGamepads = 4;

    std::string deviceName(const InputDevice& device, bool brief)
    {
        switch (device.kind)
        {
        case InputDevice::Kind::Keyboard:
            return "Keyboard";
        case InputDevice::Kind::KeyboardLeft:
            return brief ? "Keys, left" : "Keyboard, left";
        case InputDevice::Kind::KeyboardRight:
            return brief ? "Keys, right" : "Keyboard, right";
        case InputDevice::Kind::Gamepad:
            return TextFormat(brief ? "Pad %d" : "Controller %d", device.gamepad + 1);
        case InputDevice::Kind::Touch:
            return brief ? "Touch" : "Touch screen";
        default:
            return "";
        }
    }

    // A few words on what to press, for a keyboard half
    std::string deviceKeys(const InputDevice& device)
    {
        if (device.kind == InputDevice::Kind::KeyboardLeft)
        {
            return "WASD   R T Y / F G H";
        }
        if (device.kind == InputDevice::Kind::KeyboardRight)
        {
            return "Arrows   I O P / K L ;";
        }
        return "";
    }

    // The short chip a cursor shows on the box it is on
    std::string cursorLabel(const InputDevice& device)
    {
        return device.kind == InputDevice::Kind::Gamepad ? TextFormat("C%d", device.gamepad + 1) : "KB";
    }

    bool sameDevice(const InputDevice& a, const InputDevice& b)
    {
        return a == b || (a.isKeyboard() && b.isKeyboard());
    }
}

void MultiplayerScene::onLoad()
{
    mLoaded = loadCharacterFile(core::Config::findFile("characters/lampsilis.yaml"), mPlayerData).empty();
    if (mLoaded)
    {
        for (int seat = 0; seat < MAX_SEATS; ++seat)
        {
            mModels[seat] = std::make_unique<Fighter>(mPlayerData, 0.0f, 1);
        }
    }
}

void MultiplayerScene::onEnter()
{
    mSession.players = 1;
    mInputs[0]->setDevice(InputDevice{});
    mLeaving = false;
    mLastMouse = GetMousePosition();
    mStickX = {};
    std::string where = getParameter<std::string>("");
    if (where == "seats2" || where == "seats4")
    {
        openSeats(where == "seats4" ? 4 : 2);
    }
    else
    {
        openChoose();
    }
}

void MultiplayerScene::openChoose()
{
    mStage = Stage::Choose;
    mMenu.clear();
    mMenuLayout = MenuLayout{};
    mMenuLayout.top = 80.0f;
    mMenuLayout.width = 112.0f;
    mMenu.addAction("Local", [this]() { mPending = [this]() { openCount(); }; });
    mMenu.addAction("Online", [this]() {
        if (!mLeaving)
        {
            mLeaving = true;
            switchTo("online", kFade);
        }
    });
    mMenu.addAction("Back", [this]() {
        if (!mLeaving)
        {
            mLeaving = true;
            switchTo("title", kFade);
        }
    });
}

void MultiplayerScene::openCount()
{
    mStage = Stage::Count;
    mMenu.clear();
    mMenuLayout = MenuLayout{};
    mMenuLayout.top = 80.0f;
    mMenuLayout.width = 112.0f;
    mMenu.addAction("2 players", [this]() { mPending = [this]() { openSeats(2); }; });
    mMenu.addAction("4 players", [this]() { mPending = [this]() { openSeats(4); }; });
    mMenu.addAction("Back", [this]() { mPending = [this]() { openChoose(); }; });
}

void MultiplayerScene::openSeats(int count)
{
    mStage = Stage::Seats;
    mSeatCount = count;
    mSeats = {};
    mCursors.clear();
    mMenu.clear();
    for (int seat = 0; seat < MAX_SEATS && mModels[seat]; ++seat)
    {
        bool left = count == 2 ? seat == 0 : seat < 2;
        mModels[seat]->reset(0.0f, left ? 1 : -1);
    }
}

Rectangle MultiplayerScene::seatBox(int seat) const
{
    if (mSeatCount == 2)
    {
        return Rectangle{ seat == 0 ? 36.0f : 208.0f, 28.0f, 140.0f, 104.0f };
    }
    const float xs[MAX_SEATS] = { 12.0f, 102.0f, 198.0f, 288.0f };
    return Rectangle{ xs[seat], 32.0f, 84.0f, 100.0f };
}

int MultiplayerScene::seatAt(Vector2 point) const
{
    for (int seat = 0; seat < mSeatCount; ++seat)
    {
        if (CheckCollisionPointRec(point, seatBox(seat)))
        {
            return seat;
        }
    }
    return -1;
}

bool MultiplayerScene::allTaken() const
{
    for (int seat = 0; seat < mSeatCount; ++seat)
    {
        if (!mSeats[seat].taken)
        {
            return false;
        }
    }
    return true;
}

int MultiplayerScene::keyboardSeats() const
{
    int count = 0;
    for (int seat = 0; seat < mSeatCount; ++seat)
    {
        count += mSeats[seat].taken && mSeats[seat].device.isKeyboard() ? 1 : 0;
    }
    return count;
}

int MultiplayerScene::seatHeldBy(const InputDevice& device) const
{
    for (int seat = mSeatCount - 1; seat >= 0; --seat)
    {
        if (mSeats[seat].taken && sameDevice(mSeats[seat].device, device))
        {
            return seat; // The later one, so backing out of a split keyboard frees its second seat first
        }
    }
    return -1;
}

int MultiplayerScene::freeSeat(int from) const
{
    for (int step = 0; step < mSeatCount; ++step)
    {
        int seat = (from + step) % mSeatCount;
        if (!mSeats[seat].taken)
        {
            return seat;
        }
    }
    return from;
}

void MultiplayerScene::splitKeyboard()
{
    bool split = keyboardSeats() > 1;
    bool first = true;
    for (int seat = 0; seat < mSeatCount; ++seat)
    {
        Seat& state = mSeats[seat];
        if (!state.taken || !state.device.isKeyboard())
        {
            continue;
        }
        if (!split)
        {
            state.device.kind = InputDevice::Kind::Keyboard;
        }
        else
        {
            state.device.kind = first ? InputDevice::Kind::KeyboardLeft : InputDevice::Kind::KeyboardRight;
        }
        first = false;
    }
}

MultiplayerScene::DeviceRead MultiplayerScene::readKeyboard() const
{
    DeviceRead read;
    read.left = IsKeyPressed(KEY_LEFT) || IsKeyPressed(KEY_A);
    read.right = IsKeyPressed(KEY_RIGHT) || IsKeyPressed(KEY_D);
    read.up = IsKeyPressed(KEY_UP) || IsKeyPressed(KEY_W);
    read.down = IsKeyPressed(KEY_DOWN) || IsKeyPressed(KEY_S);
    read.confirm = IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_KP_ENTER) || IsKeyPressed(KEY_SPACE) || IsKeyPressed(KEY_F) || IsKeyPressed(KEY_K);
    read.back = IsKeyPressed(KEY_ESCAPE) || IsKeyPressed(KEY_BACKSPACE);
    return read;
}

MultiplayerScene::DeviceRead MultiplayerScene::readGamepad(int gamepad)
{
    DeviceRead read;
    const engine::InputSystem& system = mInputs[0]->getSystem();
    if (!system.isGamepadConnected(gamepad))
    {
        return read;
    }
    float stick = system.getStick(gamepad, false, 0.5f).x;
    float before = mStickX[gamepad];
    mStickX[gamepad] = stick;
    read.left = system.isGamepadButtonPressed(gamepad, GAMEPAD_BUTTON_LEFT_FACE_LEFT) || (stick < -0.5f && before >= -0.5f);
    read.right = system.isGamepadButtonPressed(gamepad, GAMEPAD_BUTTON_LEFT_FACE_RIGHT) || (stick > 0.5f && before <= 0.5f);
    read.up = system.isGamepadButtonPressed(gamepad, GAMEPAD_BUTTON_LEFT_FACE_UP);
    read.down = system.isGamepadButtonPressed(gamepad, GAMEPAD_BUTTON_LEFT_FACE_DOWN);
    bool nintendo = padStyleFromVendor(system.getGamepadVendor(gamepad), GetGamepadName(gamepad)) == PadStyle::Nintendo;
    int confirm = nintendo ? GAMEPAD_BUTTON_RIGHT_FACE_RIGHT : GAMEPAD_BUTTON_RIGHT_FACE_DOWN;
    int back = nintendo ? GAMEPAD_BUTTON_RIGHT_FACE_DOWN : GAMEPAD_BUTTON_RIGHT_FACE_RIGHT;
    read.confirm = system.isGamepadButtonPressed(gamepad, confirm) || system.isGamepadButtonPressed(gamepad, GAMEPAD_BUTTON_MIDDLE_RIGHT);
    read.back = system.isGamepadButtonPressed(gamepad, back);
    return read;
}

void MultiplayerScene::take(int seat, InputDevice device)
{
    if (mSeats[seat].taken)
    {
        return;
    }
    if ((device.isKeyboard() && keyboardSeats() >= 2) || (device.kind == InputDevice::Kind::Touch && seatHeldBy(device) >= 0))
    {
        return; // A keyboard splits in two at most, and a touch screen is one player
    }
    if (device.isKeyboard())
    {
        device.kind = InputDevice::Kind::Keyboard;
    }
    mSeats[seat] = Seat{ true, device };
    splitKeyboard();
    mSounds.play("menu_select");

    // A device sitting down puts its cursor away, unless it's a keyboard that could still take another seat
    mCursors.erase(std::remove_if(mCursors.begin(), mCursors.end(),
                                  [&](const Cursor& cursor) { return cursor.device == device && !(device.isKeyboard() && keyboardSeats() < 2); }),
                   mCursors.end());
    for (Cursor& cursor : mCursors)
    {
        if (mSeats[cursor.seat].taken)
        {
            cursor.seat = freeSeat(cursor.seat);
        }
    }
    if (allTaken())
    {
        mCursors.clear();
        buildModeMenu();
    }
}

void MultiplayerScene::leave(int seat)
{
    mSeats[seat].taken = false;
    splitKeyboard();
    mMenu.clear();
    mSounds.play("menu_back");
}

void MultiplayerScene::handleDevice(InputDevice device, const DeviceRead& read)
{
    if (!read.any())
    {
        return;
    }
    int held = seatHeldBy(device);
    auto found = std::find_if(mCursors.begin(), mCursors.end(), [&](const Cursor& cursor) { return cursor.device == device; });
    if (read.back)
    {
        if (held >= 0)
        {
            leave(held);
            return;
        }
        if (found != mCursors.end())
        {
            mCursors.erase(found);
            return;
        }
        bool empty = std::none_of(mSeats.begin(), mSeats.end(), [](const Seat& seat) { return seat.taken; });
        if (empty && mCursors.empty())
        {
            mSounds.play("menu_back");
            mPending = [this]() { openCount(); };
        }
        return;
    }
    if (allTaken() || (held >= 0 && !(device.isKeyboard() && keyboardSeats() < 2)))
    {
        return;
    }
    if (found == mCursors.end())
    {
        // A new cursor turns up on the first free seat; this press only wakes it
        mCursors.push_back(Cursor{ device, freeSeat(0) });
        mSounds.play("menu_move");
        return;
    }
    if (read.left || read.right)
    {
        found->seat = std::clamp(found->seat + (read.left ? -1 : 1), 0, mSeatCount - 1);
        mSounds.play("menu_move");
    }
    if (read.confirm)
    {
        take(found->seat, device);
    }
}

void MultiplayerScene::buildModeMenu()
{
    mMenu.clear();
    mMenuLayout = MenuLayout{};
    mMenuLayout.top = 152.0f;
    mMenuLayout.width = 120.0f;
    if (mSeatCount == 2)
    {
        mMenu.addAction("1v1", [this]() { start(false); });
        mMenu.addAction("Arcade", [this]() { start(true); });
    }
    else
    {
        mMenu.addAction("2v2", [this]() { start(false); });
    }
}

void MultiplayerScene::start(bool arcade)
{
    if (mLeaving)
    {
        return;
    }
    mLeaving = true;
    mSession.players = mSeatCount;
    for (int seat = 0; seat < MAX_SEATS; ++seat)
    {
        mSession.devices[seat] = seat < mSeatCount ? mSeats[seat].device : InputDevice{ InputDevice::Kind::Gamepad, -1 };
        mInputs[seat]->setDevice(mSession.devices[seat]);
    }
    if (arcade)
    {
        mSession.arcadeStage = 0;
        switchTo("arcade", kFade);
        return;
    }
    VersusSetup setup;
    setup.players = mSeatCount;
    setup.teams = mSeatCount == 2 ? std::array<int, 4>{ 0, 1, 0, 1 } : std::array<int, 4>{ 0, 0, 1, 1 };
    switchTo("versus", std::any(setup), kFade);
}

void MultiplayerScene::onFixedUpdate(double)
{
    for (int seat = 0; seat < mSeatCount; ++seat)
    {
        if (mModels[seat])
        {
            Fighter& model = *mModels[seat];
            model.update(InputFrame{}, OpponentView{ model.getX() + (float)model.getFacing() * 100.0f, false });
        }
    }
}

void MultiplayerScene::onUpdate(double, double)
{
    ++mTick;
    if (mLeaving)
    {
        return;
    }
    if (mStage == Stage::Seats)
    {
        updateSeats();
    }
    else
    {
        const MenuInput& input = mInputs[0]->getMenuInput();
        if (input.back || IsMouseButtonPressed(MOUSE_BUTTON_RIGHT))
        {
            mSounds.play("menu_back");
            if (mStage == Stage::Count)
            {
                openChoose();
            }
            else
            {
                mLeaving = true;
                switchTo("title", kFade);
            }
            return;
        }
        mMenu.update(input);
        handleMenuMouse(mMenu, mMenuLayout, mCanvas, mLastMouse, mInputs[0]->getTouch());
        mSounds.playMenu(mMenu);
    }
    if (mPending)
    {
        std::function<void()> pending = std::move(mPending);
        mPending = nullptr;
        pending();
    }
}

void MultiplayerScene::updateSeats()
{
    std::vector<std::pair<InputDevice, DeviceRead>> reads;
    reads.push_back({ InputDevice{ InputDevice::Kind::Keyboard }, readKeyboard() });
    for (int gamepad = 0; gamepad < kGamepads; ++gamepad)
    {
        reads.push_back({ InputDevice{ InputDevice::Kind::Gamepad, gamepad }, readGamepad(gamepad) });
    }
    const TouchControls& touch = mInputs[0]->getTouch();

    if (allTaken())
    {
        // Any seated player works the mode menu; going back stands them up again
        MenuInput input;
        for (const auto& entry : reads)
        {
            if (seatHeldBy(entry.first) < 0)
            {
                continue;
            }
            input.up = input.up || entry.second.up;
            input.down = input.down || entry.second.down;
            input.confirm = input.confirm || entry.second.confirm;
            if (entry.second.back)
            {
                handleDevice(entry.first, entry.second);
                return;
            }
        }
        input.confirm = input.confirm || mInputs[0]->getMenuInput().confirm;
        mMenu.update(input);
        handleMenuMouse(mMenu, mMenuLayout, mCanvas, mLastMouse, touch);
        mSounds.playMenu(mMenu);
        if (touch.wasTapped() || IsMouseButtonPressed(MOUSE_BUTTON_LEFT))
        {
            Vector2 point = touch.wasTapped() ? mCanvas.toCanvas(Vector2{ touch.getTapX(), touch.getTapY() }) : mCanvas.toCanvas(GetMousePosition());
            int seat = seatAt(point);
            InputDevice by = touch.wasTapped() ? InputDevice{ InputDevice::Kind::Touch } : InputDevice{ InputDevice::Kind::Keyboard };
            if (seat >= 0 && sameDevice(mSeats[seat].device, by))
            {
                leave(seat); // Clicking or tapping your own seat stands you up
            }
        }
        return;
    }

    for (const auto& entry : reads)
    {
        handleDevice(entry.first, entry.second);
        if (mPending)
        {
            return;
        }
    }

    // A click sits the keyboard down, a tap the touch screen; on a seat you hold, either stands you up
    auto pointAt = [this](Vector2 point, InputDevice device) {
        int seat = seatAt(mCanvas.toCanvas(point));
        if (seat < 0)
        {
            return;
        }
        if (mSeats[seat].taken)
        {
            if (sameDevice(mSeats[seat].device, device))
            {
                leave(seat);
            }
            return;
        }
        take(seat, device);
    };
    if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT))
    {
        pointAt(GetMousePosition(), InputDevice{ InputDevice::Kind::Keyboard });
    }
    if (touch.wasTapped())
    {
        pointAt(Vector2{ touch.getTapX(), touch.getTapY() }, InputDevice{ InputDevice::Kind::Touch });
    }
}

void MultiplayerScene::onRenderOffscreen()
{
    mCanvas.begin();
    LakeBackdrop::draw(0.0f, (float)getTime());
    DrawRectangle(0, 0, PixelCanvas::WIDTH, PixelCanvas::HEIGHT, Fade(Color{ 8, 4, 20, 255 }, 0.45f));
    if (mStage == Stage::Choose)
    {
        drawShadowTextCentred("MULTIPLAYER", 40, kHudHighlight, 20);
        drawMenu(mMenu, "PLAY", mMenuLayout, mTick);
        drawShadowTextCentred("Local: everyone on this device.  Online: friends anywhere.", PixelCanvas::HEIGHT - 14, kDimText);
        mCanvas.end();
        return;
    }
    if (mStage == Stage::Count)
    {
        drawShadowTextCentred("LOCAL", 40, kHudHighlight, 20);
        drawMenu(mMenu, "HOW MANY?", mMenuLayout, mTick);
        drawShadowTextCentred("Four players need controllers: one keyboard covers two.", PixelCanvas::HEIGHT - 14, kDimText);
        mCanvas.end();
        return;
    }

    drawShadowTextCentred(mSeatCount == 2 ? "LOCAL: 2 PLAYERS" : "LOCAL: 2 VS 2", 8, kHudHighlight, 10);
    if (mSeatCount == 4)
    {
        drawShadowText("TEAM 1", 12, 20, kHudText);
        drawShadowText("TEAM 2", 372 - MeasureText("TEAM 2", 10), 20, kHudText);
    }
    for (int seat = 0; seat < mSeatCount; ++seat)
    {
        drawSeat(seat);
    }

    if (allTaken())
    {
        drawMenu(mMenu, "PICK A MODE", mMenuLayout, mTick);
        const char* line = mSeatCount == 2 ? "1v1 is first to 3 rounds. Arcade is the run together." : "2v2 is first to 3 rounds, partners side by side.";
        drawShadowTextCentred(line, PixelCanvas::HEIGHT - 14, kHudText);
    }
    else
    {
        drawShadowTextCentred("Click, tap or press a button to join", 150, kHudText);
        drawShadowTextCentred("Left and right to pick a seat, then confirm", 164, kDimText);
        drawShadowTextCentred("One keyboard can take two seats", 178, kDimText);
        drawShadowTextCentred("Back: leave", PixelCanvas::HEIGHT - 14, kDimText);
    }
    mCanvas.end();
}

void MultiplayerScene::drawSeat(int seat) const
{
    Rectangle box = seatBox(seat);
    const Seat& state = mSeats[seat];
    bool brief = mSeatCount > 2;
    Color tint = playerColor(seat);
    drawPanel(box);
    if (state.taken)
    {
        DrawRectangleLinesEx(box, 2.0f, tint);
    }
    std::string label = TextFormat("P%d", seat + 1);
    drawShadowText(label, (int)box.x + 5, (int)box.y + 5, tint, brief ? 10 : 20);

    if (mModels[seat])
    {
        StageView view;
        view.floorY = box.y + box.height - 22.0f;
        view.cameraX = -(box.x + box.width / 2);
        drawFighter(*mModels[seat], view, state.taken ? playerLook(seat) : kEmptyLook, 0.0f);
    }

    int centre = (int)(box.x + box.width / 2);
    int textY = (int)(box.y + box.height) - 16;
    if (state.taken)
    {
        std::string name = deviceName(state.device, brief);
        drawShadowText(name, centre - MeasureText(name.c_str(), 10) / 2, textY, kHudText);
        std::string keys = deviceKeys(state.device);
        if (!keys.empty() && !brief)
        {
            drawShadowText(keys, centre - MeasureText(keys.c_str(), 10) / 2, (int)(box.y + box.height) + 4, kDimText);
        }
    }
    else
    {
        const char* join = (mTick / 30) % 2 == 0 ? (brief ? "Join" : "Press to join") : "";
        drawShadowText(join, centre - MeasureText(join, 10) / 2, textY, kDimText);
    }

    // Cursors resting on this seat, side by side along its top edge
    int count = 0;
    for (const Cursor& cursor : mCursors)
    {
        if (cursor.seat != seat)
        {
            continue;
        }
        std::string chip = cursorLabel(cursor.device);
        int width = MeasureText(chip.c_str(), 10) + 6;
        int x = (int)(box.x + box.width) - 4 - (count + 1) * (width + 3);
        int y = (int)box.y + 5;
        DrawRectangle(x, y, width, 12, Color{ 240, 240, 255, 255 });
        DrawText(chip.c_str(), x + 3, y + 1, 10, Color{ 30, 22, 50, 255 });
        ++count;
    }
}

void MultiplayerScene::onDraw2D()
{
    mCanvas.present();
}

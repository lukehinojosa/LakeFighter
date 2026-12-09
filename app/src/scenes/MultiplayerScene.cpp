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
    const int kGamepads = 4;

    std::string deviceName(const InputDevice& device)
    {
        switch (device.kind)
        {
        case InputDevice::Kind::Keyboard:
            return "Keyboard";
        case InputDevice::Kind::KeyboardLeft:
            return "Keyboard, left";
        case InputDevice::Kind::KeyboardRight:
            return "Keyboard, right";
        case InputDevice::Kind::Gamepad:
            return TextFormat("Controller %d", device.gamepad + 1);
        case InputDevice::Kind::Touch:
            return "Touch screen";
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

    // The short chip a cursor shows under the box it is on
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
        mModels[0] = std::make_unique<Fighter>(mPlayerData, 0.0f, 1);
        mModels[1] = std::make_unique<Fighter>(mPlayerData, 0.0f, -1);
    }
}

void MultiplayerScene::onEnter()
{
    mSession.players = 1;
    mInput.setDevice(InputDevice{});
    mSeats = {};
    mCursors.clear();
    mMenu.clear();
    mLeaving = false;
    mLastMouse = GetMousePosition();
    for (int gamepad = 0; gamepad < kGamepads; ++gamepad)
    {
        mStickX[gamepad] = 0.0f;
    }
}

Rectangle MultiplayerScene::seatBox(int seat) const
{
    return Rectangle{ seat == 0 ? 36.0f : 208.0f, 28.0f, 140.0f, 104.0f };
}

int MultiplayerScene::seatAt(Vector2 point) const
{
    for (int seat = 0; seat < 2; ++seat)
    {
        if (CheckCollisionPointRec(point, seatBox(seat)))
        {
            return seat;
        }
    }
    return -1;
}

int MultiplayerScene::seatHeldBy(const InputDevice& device) const
{
    for (int seat = 0; seat < 2; ++seat)
    {
        if (mSeats[seat].taken && sameDevice(mSeats[seat].device, device))
        {
            return seat;
        }
    }
    return -1;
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
    const engine::InputSystem& system = mInput.getSystem();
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
    int other = 1 - seat;
    if (device.isKeyboard() && mSeats[other].taken && mSeats[other].device.isKeyboard())
    {
        // One keyboard for both: it splits down the middle, the left half for P1
        mSeats[other].device.kind = other == 0 ? InputDevice::Kind::KeyboardLeft : InputDevice::Kind::KeyboardRight;
        device.kind = seat == 0 ? InputDevice::Kind::KeyboardLeft : InputDevice::Kind::KeyboardRight;
    }
    else if (device.isKeyboard())
    {
        device.kind = InputDevice::Kind::Keyboard;
    }
    mSeats[seat] = Seat{ true, device };
    mSounds.play("menu_select");

    // A device sitting down puts its cursor away, except the keyboard, which may still take the other seat
    mCursors.erase(std::remove_if(mCursors.begin(), mCursors.end(),
                                  [&](const Cursor& cursor) { return cursor.device == device && !device.isKeyboard(); }),
                   mCursors.end());
    for (Cursor& cursor : mCursors)
    {
        if (cursor.seat == seat)
        {
            cursor.seat = other;
        }
    }
    if (bothTaken())
    {
        mCursors.clear();
        buildModeMenu();
    }
}

void MultiplayerScene::leave(int seat)
{
    mSeats[seat].taken = false;
    Seat& other = mSeats[1 - seat];
    if (other.taken && other.device.isKeyboard())
    {
        other.device.kind = InputDevice::Kind::Keyboard; // The keyboard is whole again
    }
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
    if (read.back)
    {
        if (held >= 0)
        {
            leave(device.isKeyboard() && mSeats[1].taken && mSeats[1].device.isKeyboard() ? 1 : held);
            return;
        }
        auto found = std::find_if(mCursors.begin(), mCursors.end(), [&](const Cursor& cursor) { return cursor.device == device; });
        if (found != mCursors.end())
        {
            mCursors.erase(found);
            return;
        }
        if (!mSeats[0].taken && !mSeats[1].taken && !mLeaving)
        {
            mLeaving = true;
            mSounds.play("menu_back");
            switchTo("title", kFade);
        }
        return;
    }
    if (bothTaken() || (held >= 0 && !device.isKeyboard()))
    {
        return;
    }

    auto found = std::find_if(mCursors.begin(), mCursors.end(), [&](const Cursor& cursor) { return cursor.device == device; });
    if (found == mCursors.end())
    {
        // A new cursor turns up on the first free seat; this press only wakes it
        mCursors.push_back(Cursor{ device, mSeats[0].taken ? 1 : 0 });
        mSounds.play("menu_move");
        return;
    }
    if (read.left || read.right)
    {
        found->seat = read.left ? 0 : 1;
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
    mMenu.addAction("1v1", [this]() { start(false); });
    mMenu.addAction("Arcade", [this]() { start(true); });
}

void MultiplayerScene::start(bool arcade)
{
    if (mLeaving)
    {
        return;
    }
    mLeaving = true;
    mSession.players = 2;
    mSession.devices = { mSeats[0].device, mSeats[1].device };
    mInput.setDevice(mSeats[0].device);
    mSecondInput.setDevice(mSeats[1].device);
    if (arcade)
    {
        mSession.arcadeStage = 0;
        switchTo("arcade", kFade);
    }
    else
    {
        switchTo("versus", kFade);
    }
}

void MultiplayerScene::onFixedUpdate(double)
{
    for (int seat = 0; seat < 2; ++seat)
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
    std::vector<std::pair<InputDevice, DeviceRead>> reads;
    reads.push_back({ InputDevice{ InputDevice::Kind::Keyboard }, readKeyboard() });
    for (int gamepad = 0; gamepad < kGamepads; ++gamepad)
    {
        reads.push_back({ InputDevice{ InputDevice::Kind::Gamepad, gamepad }, readGamepad(gamepad) });
    }

    if (bothTaken())
    {
        // Either player works the mode menu; going back stands them up again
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
        input.confirm = input.confirm || mInput.getMenuInput().confirm;
        mMenu.update(input);
        handleMenuMouse(mMenu, mMenuLayout, mCanvas, mLastMouse, mInput.getTouch());
        mSounds.playMenu(mMenu);
        if (mInput.getTouch().wasTapped() || IsMouseButtonPressed(MOUSE_BUTTON_LEFT))
        {
            const TouchControls& touch = mInput.getTouch();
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
        if (mLeaving)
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
        if (device.kind == InputDevice::Kind::Touch && seatHeldBy(device) >= 0)
        {
            return; // One touch screen, one player
        }
        take(seat, device);
    };
    if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT))
    {
        pointAt(GetMousePosition(), InputDevice{ InputDevice::Kind::Keyboard });
    }
    const TouchControls& touch = mInput.getTouch();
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
    drawShadowTextCentred("MULTIPLAYER", 8, kHudHighlight, 10);
    for (int seat = 0; seat < 2; ++seat)
    {
        drawSeat(seat);
    }

    if (bothTaken())
    {
        drawMenu(mMenu, "PICK A MODE", mMenuLayout, mTick);
        drawShadowTextCentred("1v1 is first to 3 rounds. Arcade is the run together.", PixelCanvas::HEIGHT - 14, kHudText);
    }
    else
    {
        drawShadowTextCentred("Click, tap or press a button to join", 150, kHudText);
        drawShadowTextCentred("Left and right to pick a side, then confirm", 164, Color{ 190, 180, 210, 255 });
        drawShadowTextCentred("One keyboard can take both sides", 178, Color{ 190, 180, 210, 255 });
        drawShadowTextCentred("Back: leave", PixelCanvas::HEIGHT - 14, Color{ 190, 180, 210, 255 });
    }
    mCanvas.end();
}

void MultiplayerScene::drawSeat(int seat) const
{
    Rectangle box = seatBox(seat);
    const Seat& state = mSeats[seat];
    Color tint = playerColor(seat);
    drawPanel(box);
    if (state.taken)
    {
        DrawRectangleLinesEx(box, 2.0f, tint);
    }
    const char* label = seat == 0 ? "P1" : "P2";
    drawShadowText(label, (int)box.x + 6, (int)box.y + 5, tint, 20);

    if (mModels[seat])
    {
        StageView view;
        view.floorY = box.y + box.height - 22.0f;
        view.cameraX = -(box.x + box.width / 2);
        drawFighter(*mModels[seat], view, state.taken ? playerLook(seat) : kEmptyLook, 0.0f);
    }

    int textY = (int)(box.y + box.height) - 16;
    if (state.taken)
    {
        std::string name = deviceName(state.device);
        drawShadowText(name, (int)(box.x + box.width / 2) - MeasureText(name.c_str(), 10) / 2, textY, kHudText);
        std::string keys = deviceKeys(state.device);
        if (!keys.empty())
        {
            drawShadowText(keys, (int)(box.x + box.width / 2) - MeasureText(keys.c_str(), 10) / 2, (int)(box.y + box.height) + 4,
                           Color{ 190, 180, 210, 255 });
        }
    }
    else
    {
        const char* join = (mTick / 30) % 2 == 0 ? "Press to join" : "";
        drawShadowText(join, (int)(box.x + box.width / 2) - MeasureText(join, 10) / 2, textY, Color{ 190, 180, 210, 255 });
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
        int x = (int)(box.x + box.width) - 6 - (count + 1) * (width + 3);
        int y = (int)box.y + 6;
        DrawRectangle(x, y, width, 12, Color{ 240, 240, 255, 255 });
        DrawText(chip.c_str(), x + 3, y + 1, 10, Color{ 30, 22, 50, 255 });
        ++count;
    }
}

void MultiplayerScene::onDraw2D()
{
    mCanvas.present();
}

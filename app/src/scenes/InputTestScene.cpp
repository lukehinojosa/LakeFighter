#include "InputTestScene.h"

#include <algorithm>
#include <cmath>
#include <string>

#include <raylib.h>

#include <engine/SceneManager.h>

#include "../input/Bindings.h"
#include "../ui/FighterView.h"
#include "../ui/Hud.h"
#include "../ui/MenuView.h"

namespace
{
    const engine::SceneTransition kFade = engine::SceneTransition::fade(0.4f);
    const Color kBackground{ 14, 10, 26, 255 };
    const Color kDimText{ 150, 140, 175, 255 };
    const Color kRing{ 110, 96, 140, 255 };
    const Color kOff{ 60, 52, 84, 255 };
    const int kRowTop = 22;
    const int kRowHeight = 47;
    const Rectangle kLeaveButton{ 318.0f, 4.0f, 60.0f, 13.0f };
    const Button kButtonOrder[] = { Button::LS, Button::MS, Button::HS, Button::Throw, Button::LF, Button::MF, Button::HF, Button::Start };

    // What a game button is bound to on this device, such as "U" or "X", for its label
    std::string boundTo(const PlayerInput& input, Button button)
    {
        const Bindings& bindings = input.getBindings();
        int index = (int)button;
        if (input.getDevice().kind == InputDevice::Kind::Gamepad)
        {
            const std::vector<int>& pad = bindings.padButtons[index];
            PadStyle style = input.getPadStyle() == PadStyle::Keyboard ? PadStyle::Xbox : input.getPadStyle();
            return pad.empty() ? "-" : padButtonLabel(pad.front(), style);
        }
        if (input.getPadStyle() == PadStyle::Touch)
        {
            return "touch";
        }
        const std::vector<int>& keys = bindings.keys[index];
        return keys.empty() ? "-" : keyLabel(keys.front());
    }

    // A little mussel in the player's colour, like the portraits on a character select
    void drawMussel(int x, int y, Color color, bool lit)
    {
        Color shell = lit ? color : Color{ (unsigned char)(color.r / 2), (unsigned char)(color.g / 2), (unsigned char)(color.b / 2), 255 };
        DrawEllipse(x, y, 9.0f, 14.0f, shell);
        DrawEllipseLines(x, y, 9.0f, 14.0f, Fade(BLACK, 0.5f));
        DrawLine(x - 4, y - 9, x + 3, y + 10, Fade(BLACK, 0.35f));
        DrawCircle(x + 3, y - 4, 2.5f, RAYWHITE);
        DrawCircle(x + 4, y - 4, 1.2f, BLACK);
    }
}

void InputTestScene::onEnter()
{
    mLeaving = false;
    mHeld = 0.0f;
    mLitFrames.fill(0);
    seatDevices();
    for (PlayerInput* pInput : mInputs)
    {
        pInput->resetTicks();
    }
}

void InputTestScene::onExit()
{
    mSession.players = 1;
    mSession.devices[0] = InputDevice{ InputDevice::Kind::Any };
    mInputs[0]->setDevice(mSession.devices[0]);
}

InputDevice InputTestScene::deviceFor(int row) const
{
    if (row > 0)
    {
        return InputDevice{ InputDevice::Kind::Gamepad, row - 1 };
    }
    // With no controllers, the first row reads the touch screen too, for phones and tablets
    bool anyPad = false;
    for (int gamepad = 0; gamepad < ROWS - 1; ++gamepad)
    {
        anyPad = anyPad || mInputs[0]->getSystem().isGamepadConnected(gamepad);
    }
    return anyPad ? InputDevice{ InputDevice::Kind::Keyboard } : InputDevice{ InputDevice::Kind::Any };
}

bool InputTestScene::isConnected(int row) const
{
    return row == 0 || mInputs[0]->getSystem().isGamepadConnected(row - 1);
}

void InputTestScene::seatDevices()
{
    mSession.players = ROWS; // Keeps the game from unseating the extra inputs while this screen uses them
    for (int row = 0; row < ROWS; ++row)
    {
        InputDevice device = deviceFor(row);
        mSession.devices[row] = device;
        if (mInputs[row]->getDevice() != device)
        {
            mInputs[row]->setDevice(device);
        }
    }
}

void InputTestScene::leave()
{
    if (mLeaving)
    {
        return;
    }
    mLeaving = true;
    mSounds.play("menu_back");
    switchTo("settings", kFade);
}

void InputTestScene::onFixedUpdate(double)
{
    for (int row = 0; row < ROWS; ++row)
    {
        mInputs[row]->sampleTick();
        const InputFrame& current = mInputs[row]->getCurrent();
        if (current.held != 0 || current.direction != 5)
        {
            mLitFrames[row] = 12;
        }
        else if (mLitFrames[row] > 0)
        {
            --mLitFrames[row];
        }
    }
}

void InputTestScene::onUpdate(double frameDt, double)
{
    if (mLeaving)
    {
        return;
    }
    seatDevices();
    bool holding = IsKeyDown(KEY_ESCAPE);
    for (int row = 0; row < ROWS; ++row)
    {
        holding = holding || (isConnected(row) && mInputs[row]->getCurrent().isHeld(Button::Start));
    }
    mHeld = holding ? mHeld + (float)frameDt : 0.0f;
    if (mHeld >= HOLD_TO_LEAVE)
    {
        leave();
        return;
    }
    const TouchControls& touch = mInputs[0]->getTouch();
    if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT) || touch.wasTapped())
    {
        Vector2 point = mCanvas.toCanvas(touch.wasTapped() ? Vector2{ touch.getTapX(), touch.getTapY() } : GetMousePosition());
        if (CheckCollisionPointRec(point, kLeaveButton))
        {
            leave();
        }
    }
}

void InputTestScene::drawRow(int row) const
{
    const PlayerInput& input = *mInputs[row];
    bool connected = isConnected(row);
    int top = kRowTop + row * kRowHeight;
    Color color = playerColor(row);
    DrawRectangle(6, top, PixelCanvas::WIDTH - 12, kRowHeight - 4, Fade(Color{ 30, 22, 52, 255 }, connected ? 0.9f : 0.5f));
    DrawRectangleLines(6, top, PixelCanvas::WIDTH - 12, kRowHeight - 4, mLitFrames[row] > 0 ? color : Color{ 60, 50, 90, 255 });

    DrawRectangleLines(10, top + 4, 30, kRowHeight - 12, connected ? color : kOff);
    drawMussel(25, top + 21, color, connected);

    std::string name;
    if (row == 0)
    {
        name = input.getDevice().kind == InputDevice::Kind::Any ? "Keyboard / touch" : "Keyboard";
    }
    else
    {
        const char* pPad = connected ? GetGamepadName(row - 1) : nullptr;
        name = "Controller " + std::to_string(row) + (pPad != nullptr && pPad[0] != '\0' ? std::string(": ") + pPad : "");
    }
    if (name.size() > 44)
    {
        name = name.substr(0, 42) + "..";
    }
    drawShadowText(name, 46, top + 3, connected ? kHudText : kDimText);
    if (!connected)
    {
        drawShadowText("Not connected", 46, top + 20, kDimText);
        return;
    }

    // The stick: a ring with a marker for each direction, and a dot where the input points
    const InputFrame& current = input.getCurrent();
    int centerX = 62;
    int centerY = top + 29;
    float radius = 9.0f;
    DrawCircleLines(centerX, centerY, radius, kRing);
    int heldX = (current.direction - 1) % 3 - 1;
    int heldY = 1 - (current.direction - 1) / 3;
    const int markers[4][2] = { { 0, -1 }, { 1, 0 }, { 0, 1 }, { -1, 0 } };
    for (const auto& marker : markers)
    {
        bool held = (marker[0] != 0 && marker[0] == heldX) || (marker[1] != 0 && marker[1] == heldY);
        DrawCircle(centerX + marker[0] * 12, centerY + marker[1] * 12, 2.0f, held ? color : kOff);
    }
    float dotX = 0.0f;
    float dotY = 0.0f;
    if (input.isCurrentFromStick())
    {
        Vector2 stick = input.getCurrentStick();
        dotX = std::clamp(stick.x, -1.0f, 1.0f);
        dotY = std::clamp(stick.y, -1.0f, 1.0f);
    }
    else if (current.direction != 5)
    {
        dotX = (float)heldX;
        dotY = (float)heldY;
        float length = std::sqrt(dotX * dotX + dotY * dotY);
        dotX /= length;
        dotY /= length;
    }
    DrawCircle(centerX + (int)std::lround(dotX * (radius - 3)), centerY + (int)std::lround(dotY * (radius - 3)), 3.0f, current.direction != 5 ? color : kRing);

    // The buttons, two rows of four, each lit while held
    for (int slot = 0; slot < 8; ++slot)
    {
        Button button = kButtonOrder[slot];
        int x = 84 + (slot % 4) * 62;
        int y = top + 17 + (slot / 4) * 13;
        bool held = current.isHeld(button);
        DrawCircleLines(x + 4, y + 4, 4.0f, held ? color : kRing);
        if (held)
        {
            DrawCircle(x + 4, y + 4, 3.0f, color);
        }
        std::string label = std::string(buttonLabel(button)) + " (" + boundTo(input, button) + ")";
        drawLabel(label, x + 11, y, held ? kHudText : kDimText);
    }
}

void InputTestScene::onRenderOffscreen()
{
    mCanvas.begin();
    ClearBackground(kBackground);
    drawShadowText("INPUT TEST", 8, 6, kHudHighlight);
    const char* hint = "Hold Start or Esc to leave";
    int hintX = (int)kLeaveButton.x - 8 - MeasureText(hint, 10);
    drawShadowText(hint, hintX, 6, kDimText);
    if (mHeld > 0.0f)
    {
        float fill = std::min(1.0f, mHeld / HOLD_TO_LEAVE);
        DrawRectangle(hintX, 17, (int)(MeasureText(hint, 10) * fill), 2, kHudHighlight);
    }
    DrawRectangleRec(kLeaveButton, Fade(Color{ 30, 22, 52, 255 }, 0.9f));
    DrawRectangleLinesEx(kLeaveButton, 1.0f, kRing);
    drawShadowText("Leave", (int)kLeaveButton.x + 16, (int)kLeaveButton.y + 2, kHudText);
    for (int row = 0; row < ROWS; ++row)
    {
        drawRow(row);
    }
    mCanvas.end();
}

void InputTestScene::onDraw2D()
{
    mCanvas.present();
}

#include "ControllerTestScene.h"

#include <algorithm>
#include <cmath>
#include <vector>

#include <engine/SceneManager.h>

#include "../ui/MenuView.h"

namespace
{
    const Color kText{ 255, 240, 214, 255 };
    const Color kDim{ 170, 160, 190, 255 };
    const Color kHighlight{ 255, 200, 90, 255 };
    const Color kShadow{ 20, 14, 34, 255 };

    void text(const std::string& line, int x, int y, Color color)
    {
        DrawText(line.c_str(), x + 1, y + 1, 10, kShadow);
        DrawText(line.c_str(), x, y, 10, color);
    }

    std::string hatText(int hat)
    {
        if (hat == 0)
        {
            return "centre";
        }
        std::string directions;
        const char* const names[4] = { "up", "right", "down", "left" };
        for (int bit = 0; bit < 4; ++bit)
        {
            if ((hat & (1 << bit)) != 0)
            {
                directions += std::string(directions.empty() ? "" : "+") + names[bit];
            }
        }
        return directions;
    }

    // What the game sees after the controller's layout is applied, named for this controller
    std::vector<std::string> mappedButtons(const engine::InputSystem& system, int gamepad, PadStyle style)
    {
        std::vector<std::string> names;
        if (gamepad < 0)
        {
            return names;
        }
        PadStyle labels = style == PadStyle::Keyboard || style == PadStyle::Touch ? PadStyle::Xbox : style;
        for (int button = GAMEPAD_BUTTON_LEFT_FACE_UP; button <= GAMEPAD_BUTTON_RIGHT_THUMB; ++button)
        {
            if (!system.isGamepadButtonDown(gamepad, button))
            {
                continue;
            }
            switch (button)
            {
            case GAMEPAD_BUTTON_LEFT_FACE_UP:
                names.push_back("D-pad up");
                break;
            case GAMEPAD_BUTTON_LEFT_FACE_RIGHT:
                names.push_back("D-pad right");
                break;
            case GAMEPAD_BUTTON_LEFT_FACE_DOWN:
                names.push_back("D-pad down");
                break;
            case GAMEPAD_BUTTON_LEFT_FACE_LEFT:
                names.push_back("D-pad left");
                break;
            case GAMEPAD_BUTTON_MIDDLE:
                names.push_back("Home");
                break;
            default:
                names.push_back(padButtonLabel(button, labels));
                break;
            }
        }
        return names;
    }
}

void ControllerTestScene::onEnter()
{
    mLeaving = false;
    mLoggedGamepad = -2;
    mLastState.clear();
}

void ControllerTestScene::onExit()
{
    if (mLog.is_open())
    {
        mLog.close();
    }
}

void ControllerTestScene::startLog()
{
    int pad = mInput.getGamepad();
    mLoggedGamepad = pad;
    if (!mLog.is_open())
    {
        mLogPath = std::string(GetApplicationDirectory()) + "controller_log.txt";
        mLog.open(mLogPath, std::ios::trunc);
    }
    if (pad < 0)
    {
        mLog << "No controller connected\n";
        mLog.flush();
        return;
    }
    const engine::InputSystem& system = mInput.getSystem();
    const char* const styles[5] = { "Keyboard", "Xbox", "PlayStation", "Switch", "Touch" };
    mLog << "Controller " << pad << ": '" << GetGamepadName(pad) << "'\n"
         << "  id " << system.getGamepadGuid(pad) << ", vendor " << TextFormat("%04X", system.getGamepadVendor(pad))
         << ", layout " << (system.hasGamepadLayout(pad) ? "known" : "missing") << ", labels " << styles[(int)mInput.getPadStyle()] << "\n"
         << "  raw: " << system.getRawButtons(pad).size() << " buttons, " << system.getRawAxes(pad).size() << " axes, "
         << system.getRawHats(pad).size() << " hats\n"
         << "  direct Switch Pro connection: " << (system.getSwitchPro().isOpen() ? "open" : "none") << ", "
         << system.getSwitchPro().getReportCount() << " reports so far\n"
         << "Each line below is a change: raw buttons held (b = button number), hats, axes, then what the game reads.\n\n";
    mLog.flush();
}

std::string ControllerTestScene::describeState() const
{
    int pad = mInput.getGamepad();
    if (pad < 0)
    {
        return "";
    }
    const engine::InputSystem& system = mInput.getSystem();
    std::string line = "raw:";
    std::vector<bool> buttons = system.getRawButtons(pad);
    for (size_t index = 0; index < buttons.size(); ++index)
    {
        if (buttons[index])
        {
            line += TextFormat(" b%d", (int)index);
        }
    }
    std::vector<int> hats = system.getRawHats(pad);
    for (size_t index = 0; index < hats.size(); ++index)
    {
        line += TextFormat(" | hat%d %s", (int)index, hatText(hats[index]).c_str());
    }
    line += " | axes";
    for (float axis : system.getRawAxes(pad))
    {
        line += TextFormat(" %+.1f", std::round(axis * 2.0f) / 2.0f); // Half steps, so a resting stick doesn't flood the log
    }
    if (system.isDirectSwitchPro(pad))
    {
        const engine::SwitchProController& switchPro = system.getSwitchPro();
        const unsigned char* pBytes = switchPro.getButtonBytes();
        line += TextFormat(" | direct report %02X buttons %02X %02X %02X", switchPro.getReportId(), pBytes[0], pBytes[1], pBytes[2]);
    }
    line += " | game:";
    for (const std::string& name : mappedButtons(system, pad, mInput.getPadStyle()))
    {
        line += " " + name;
    }
    return line;
}

void ControllerTestScene::onUpdate(double, double)
{
    if (mInput.getGamepad() != mLoggedGamepad)
    {
        startLog();
    }
    std::string state = describeState();
    if (!state.empty() && state != mLastState && mLog.is_open())
    {
        mLog << TextFormat("%7.2fs  ", GetTime()) << state << "\n";
        mLog.flush();
        mLastState = state;
    }

    // Keys and the mouse always work here, since the controller might not
    bool leave = IsKeyPressed(KEY_ESCAPE) || IsKeyPressed(KEY_BACKSPACE) || IsMouseButtonPressed(MOUSE_BUTTON_RIGHT) || mInput.getMenuInput().back;
    if (leave && !mLeaving)
    {
        mLeaving = true;
        switchTo("settings", engine::SceneTransition::fade(0.4f));
    }
}

void ControllerTestScene::onRenderOffscreen()
{
    mCanvas.begin();
    ClearBackground(Color{ 24, 18, 44, 255 });
    Rectangle panel{ 8.0f, 6.0f, PixelCanvas::WIDTH - 16.0f, PixelCanvas::HEIGHT - 24.0f };
    drawPanel(panel);
    int x = (int)panel.x + 8;
    int y = (int)panel.y + 5;
    text("CONTROLLER TEST", (PixelCanvas::WIDTH - MeasureText("CONTROLLER TEST", 10)) / 2, y, kHighlight);
    y += 15;

    int pad = mInput.getGamepad();
    if (pad < 0)
    {
        text("No controller connected. Plug one in to see what it sends.", x, y, kText);
    }
    else
    {
        const engine::InputSystem& system = mInput.getSystem();
        const char* const styles[5] = { "Keyboard", "Xbox", "PlayStation", "Switch", "Touch" };
        text(TextFormat("%.40s  (%s labels)", GetGamepadName(pad), styles[(int)mInput.getPadStyle()]), x, y, kText);
        y += 12;
        bool layout = system.hasGamepadLayout(pad);
        text(TextFormat("Vendor %04X   layout %s", system.getGamepadVendor(pad), layout ? "known" : "MISSING: buttons can't be read"), x, y,
             layout ? kDim : Color{ 255, 130, 110, 255 });
        const engine::SwitchProController& switchPro = system.getSwitchPro();
        if (switchPro.isOpen())
        {
            bool direct = system.isDirectSwitchPro(pad);
            y += 12;
            text(TextFormat("Direct Switch Pro connection: %s, %d reports", direct ? "in use" : "silent", switchPro.getReportCount()), x, y,
                 direct ? Color{ 130, 230, 130, 255 } : Color{ 255, 130, 110, 255 });
        }
        y += 14;

        // Raw buttons as numbered boxes, lit while held
        text(system.isDirectSwitchPro(pad) ? "Raw buttons (not used: read directly instead)" : "Raw buttons", x, y, kHighlight);
        y += 12;
        std::vector<bool> buttons = system.getRawButtons(pad);
        for (size_t index = 0; index < buttons.size() && index < 32; ++index)
        {
            int bx = x + (int)(index % 16) * 22;
            int by = y + (int)(index / 16) * 14;
            Color fill = buttons[index] ? kHighlight : Color{ 50, 40, 74, 255 };
            DrawRectangle(bx, by, 20, 12, fill);
            std::string number = std::to_string(index);
            DrawText(number.c_str(), bx + 10 - MeasureText(number.c_str(), 10) / 2, by + 1, 10, buttons[index] ? kShadow : kDim);
        }
        y += buttons.size() > 16 ? 32 : 18;

        std::string hatLine = "Hats:";
        for (int hat : system.getRawHats(pad))
        {
            hatLine += " " + hatText(hat);
        }
        text(hatLine, x, y, kText);
        y += 13;

        // Raw axes as bars from -1 to 1
        std::vector<float> axes = system.getRawAxes(pad);
        for (size_t index = 0; index < axes.size() && index < 8; ++index)
        {
            int ax = x + (int)(index % 4) * 88;
            int ay = y + (int)(index / 4) * 12;
            text(TextFormat("a%d", (int)index), ax, ay, kDim);
            DrawRectangle(ax + 16, ay + 3, 60, 4, Color{ 50, 40, 74, 255 });
            int marker = ax + 16 + (int)std::lround((std::clamp(axes[index], -1.0f, 1.0f) + 1.0f) * 29.0f);
            DrawRectangle(marker, ay + 1, 2, 8, kHighlight);
        }
        y += axes.size() > 4 ? 26 : 14;

        std::string reads = "Game reads:";
        for (const std::string& name : mappedButtons(system, pad, mInput.getPadStyle()))
        {
            reads += "  " + name;
        }
        drawLabel(reads, x, y, kText);
        y += 12;
        Vector2 stick = system.getStick(pad, false, 0.0f);
        text(TextFormat("Left stick %+.2f %+.2f", stick.x, stick.y), x, y, kDim);
    }

    const char* hint = "Esc, Backspace or right-click: back    Log: controller_log.txt";
    text(hint, (PixelCanvas::WIDTH - MeasureText(hint, 10)) / 2, PixelCanvas::HEIGHT - 14, kText);
    mCanvas.end();
}

void ControllerTestScene::onDraw2D()
{
    mCanvas.present();
}

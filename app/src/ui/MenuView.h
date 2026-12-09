#pragma once

#include <string>
#include <vector>

#include <raylib.h>

#include "../combat/MoveData.h"
#include "../input/Bindings.h"
#include "../input/MenuInput.h"
#include "../input/TouchControls.h"
#include "Menu.h"
#include "PixelCanvas.h"

// Where a menu sits on the canvas, in canvas pixels
struct MenuLayout
{
    float centerX = 192.0f;
    float top = 40.0f;
    float width = 176.0f;
    float rowHeight = 13.0f;

    Rectangle panel(int rows) const;
    Rectangle row(int index) const;
};

// A dark panel with a light edge, behind menus and lists
void drawPanel(Rectangle rect);

// A titled menu with the selected row highlighted; tick animates the cursor
void drawMenu(const Menu& menu, const char* title, const MenuLayout& layout, int tick);

// The row under a canvas point, or -1
int menuItemAt(const Menu& menu, const MenuLayout& layout, Vector2 canvasPoint);

// Hovering a row selects it and clicking or tapping confirms it; lastMouse remembers the pointer so a still mouse
// doesn't fight the controller over the selection
void handleMenuMouse(Menu& menu, const MenuLayout& layout, const PixelCanvas& canvas, Vector2& lastMouse, const TouchControls& touch);

// A 7x7 arrow for a numpad direction, top-left at (x, y)
void drawDirectionIcon(int direction, int x, int y, Color color);

// One line of the command list: a section heading, or a move with its input and notes
struct CommandRow
{
    bool heading = false;
    std::string name;
    Command command; // Arrows for specials; empty for normals and throws
    int stanceDirection = 0; // An arrow before the button, such as down for crouching normals
    std::string buttons;
    std::string notes; // Short reminders such as "low" or "cancels"
    bool highlight = false;
    std::vector<std::string> moves; // The moves this row stands for, its light, medium and heavy versions for a special
};

// Normals first, then specials, the super and throws, with buttons named for the keyboard or the controller
std::vector<CommandRow> buildCommandRows(const CharacterData& data, const std::vector<const MoveData*>& commands,
                                         const Bindings& bindings, PadStyle style);

// Draws `visibleRows` rows starting at `firstRow`, with a scroll bar when they don't all fit
void drawCommandRows(const std::vector<CommandRow>& rows, Rectangle area, int firstRow, int visibleRows);

// Turns a finger dragged up or down the screen into whole rows to scroll, keeping the leftover for the next frame
class TouchScroller
{
public:
    int rows(const TouchControls& touch, const PixelCanvas& canvas, float rowHeight);
    void reset() { mCarry = 0.0f; }

private:
    float mCarry = 0.0f;
};

// The command list page of a pause menu. Up and down scroll a row, left and right a page, and so does the wheel.
constexpr int COMMAND_LIST_ROWS = 12;
int scrollCommandList(int scroll, const MenuInput& input, int rowCount);
void drawCommandListPage(const std::vector<CommandRow>& rows, int scroll, PadStyle style);

// A pause menu's command list page, opened from the menu and scrolled until Back or confirm closes it
class CommandListPage
{
public:
    void open();
    void close() { mOpen = false; }
    bool isOpen() const { return mOpen; }

    // Takes fresh rows each frame so the buttons follow the device in hand. Returns false once the page is left.
    bool update(std::vector<CommandRow> rows, const MenuInput& input, const TouchControls& touch, const PixelCanvas& canvas);
    void draw(PadStyle style) const;

private:
    bool mOpen = false;
    int mScroll = 0;
    std::vector<CommandRow> mRows;
    TouchScroller mTouchScroll;
};

// Text that may hold PlayStation symbol codes, which are drawn as the symbols themselves
int measureLabel(const std::string& text);
void drawLabel(const std::string& text, int x, int y, Color color);
void drawCentredLabel(const std::string& text, int y, Color color); // Centred across the canvas

// What the menu buttons are called on this device: select, back, and the pause button
std::string confirmLabel(PadStyle style);
std::string backLabel(PadStyle style);
std::string startLabel(PadStyle style);

// How to leave a pause menu: Esc, the back button, or Start
std::string resumeLabel(PadStyle style);

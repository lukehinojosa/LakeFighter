#include "MenuView.h"

#include <algorithm>
#include <cctype>
#include <string>

namespace
{
    const Color kText{ 255, 240, 214, 255 };
    const Color kDim{ 170, 160, 190, 255 };
    const Color kHighlight{ 255, 200, 90, 255 };
    const Color kShadow{ 20, 14, 34, 255 };
    const int kTitleHeight = 18;

    // PlayStation face button symbols, in the order of their label codes, with their traditional colours
    const char* const kPlayStationShapes[4][7] = {
        { "#.....#", ".#...#.", "..#.#..", "...#...", "..#.#..", ".#...#.", "#.....#" },
        { "..###..", ".#...#.", "#.....#", "#.....#", "#.....#", ".#...#.", "..###.." },
        { "#######", "#.....#", "#.....#", "#.....#", "#.....#", "#.....#", "#######" },
        { "...#...", "...#...", "..#.#..", "..#.#..", ".#...#.", ".#...#.", "#######" },
    };
    const Color kPlayStationColors[4] = { { 130, 180, 240, 255 }, { 255, 110, 110, 255 }, { 225, 150, 225, 255 }, { 80, 225, 170, 255 } };

    // Base shapes for straight and diagonal arrows; the rest are quarter turns of these
    const char* const kRightArrow[7] = { "...#...", "....#..", ".....#.", "#######", ".....#.", "....#..", "...#..." };
    const char* const kDownRightArrow[7] = { "#......", ".#.....", "..#...#", "...#..#", "....#.#", ".....##", "..#####" };

    void drawShadowedText(const std::string& text, int x, int y, Color color)
    {
        DrawText(text.c_str(), x + 1, y + 1, 10, ColorAlpha(kShadow, color.a / 255.0f)); // Fades along with the text
        DrawText(text.c_str(), x, y, 10, color);
    }

    std::string displayName(const std::string& moveName)
    {
        std::string base = moveName;
        const char* const suffixes[6] = { "_ls", "_ms", "_hs", "_lf", "_mf", "_hf" };
        for (const char* suffix : suffixes)
        {
            if (base.size() > 3 && base.compare(base.size() - 3, 3, suffix) == 0)
            {
                base = base.substr(0, base.size() - 3);
                break;
            }
        }
        bool startWord = true;
        for (char& c : base)
        {
            if (c == '_')
            {
                c = ' ';
                startWord = true;
            }
            else if (startWord)
            {
                c = (char)std::toupper((unsigned char)c);
                startWord = false;
            }
        }
        return base;
    }

    std::string buttonText(ButtonMask buttons, const Bindings& bindings, PadStyle style)
    {
        bool gamepad = style != PadStyle::Keyboard;
        bool touch = style == PadStyle::Touch;
        std::string text;
        for (int index = 0; index < BUTTON_COUNT; ++index)
        {
            if ((buttons & maskOf((Button)index)) == 0)
            {
                continue;
            }
            const std::vector<int>& bound = gamepad ? bindings.padButtons[index] : bindings.keys[index];
            std::string label = bound.empty() || touch ? buttonLabel((Button)index) : (gamepad ? padButtonLabel(bound.front(), style) : keyLabel(bound.front()));
            text += (text.empty() ? "" : "/") + label;
        }
        return text;
    }

    // Draws arrows then "+ buttons" from x, returning where it ended
    int drawInput(const Command& command, const std::string& buttons, int x, int y)
    {
        if (command.isCharge())
        {
            drawShadowedText("hold", x, y, kDim);
            x += MeasureText("hold", 10) + 3;
            drawDirectionIcon(command.chargeDirection, x, y + 1, kText);
            x += 10;
            drawShadowedText("then", x, y, kDim);
            x += MeasureText("then", 10) + 3;
        }
        for (int direction : command.motion)
        {
            drawDirectionIcon(direction, x, y + 1, kText);
            x += 9;
        }
        std::string tail = "+ " + buttons;
        drawLabel(tail, x + 2, y, kHighlight);
        return x + 2 + measureLabel(tail);
    }
}

Rectangle MenuLayout::panel(int rows) const
{
    return Rectangle{ centerX - width / 2, top, width, (float)kTitleHeight + rows * rowHeight + 5.0f };
}

Rectangle MenuLayout::row(int index) const
{
    return Rectangle{ centerX - width / 2 + 3, top + kTitleHeight + index * rowHeight, width - 6, rowHeight };
}

void drawPanel(Rectangle rect)
{
    DrawRectangleRec(rect, Fade(Color{ 18, 12, 36, 255 }, 0.88f));
    DrawRectangleLinesEx(rect, 1.0f, Color{ 120, 100, 150, 255 });
    DrawRectangle((int)rect.x + 1, (int)rect.y + 1, (int)rect.width - 2, 1, Color{ 200, 170, 220, 255 });
}

void drawMenu(const Menu& menu, const char* title, const MenuLayout& layout, int tick)
{
    Rectangle panel = layout.panel(menu.size());
    drawPanel(panel);
    int titleWidth = MeasureText(title, 10);
    drawShadowedText(title, (int)(layout.centerX - titleWidth / 2), (int)panel.y + 5, kHighlight);
    DrawRectangle((int)panel.x + 6, (int)panel.y + kTitleHeight - 3, (int)panel.width - 12, 1, Color{ 90, 74, 120, 255 });

    for (int index = 0; index < menu.size(); ++index)
    {
        Rectangle row = layout.row(index);
        bool selected = index == menu.getSelected();
        int textY = (int)row.y + 2;
        if (selected)
        {
            DrawRectangleRec(row, Fade(kHighlight, 0.22f));
            int nudge = (tick / 20) % 2;
            drawShadowedText(">", (int)row.x + 2 + nudge, textY, kHighlight);
        }
        const Menu::Item& item = menu.getItem(index);
        drawShadowedText(item.label, (int)row.x + 12, textY, selected ? kText : kDim);

        std::string value = menu.valueText(index);
        if (!value.empty())
        {
            if (item.kind == Menu::Kind::Choice && selected)
            {
                value = "< " + value + " >";
            }
            Color color = kText;
            if (item.kind == Menu::Kind::Toggle)
            {
                color = value == "ON" ? Color{ 130, 230, 130, 255 } : kDim;
            }
            drawShadowedText(value, (int)(row.x + row.width - 4 - MeasureText(value.c_str(), 10)), textY, color);
        }
    }
}

int menuItemAt(const Menu& menu, const MenuLayout& layout, Vector2 canvasPoint)
{
    for (int index = 0; index < menu.size(); ++index)
    {
        if (CheckCollisionPointRec(canvasPoint, layout.row(index)))
        {
            return index;
        }
    }
    return -1;
}

void handleMenuMouse(Menu& menu, const MenuLayout& layout, const PixelCanvas& canvas, Vector2& lastMouse, const TouchControls& touch)
{
    if (touch.wasTapped())
    {
        int tapped = menuItemAt(menu, layout, canvas.toCanvas(Vector2{ touch.getTapX(), touch.getTapY() }));
        if (tapped >= 0)
        {
            menu.select(tapped);
            menu.activate(tapped);
        }
        return;
    }
    Vector2 mouse = GetMousePosition();
    bool moved = mouse.x != lastMouse.x || mouse.y != lastMouse.y;
    lastMouse = mouse;
    int index = menuItemAt(menu, layout, canvas.toCanvas(mouse));
    if (index < 0)
    {
        return;
    }
    if (moved)
    {
        menu.select(index);
    }
    if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT))
    {
        menu.activate(index);
    }
}

void drawDirectionIcon(int direction, int x, int y, Color color)
{
    const char* const* pShape = nullptr;
    int turns = 0;
    switch (direction)
    {
    case 6:
        pShape = kRightArrow;
        break;
    case 2:
        pShape = kRightArrow;
        turns = 1;
        break;
    case 4:
        pShape = kRightArrow;
        turns = 2;
        break;
    case 8:
        pShape = kRightArrow;
        turns = 3;
        break;
    case 3:
        pShape = kDownRightArrow;
        break;
    case 1:
        pShape = kDownRightArrow;
        turns = 1;
        break;
    case 7:
        pShape = kDownRightArrow;
        turns = 2;
        break;
    case 9:
        pShape = kDownRightArrow;
        turns = 3;
        break;
    default:
        DrawRectangle(x + 2, y + 2, 3, 3, color);
        return;
    }
    // Shadows first, so none of them lands on top of the arrow itself
    for (int pass = 0; pass < 2; ++pass)
    {
        for (int row = 0; row < 7; ++row)
        {
            for (int column = 0; column < 7; ++column)
            {
                if (pShape[row][column] != '#')
                {
                    continue;
                }
                // Each quarter turn is clockwise
                int px = column;
                int py = row;
                for (int turn = 0; turn < turns; ++turn)
                {
                    int turned = 6 - py;
                    py = px;
                    px = turned;
                }
                if (pass == 0)
                {
                    DrawRectangle(x + px + 1, y + py + 1, 1, 1, kShadow);
                }
                else
                {
                    DrawRectangle(x + px, y + py, 1, 1, color);
                }
            }
        }
    }
}

std::vector<CommandRow> buildCommandRows(const CharacterData& data, const std::vector<const MoveData*>& commands,
                                         const Bindings& bindings, PadStyle style)
{
    std::vector<CommandRow> rows;
    auto heading = [&rows](const std::string& title) {
        CommandRow row;
        row.heading = true;
        row.name = title;
        rows.push_back(row);
    };

    const char* const stances[3] = { "stand_", "crouch_", "jump_" };
    const char* const titles[3] = { "Standing normals", "Crouching normals", "Jumping normals (in the air, hit high)" };
    const char* const suffixes[6] = { "ls", "ms", "hs", "lf", "mf", "hf" };
    const char* const names[6] = { "Light Shell", "Medium Shell", "Heavy Shell", "Light Foot", "Medium Foot", "Heavy Foot" };
    for (int stance = 0; stance < 3; ++stance)
    {
        heading(titles[stance]);
        for (int button = 0; button < 6; ++button)
        {
            const MoveData* pMove = data.findMove(std::string(stances[stance]) + suffixes[button]);
            if (pMove == nullptr)
            {
                continue;
            }
            CommandRow row;
            row.name = names[button];
            row.moves = { pMove->name };
            row.stanceDirection = stance == 1 ? 2 : 0;
            row.buttons = buttonText(maskOf((Button)button), bindings, style);
            std::string notes;
            auto note = [&notes](const char* text) { notes += (notes.empty() ? "" : ", ") + std::string(text); };
            if (pMove->guard == Guard::Low)
            {
                note("low");
            }
            if (pMove->knockdown)
            {
                note("knockdown");
            }
            if (pMove->chain)
            {
                note("chains");
            }
            if (pMove->specialCancel)
            {
                note("cancels");
            }
            row.notes = notes;
            rows.push_back(row);
        }
    }

    // One row per special, with its light, medium and heavy versions folded together
    std::vector<CommandRow> specials;
    std::vector<CommandRow> supers;
    for (const MoveData* pMove : commands)
    {
        bool isSuper = pMove->kind == MoveKind::Super;
        std::vector<CommandRow>& list = isSuper ? supers : specials;
        std::string name = displayName(pMove->name);
        CommandRow* pRow = nullptr;
        for (CommandRow& row : list)
        {
            if (row.name == name)
            {
                pRow = &row;
            }
        }
        if (pRow == nullptr)
        {
            CommandRow row;
            row.name = name;
            row.command = pMove->command;
            row.highlight = isSuper;
            std::string notes;
            auto note = [&notes](const char* text) { notes += (notes.empty() ? "" : ", ") + std::string(text); };
            if (isSuper)
            {
                note("1 bar");
            }
            if (pMove->projectile.spawnFrame > 0)
            {
                note("projectile");
            }
            if (pMove->invincible.last >= pMove->invincible.first && !isSuper)
            {
                note("invincible");
            }
            if (pMove->lowInvincible.last >= pMove->lowInvincible.first)
            {
                note("passes lows");
            }
            row.notes = notes;
            list.push_back(row);
            pRow = &list.back();
        }
        pRow->command.buttons |= pMove->command.buttons;
        pRow->moves.push_back(pMove->name);
    }
    for (std::vector<CommandRow>* pList : { &specials, &supers })
    {
        if (pList->empty())
        {
            continue;
        }
        heading(pList == &specials ? "Specials" : "Super");
        for (CommandRow& row : *pList)
        {
            row.buttons = buttonText(row.command.buttons, bindings, style);
            rows.push_back(row);
        }
    }

    heading("Throws");
    CommandRow throwRow;
    throwRow.name = "Throw";
    throwRow.buttons = buttonText(maskOf(Button::Throw), bindings, style) + "  or  " + buttonText(maskOf(Button::LS), bindings, style) +
                       " + " + buttonText(maskOf(Button::LF), bindings, style);
    throwRow.notes = "up close";
    for (const auto& [name, move] : data.moves)
    {
        if (move.kind == MoveKind::Throw && throwRow.moves.empty())
        {
            throwRow.moves = { name };
        }
    }
    rows.push_back(throwRow);
    CommandRow backThrow;
    backThrow.name = "Back throw";
    backThrow.stanceDirection = 4;
    backThrow.buttons = "throw";
    backThrow.notes = "lands behind you";
    rows.push_back(backThrow);
    return rows;
}

void drawCommandRows(const std::vector<CommandRow>& rows, Rectangle area, int firstRow, int visibleRows)
{
    const int lineHeight = 12;
    int total = (int)rows.size();
    bool scrolls = total > visibleRows;
    int right = (int)(area.x + area.width) - (scrolls ? 8 : 0);
    int x = (int)area.x;
    int inputX = x + 100;

    for (int index = firstRow; index < total && index < firstRow + visibleRows; ++index)
    {
        const CommandRow& row = rows[index];
        int y = (int)area.y + (index - firstRow) * lineHeight;
        if (row.heading)
        {
            drawShadowedText(row.name, x - 4, y + 1, kHighlight);
            int lineX = x - 4 + MeasureText(row.name.c_str(), 10) + 4;
            DrawRectangle(lineX, y + 6, right - lineX, 1, Color{ 90, 74, 120, 255 });
            continue;
        }
        drawShadowedText(row.name, x, y, row.highlight ? kHighlight : kText);
        if (!row.command.motion.empty())
        {
            drawInput(row.command, row.buttons, inputX, y);
        }
        else
        {
            int buttonX = inputX;
            if (row.stanceDirection != 0)
            {
                drawDirectionIcon(row.stanceDirection, inputX, y + 1, kText);
                drawShadowedText("+", inputX + 10, y, kHighlight);
                buttonX = inputX + 18;
            }
            drawLabel(row.buttons, buttonX, y, kHighlight);
        }
        if (!row.notes.empty())
        {
            drawShadowedText(row.notes, right - 2 - MeasureText(row.notes.c_str(), 10), y, kDim);
        }
    }

    if (scrolls)
    {
        // The thumb's size shows how much is visible, its place how far down the list is
        int trackX = (int)(area.x + area.width) - 3;
        int trackTop = (int)area.y;
        int trackHeight = visibleRows * lineHeight - 2;
        DrawRectangle(trackX, trackTop, 2, trackHeight, Color{ 60, 48, 86, 255 });
        int thumbHeight = std::max(6, trackHeight * visibleRows / total);
        int thumbTop = trackTop + (trackHeight - thumbHeight) * firstRow / std::max(1, total - visibleRows);
        DrawRectangle(trackX, thumbTop, 2, thumbHeight, kHighlight);
    }
}

namespace
{
    bool isSymbolCode(char c)
    {
        return c >= PS_CROSS && c <= PS_TRIANGLE;
    }

    void drawShape(const char* const* pShape, int x, int y, Color color)
    {
        for (int pass = 0; pass < 2; ++pass)
        {
            for (int row = 0; row < 7; ++row)
            {
                for (int column = 0; column < 7; ++column)
                {
                    if (pShape[row][column] == '#')
                    {
                        DrawRectangle(x + column + (1 - pass), y + row + (1 - pass), 1, 1, pass == 0 ? kShadow : color);
                    }
                }
            }
        }
    }

    // Each run of plain text or a single symbol, in order
    template <typename Visit>
    void walkLabel(const std::string& text, Visit visit)
    {
        size_t index = 0;
        while (index < text.size())
        {
            if (isSymbolCode(text[index]))
            {
                visit(std::string(), text[index] - PS_CROSS);
                ++index;
                continue;
            }
            size_t end = index;
            while (end < text.size() && !isSymbolCode(text[end]))
            {
                ++end;
            }
            visit(text.substr(index, end - index), -1);
            index = end;
        }
    }
}

int measureLabel(const std::string& text)
{
    int width = 0;
    walkLabel(text, [&width](const std::string& run, int symbol) {
        width += symbol >= 0 ? 8 : MeasureText(run.c_str(), 10) + 1;
    });
    return width;
}

void drawLabel(const std::string& text, int x, int y, Color color)
{
    walkLabel(text, [&x, y, color](const std::string& run, int symbol) {
        if (symbol >= 0)
        {
            drawShape(kPlayStationShapes[symbol], x, y + 1, ColorAlpha(kPlayStationColors[symbol], color.a / 255.0f));
            x += 8;
            return;
        }
        drawShadowedText(run, x, y, color);
        x += MeasureText(run.c_str(), 10) + 1;
    });
}

void drawCentredLabel(const std::string& text, int y, Color color)
{
    drawLabel(text, (PixelCanvas::WIDTH - measureLabel(text)) / 2, y, color);
}

std::string confirmLabel(PadStyle style)
{
    if (style == PadStyle::Keyboard)
    {
        return "Enter";
    }
    if (style == PadStyle::Touch)
    {
        return "OK";
    }
    return padButtonLabel(style == PadStyle::Nintendo ? GAMEPAD_BUTTON_RIGHT_FACE_RIGHT : GAMEPAD_BUTTON_RIGHT_FACE_DOWN, style);
}

std::string backLabel(PadStyle style)
{
    if (style == PadStyle::Keyboard)
    {
        return "Esc";
    }
    if (style == PadStyle::Touch)
    {
        return "Back";
    }
    return padButtonLabel(style == PadStyle::Nintendo ? GAMEPAD_BUTTON_RIGHT_FACE_DOWN : GAMEPAD_BUTTON_RIGHT_FACE_RIGHT, style);
}

std::string startLabel(PadStyle style)
{
    if (style == PadStyle::Touch)
    {
        return "Pause";
    }
    return style == PadStyle::Keyboard ? "Esc" : padButtonLabel(GAMEPAD_BUTTON_MIDDLE_RIGHT, style);
}

std::string resumeLabel(PadStyle style)
{
    if (style == PadStyle::Keyboard)
    {
        return "Esc";
    }
    if (style == PadStyle::Touch)
    {
        return "Back"; // The pause button is hidden while the pause menu is up
    }
    return backLabel(style) + " or " + startLabel(style);
}

int TouchScroller::rows(const TouchControls& touch, const PixelCanvas& canvas, float rowHeight)
{
    if (touch.getDragY() == 0.0f)
    {
        return 0;
    }
    float moved = canvas.toCanvas(Vector2{ 0.0f, touch.getDragY() }).y - canvas.toCanvas(Vector2{ 0.0f, 0.0f }).y;
    mCarry -= moved / rowHeight; // Dragging up brings the rows below into view
    int whole = (int)mCarry;
    mCarry -= (float)whole;
    return whole;
}

int scrollCommandList(int scroll, const MenuInput& input, int rowCount)
{
    scroll += (input.down ? 1 : 0) - (input.up ? 1 : 0) + (input.right ? COMMAND_LIST_ROWS : 0) - (input.left ? COMMAND_LIST_ROWS : 0);
    float wheel = GetMouseWheelMove();
    if (wheel != 0.0f)
    {
        scroll -= wheel > 0.0f ? 2 : -2;
    }
    return std::clamp(scroll, 0, std::max(0, rowCount - COMMAND_LIST_ROWS));
}

void CommandListPage::open()
{
    mOpen = true;
    mScroll = 0;
    mTouchScroll.reset();
}

bool CommandListPage::update(std::vector<CommandRow> rows, const MenuInput& input, const TouchControls& touch, const PixelCanvas& canvas)
{
    mRows = std::move(rows);
    if (input.back || input.confirm || IsMouseButtonPressed(MOUSE_BUTTON_RIGHT))
    {
        mOpen = false;
        return false;
    }
    int dragged = mTouchScroll.rows(touch, canvas, 12.0f);
    mScroll = scrollCommandList(mScroll + dragged, input, (int)mRows.size());
    return true;
}

void CommandListPage::draw(PadStyle style) const
{
    DrawRectangle(0, 0, PixelCanvas::WIDTH, PixelCanvas::HEIGHT, Fade(Color{ 8, 4, 20, 255 }, 0.55f));
    drawCommandListPage(mRows, mScroll, style);
}

void drawCommandListPage(const std::vector<CommandRow>& rows, int scroll, PadStyle style)
{
    const Color shadow{ 20, 14, 34, 255 };
    const Color muted{ 170, 160, 190, 255 };
    Rectangle panel{ 20.0f, 16.0f, PixelCanvas::WIDTH - 40.0f, 26.0f + COMMAND_LIST_ROWS * 12.0f };
    drawPanel(panel);
    const char* title = "COMMAND LIST";
    int titleX = (PixelCanvas::WIDTH - MeasureText(title, 10)) / 2;
    DrawText(title, titleX + 1, (int)panel.y + 6, 10, shadow);
    DrawText(title, titleX, (int)panel.y + 5, 10, Color{ 255, 200, 90, 255 });
    const char* toward = "toward opponent";
    int towardX = (int)(panel.x + panel.width) - 8 - MeasureText(toward, 10);
    drawDirectionIcon(6, towardX - 10, (int)panel.y + 6, muted);
    DrawText(toward, towardX + 1, (int)panel.y + 6, 10, shadow);
    DrawText(toward, towardX, (int)panel.y + 5, 10, muted);
    DrawRectangle((int)panel.x + 6, (int)panel.y + 17, (int)panel.width - 12, 1, Color{ 90, 74, 120, 255 });
    drawCommandRows(rows, Rectangle{ panel.x + 12, panel.y + 22, panel.width - 20, COMMAND_LIST_ROWS * 12.0f }, scroll, COMMAND_LIST_ROWS);
    std::string scrollHint = "Up/Down: scroll   ";
    if (style == PadStyle::Keyboard)
    {
        scrollHint = "Up/Down or wheel: scroll   ";
    }
    else if (style == PadStyle::Touch)
    {
        scrollHint = "Drag: scroll   ";
    }
    std::string hint = scrollHint + backLabel(style) + ": back";
    drawCentredLabel(hint, PixelCanvas::HEIGHT - 14, Color{ 255, 240, 214, 255 });
}

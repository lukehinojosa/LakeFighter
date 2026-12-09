#pragma once

#include <array>
#include <functional>
#include <memory>
#include <vector>

#include <engine/Scene.h>

#include "../Session.h"
#include "../audio/SoundBank.h"
#include "../fighters/Fighter.h"
#include "../input/PlayerInput.h"
#include "../ui/Menu.h"
#include "../ui/MenuView.h"
#include "../ui/PixelCanvas.h"

// Multiplayer from the title: Local or Online, then for Local the player count and the seats, taken by click, tap or
// controller (the keyboard can split for two). "seats2" or "seats4" opens straight on the seats.
class MultiplayerScene : public engine::Scene
{
public:
    MultiplayerScene(Session& session, PlayerInputs& inputs, PixelCanvas& canvas, SoundBank& sounds)
        : mSession(session), mInputs(inputs), mCanvas(canvas), mSounds(sounds)
    {
    }

    static constexpr int MAX_SEATS = 4;

private:
    enum class Stage
    {
        Choose, // Local or Online
        Count, // Two or four players
        Seats
    };

    // What one device did this frame, read straight from it so two controllers never mix
    struct DeviceRead
    {
        bool left = false;
        bool right = false;
        bool up = false;
        bool down = false;
        bool confirm = false;
        bool back = false;
        bool any() const { return left || right || up || down || confirm || back; }
    };

    struct Cursor
    {
        InputDevice device;
        int seat = 0;
    };

    struct Seat
    {
        bool taken = false;
        InputDevice device;
    };

    void onLoad() override;
    void onEnter() override;
    void onFixedUpdate(double dt) override;
    void onUpdate(double frameDt, double alpha) override;
    void onRenderOffscreen() override;
    void onDraw2D() override;

    void openChoose();
    void openCount();
    void openSeats(int count);
    void updateSeats();
    DeviceRead readKeyboard() const;
    DeviceRead readGamepad(int gamepad);
    void handleDevice(InputDevice device, const DeviceRead& read);
    void take(int seat, InputDevice device);
    void leave(int seat);
    void splitKeyboard(); // Whole when one seat has it, halves in seat order when two do
    int keyboardSeats() const;
    int seatHeldBy(const InputDevice& device) const; // Counting either half of a split keyboard as the keyboard
    int freeSeat(int from) const;
    int seatAt(Vector2 canvasPoint) const;
    Rectangle seatBox(int seat) const;
    bool allTaken() const;
    void buildModeMenu();
    void start(bool arcade);
    void drawSeat(int seat) const;

    Session& mSession;
    PlayerInputs& mInputs;
    PixelCanvas& mCanvas;
    SoundBank& mSounds;

    CharacterData mPlayerData;
    bool mLoaded = false;
    std::array<std::unique_ptr<Fighter>, MAX_SEATS> mModels; // Idling in each seat's box
    Stage mStage = Stage::Choose;
    int mSeatCount = 2;
    std::array<Seat, MAX_SEATS> mSeats;
    std::vector<Cursor> mCursors;
    std::array<float, 8> mStickX{}; // Each controller's stick last frame, so a push counts once
    Menu mMenu;
    MenuLayout mMenuLayout;
    std::function<void()> mPending; // A menu choice that rebuilds the menu waits until the menu is done with it
    Vector2 mLastMouse{};
    bool mLeaving = false;
    int mTick = 0;
};

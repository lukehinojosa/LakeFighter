#pragma once

#include <array>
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

// Two seats, P1 on the left and P2 on the right. A click takes one for the keyboard, a tap for the touch screen,
// and a controller or the keyboard moves a cursor between them and presses to sit. The keyboard can take both,
// splitting in half. With both seats taken, the players pick 1v1 or Arcade.
class MultiplayerScene : public engine::Scene
{
public:
    MultiplayerScene(Session& session, PlayerInput& input, PlayerInput& secondInput, PixelCanvas& canvas, SoundBank& sounds)
        : mSession(session), mInput(input), mSecondInput(secondInput), mCanvas(canvas), mSounds(sounds)
    {
    }

private:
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

    DeviceRead readKeyboard() const;
    DeviceRead readGamepad(int gamepad);
    void handleDevice(InputDevice device, const DeviceRead& read);
    void take(int seat, InputDevice device);
    void leave(int seat);
    int seatHeldBy(const InputDevice& device) const; // Counting either half of a split keyboard as the keyboard
    int seatAt(Vector2 canvasPoint) const;
    Rectangle seatBox(int seat) const;
    bool bothTaken() const { return mSeats[0].taken && mSeats[1].taken; }
    void buildModeMenu();
    void start(bool arcade);
    void drawSeat(int seat) const;

    Session& mSession;
    PlayerInput& mInput;
    PlayerInput& mSecondInput;
    PixelCanvas& mCanvas;
    SoundBank& mSounds;

    CharacterData mPlayerData;
    bool mLoaded = false;
    std::array<std::unique_ptr<Fighter>, 2> mModels; // Idling in each seat's box
    std::array<Seat, 2> mSeats;
    std::vector<Cursor> mCursors;
    std::array<float, 8> mStickX{}; // Each controller's stick last frame, so a push counts once
    Menu mMenu;
    MenuLayout mMenuLayout;
    Vector2 mLastMouse{};
    bool mLeaving = false;
    int mTick = 0;
};

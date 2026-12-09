#pragma once

#include <array>
#include <cstdint>
#include <memory>
#include <vector>

#include "../versus/VersusMatch.h"
#include "RollbackGame.h"

// One machine's copy of an online match, kept in step by rollback with the host's settled inputs as the authority.
// Late inputs are guessed, then replayed when the real ones arrive; regular checksums catch any copy that drifts.
class RollbackSession
{
public:
    static constexpr int MAX_PLAYERS = 4;
    static constexpr int INPUT_RING = 1024; // Frames of input kept, for resending and late arrivals
    static constexpr int STATE_RING = 40; // Saved matches, one per frame, to go back to
    static constexpr int CHECK_EVERY = 30;

    using FrameInputs = std::array<InputFrame, MAX_PLAYERS>;

    struct Config
    {
        int players = 2;
        std::vector<int> local; // The players this machine controls, in the order their inputs are given
        bool host = false;
        int inputDelay = 2;
        int maxRollback = 12; // How far a guess may run ahead of what's settled
    };

    RollbackSession(std::unique_ptr<RollbackGame> pGame, Config config);
    RollbackSession(const VersusMatch& match, Config config);

    // The game being played, or null when it's another kind
    template<typename G>
    const G* getGame() const
    {
        const auto* pGame = dynamic_cast<const RollbackGameOf<G>*>(mpGame.get());
        return pGame != nullptr ? &pGame->get() : nullptr;
    }

    // Taking contacts for sound changes nothing the checksum covers
    template<typename G>
    G* getGameForSounds()
    {
        auto* pGame = dynamic_cast<RollbackGameOf<G>*>(mpGame.get());
        return pGame != nullptr ? &pGame->get() : nullptr;
    }

    const VersusMatch& getMatch() const { return *getGame<VersusMatch>(); } // Only for a versus match
    VersusMatch& getMatchForSounds() { return *getGameForSounds<VersusMatch>(); }
    bool isOver() const { return mpGame->isOver(); }
    const Config& getConfig() const { return mConfig; }
    int getFrame() const { return mFrame; } // How many steps the match has taken
    int getConfirmedEnd() const { return mConfirmedEnd; } // Every frame before this one is settled
    bool isFrozen() const; // Hitstop, a super's freeze or a pause between rounds: a moment where a skipped or doubled step won't show

    // This step's inputs for the local players, in Config::local order; they count inputDelay frames from now
    void setLocalInputs(const std::vector<InputFrame>& inputs);

    // A guest can't guess further than maxRollback past what the host has settled
    bool canAdvance() const;

    // Goes back and replays if a guess turned out wrong, then takes one step
    void advance();

    // The local inputs from first up to (not including) getLocalEnd(), for sending
    int getLocalEnd() const { return mFrame + mConfig.inputDelay; }
    InputFrame getLocalInput(int localIndex, int frame) const;

    // Host: a guest's inputs for one player starting at frame first; getReceivedEnd is the first frame still missing
    void receivePlayerInputs(int player, int first, const std::vector<InputFrame>& inputs);
    int getReceivedEnd(int player) const { return mReceivedEnd[player]; }

    // Host: what it settled for a frame, for sending. Guest: what came from the host.
    FrameInputs getConfirmedInputs(int frame) const;
    void receiveConfirmed(int first, const std::vector<FrameInputs>& frames);

    // A checksum of the match as it stood at a settled frame; false if that frame hasn't been checked
    bool getChecksum(int frame, std::uint32_t& outChecksum) const;
    int getLatestCheckedFrame() const { return mLatestChecked; } // -1 before the first

    // Host: the match at the latest settled frame. Guest: puts its copy there and plays forward from it.
    std::vector<std::uint8_t> makeSnapshot(int& outFrame) const;
    bool loadSnapshot(int frame, const std::vector<std::uint8_t>& bytes);

    int getRollbackFrames() const { return mRollbackFrames; } // Steps replayed so far, for a network display

private:
    struct InputSlot
    {
        int frame = -1;
        FrameInputs inputs{};
        FrameInputs used{}; // What the match was actually stepped with
        std::array<bool, MAX_PLAYERS> known{};
        std::array<bool, MAX_PLAYERS> wasUsed{};
        bool confirmed = false;
    };

    InputSlot& slotFor(int frame);
    const InputSlot* findSlot(int frame) const;
    void setInput(int frame, int player, const InputFrame& input, bool confirm);
    InputFrame predict(int frame, int player) const;
    FrameInputs inputsFor(int frame) const;
    void step();
    void settleHostFrames();
    void advanceConfirmedEnd();
    void noteChecksums();

    Config mConfig;
    std::unique_ptr<RollbackGame> mpGame;
    int mFrame = 0;
    int mConfirmedEnd = 0;
    int mRollbackTo = -1;
    std::vector<InputSlot> mInputs;
    std::vector<std::pair<int, std::unique_ptr<RollbackGame>>> mStates; // The game before each recent frame, in a ring
    std::array<int, MAX_PLAYERS> mReceivedEnd{};
    std::vector<std::pair<int, std::uint32_t>> mChecksums; // In a ring
    int mLatestChecked = -1;
    int mRollbackFrames = 0;
    std::vector<std::vector<InputFrame>> mLocal; // [local index][frame % INPUT_RING]
};

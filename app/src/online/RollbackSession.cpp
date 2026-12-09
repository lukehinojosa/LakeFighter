#include "RollbackSession.h"

#include <algorithm>

namespace
{
    const int kChecksumRing = 64;

    bool same(const InputFrame& a, const InputFrame& b)
    {
        return a.direction == b.direction && a.held == b.held && a.pressed == b.pressed && a.released == b.released;
    }
}

RollbackSession::RollbackSession(const VersusMatch& match, Config config)
    : RollbackSession(std::make_unique<RollbackGameOf<VersusMatch>>(match), std::move(config))
{
}

RollbackSession::RollbackSession(std::unique_ptr<RollbackGame> pGame, Config config) : mConfig(std::move(config)), mpGame(std::move(pGame))
{
    mConfig.players = std::clamp(mConfig.players, 1, MAX_PLAYERS);
    mConfig.inputDelay = std::max(0, mConfig.inputDelay);
    mConfig.maxRollback = std::clamp(mConfig.maxRollback, 1, STATE_RING - 4);
    mInputs.resize(INPUT_RING);
    mStates.resize(STATE_RING);
    for (auto& saved : mStates)
    {
        saved = { -1, mpGame->clone() };
    }
    mChecksums.assign(kChecksumRing, { -1, 0u });
    mLocal.assign(mConfig.local.size(), std::vector<InputFrame>(INPUT_RING));

    // Nobody can have pressed anything before the input delay has passed, so those frames are settled from the start
    for (int frame = 0; frame < mConfig.inputDelay; ++frame)
    {
        InputSlot& slot = slotFor(frame);
        slot.known.fill(true);
        slot.confirmed = true;
    }
    mConfirmedEnd = mConfig.inputDelay;
    mReceivedEnd.fill(mConfig.inputDelay);
}

RollbackSession::InputSlot& RollbackSession::slotFor(int frame)
{
    InputSlot& slot = mInputs[(std::size_t)frame % INPUT_RING];
    if (slot.frame != frame)
    {
        slot = InputSlot{};
        slot.frame = frame;
    }
    return slot;
}

const RollbackSession::InputSlot* RollbackSession::findSlot(int frame) const
{
    if (frame < 0)
    {
        return nullptr;
    }
    const InputSlot& slot = mInputs[(std::size_t)frame % INPUT_RING];
    return slot.frame == frame ? &slot : nullptr;
}

bool RollbackSession::isFrozen() const
{
    return mpGame->isFrozen();
}

void RollbackSession::setInput(int frame, int player, const InputFrame& input, bool confirm)
{
    InputSlot& slot = slotFor(frame);
    if (slot.confirmed)
    {
        return; // Settled; anything later is a copy or overruled
    }
    if (!slot.known[player] || !same(slot.inputs[player], input) || confirm)
    {
        slot.inputs[player] = input;
        slot.known[player] = true;
        if (slot.wasUsed[player] && !same(slot.used[player], input) && frame < mFrame)
        {
            mRollbackTo = mRollbackTo < 0 ? frame : std::min(mRollbackTo, frame);
        }
    }
}

InputFrame RollbackSession::predict(int frame, int player) const
{
    // The last input heard from this player, still held, with no new presses or releases
    for (int earlier = frame - 1; earlier >= 0 && earlier > frame - INPUT_RING; --earlier)
    {
        const InputSlot* pSlot = findSlot(earlier);
        if (pSlot == nullptr)
        {
            break;
        }
        if (pSlot->known[player])
        {
            InputFrame guess = pSlot->inputs[player];
            guess.pressed = 0;
            guess.released = 0;
            return guess;
        }
    }
    return InputFrame{};
}

RollbackSession::FrameInputs RollbackSession::inputsFor(int frame) const
{
    FrameInputs inputs{};
    const InputSlot* pSlot = findSlot(frame);
    for (int player = 0; player < mConfig.players; ++player)
    {
        inputs[player] = pSlot != nullptr && pSlot->known[player] ? pSlot->inputs[player] : predict(frame, player);
    }
    return inputs;
}

void RollbackSession::setLocalInputs(const std::vector<InputFrame>& inputs)
{
    int frame = getLocalEnd();
    for (int index = 0; index < (int)mConfig.local.size() && index < (int)inputs.size(); ++index)
    {
        mLocal[index][(std::size_t)frame % INPUT_RING] = inputs[index];
        setInput(frame, mConfig.local[index], inputs[index], false);
    }
}

InputFrame RollbackSession::getLocalInput(int localIndex, int frame) const
{
    if (localIndex < 0 || localIndex >= (int)mLocal.size() || frame < 0)
    {
        return InputFrame{};
    }
    return mLocal[localIndex][(std::size_t)frame % INPUT_RING];
}

bool RollbackSession::canAdvance() const
{
    return mConfig.host || mFrame - mConfirmedEnd < mConfig.maxRollback;
}

void RollbackSession::step()
{
    auto& saved = mStates[(std::size_t)mFrame % STATE_RING];
    saved.first = mFrame;
    saved.second->assign(*mpGame);
    FrameInputs inputs = inputsFor(mFrame);
    InputSlot& slot = slotFor(mFrame);
    slot.used = inputs;
    slot.wasUsed.fill(true);
    mpGame->tick(std::vector<InputFrame>(inputs.begin(), inputs.begin() + mConfig.players));
    ++mFrame;
}

void RollbackSession::advance()
{
    if (mRollbackTo >= 0 && mRollbackTo < mFrame)
    {
        const auto& saved = mStates[(std::size_t)mRollbackTo % STATE_RING];
        if (saved.first == mRollbackTo)
        {
            int target = mFrame;
            mpGame->assign(*saved.second);
            mFrame = mRollbackTo;
            while (mFrame < target)
            {
                step();
                ++mRollbackFrames;
            }
        }
    }
    mRollbackTo = -1;
    step();
    if (mConfig.host)
    {
        settleHostFrames();
    }
    advanceConfirmedEnd();
    noteChecksums();
}

void RollbackSession::settleHostFrames()
{
    while (true)
    {
        int frame = mConfirmedEnd;
        InputSlot& slot = slotFor(frame);
        bool allKnown = true;
        for (int player = 0; player < mConfig.players; ++player)
        {
            allKnown = allKnown && slot.known[player];
        }
        if (!allKnown)
        {
            if (frame > mFrame - mConfig.maxRollback)
            {
                return; // Still time for the missing inputs to arrive
            }
            // Too late: the guess the match already played stands as the input
            for (int player = 0; player < mConfig.players; ++player)
            {
                if (!slot.known[player])
                {
                    slot.inputs[player] = slot.wasUsed[player] ? slot.used[player] : predict(frame, player);
                    slot.known[player] = true;
                }
            }
        }
        slot.confirmed = true;
        ++mConfirmedEnd;
    }
}

void RollbackSession::advanceConfirmedEnd()
{
    while (true)
    {
        const InputSlot* pSlot = findSlot(mConfirmedEnd);
        if (pSlot == nullptr || !pSlot->confirmed)
        {
            return;
        }
        ++mConfirmedEnd;
    }
}

void RollbackSession::receivePlayerInputs(int player, int first, const std::vector<InputFrame>& inputs)
{
    if (!mConfig.host || player < 0 || player >= mConfig.players)
    {
        return;
    }
    if (std::find(mConfig.local.begin(), mConfig.local.end(), player) != mConfig.local.end())
    {
        return; // The host's own players come from the host
    }
    for (int index = 0; index < (int)inputs.size(); ++index)
    {
        int frame = first + index;
        if (frame < mConfirmedEnd || frame >= mFrame + INPUT_RING / 2)
        {
            continue;
        }
        setInput(frame, player, inputs[index], false);
    }
    while (true)
    {
        const InputSlot* pSlot = findSlot(mReceivedEnd[player]);
        if (pSlot == nullptr || !pSlot->known[player])
        {
            return;
        }
        ++mReceivedEnd[player];
    }
}

RollbackSession::FrameInputs RollbackSession::getConfirmedInputs(int frame) const
{
    const InputSlot* pSlot = findSlot(frame);
    return pSlot != nullptr && pSlot->confirmed ? pSlot->inputs : FrameInputs{};
}

void RollbackSession::receiveConfirmed(int first, const std::vector<FrameInputs>& frames)
{
    if (mConfig.host)
    {
        return;
    }
    for (int index = 0; index < (int)frames.size(); ++index)
    {
        int frame = first + index;
        if (frame < mConfirmedEnd || frame >= mFrame + INPUT_RING / 2)
        {
            continue;
        }
        for (int player = 0; player < mConfig.players; ++player)
        {
            setInput(frame, player, frames[index][player], true);
        }
        slotFor(frame).confirmed = true;
    }
    advanceConfirmedEnd();
}

void RollbackSession::noteChecksums()
{
    int next = mLatestChecked < 0 ? 0 : mLatestChecked + CHECK_EVERY;
    int last = std::min(mConfirmedEnd, mFrame);
    for (; next <= last; next += CHECK_EVERY)
    {
        const RollbackGame* pMatch = nullptr;
        if (next == mFrame)
        {
            pMatch = mpGame.get();
        }
        else if (mStates[(std::size_t)next % STATE_RING].first == next)
        {
            pMatch = mStates[(std::size_t)next % STATE_RING].second.get();
        }
        if (pMatch != nullptr)
        {
            mChecksums[(std::size_t)(next / CHECK_EVERY) % kChecksumRing] = { next, pMatch->checksum() };
        }
        mLatestChecked = next;
    }
}

bool RollbackSession::getChecksum(int frame, std::uint32_t& outChecksum) const
{
    if (frame < 0 || frame % CHECK_EVERY != 0)
    {
        return false;
    }
    const auto& entry = mChecksums[(std::size_t)(frame / CHECK_EVERY) % kChecksumRing];
    if (entry.first != frame)
    {
        return false;
    }
    outChecksum = entry.second;
    return true;
}

std::vector<std::uint8_t> RollbackSession::makeSnapshot(int& outFrame) const
{
    int frame = std::min(mConfirmedEnd, mFrame);
    if (mRollbackTo >= 0 && mRollbackTo < frame)
    {
        frame = mRollbackTo; // Later saved matches are about to be replayed
    }
    outFrame = frame;
    if (frame == mFrame)
    {
        return mpGame->saveState();
    }
    const auto& saved = mStates[(std::size_t)frame % STATE_RING];
    return saved.first == frame ? saved.second->saveState() : std::vector<std::uint8_t>{};
}

bool RollbackSession::loadSnapshot(int frame, const std::vector<std::uint8_t>& bytes)
{
    std::unique_ptr<RollbackGame> pLoaded = mpGame->clone();
    if (frame < 0 || bytes.empty() || !pLoaded->loadState(bytes))
    {
        return false;
    }
    if (frame >= mFrame || frame <= mFrame - STATE_RING)
    {
        mpGame->assign(*pLoaded);
        mFrame = frame;
        for (auto& saved : mStates)
        {
            saved.first = -1;
        }
        mRollbackTo = -1;
    }
    else
    {
        mStates[(std::size_t)frame % STATE_RING].first = frame;
        mStates[(std::size_t)frame % STATE_RING].second->assign(*pLoaded);
        mRollbackTo = frame;
    }
    mConfirmedEnd = std::max(mConfirmedEnd, frame);
    advanceConfirmedEnd();
    for (auto& entry : mChecksums)
    {
        if (entry.first < frame)
        {
            entry.first = -1; // Checked against the old copy; no use comparing them now
        }
    }
    mLatestChecked = std::min(mLatestChecked, (frame + CHECK_EVERY - 1) / CHECK_EVERY * CHECK_EVERY - CHECK_EVERY); // Check again from here on
    return true;
}

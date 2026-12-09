#include "MatchNet.h"

#include <algorithm>
#include <cmath>

#include "WireBytes.h"

namespace
{
    void writeInput(wire::Writer& out, const InputFrame& input)
    {
        out.u8((std::uint8_t)input.direction);
        out.u16(input.held);
        out.u16(input.pressed);
        out.u16(input.released);
    }

    InputFrame readInput(wire::Reader& in)
    {
        InputFrame input;
        input.direction = std::clamp((int)in.u8(), 1, 9);
        input.held = in.u16();
        input.pressed = in.u16();
        input.released = in.u16();
        return input;
    }
}

void MatchNet::notePing(Peer& peer, std::uint32_t echo, std::uint16_t held, std::uint32_t nowMs)
{
    if (echo == 0)
    {
        return;
    }
    float sample = (float)(std::uint32_t)(nowMs - echo) - (float)held; // Minus how long they sat on our stamp
    sample = std::max(0.0f, std::min(sample, 5000.0f));
    peer.pingMs = peer.pingMs <= 0.0f ? sample : peer.pingMs * 0.85f + sample * 0.15f;
}

std::vector<std::uint8_t> MatchNet::makeGuestPacket(std::uint32_t nowMs)
{
    Peer& host = mPeers[0];
    const auto& local = mSession.getConfig().local;
    int end = mSession.getLocalEnd();
    int first = std::clamp(host.ack, std::max(0, end - RollbackSession::INPUT_RING / 2), end);
    int count = std::min(MAX_FRAMES_PER_PACKET, end - first);

    wire::Writer out;
    out.u8(GUEST_PACKET);
    out.u32((std::uint32_t)mSession.getConfirmedEnd());
    out.u32((std::uint32_t)first);
    out.u8((std::uint8_t)count);
    out.u8((std::uint8_t)local.size());
    for (int frame = first; frame < first + count; ++frame)
    {
        for (int index = 0; index < (int)local.size(); ++index)
        {
            writeInput(out, mSession.getLocalInput(index, frame));
        }
    }
    out.u32(std::max(1u, nowMs));
    out.u32(host.theirStamp);
    out.u16((std::uint16_t)std::min<std::uint32_t>(65535, host.heard ? nowMs - host.theirStampAt : 0));
    return out.take();
}

bool MatchNet::readHostPacket(const std::uint8_t* pData, std::size_t size, std::uint32_t nowMs)
{
    Peer& host = mPeers[0];
    wire::Reader in(pData, size);
    if (in.u8() != HOST_PACKET)
    {
        return false;
    }
    int hostFrame = (int)in.u32();
    int ack = (int)in.u32();
    int first = (int)in.u32();
    int count = in.u8();
    int players = in.u8();
    if (players != mSession.getConfig().players)
    {
        return false;
    }
    std::vector<RollbackSession::FrameInputs> frames((std::size_t)count);
    for (auto& frame : frames)
    {
        for (int player = 0; player < players; ++player)
        {
            frame[player] = readInput(in);
        }
    }
    int checkFrame = (int)in.u32();
    std::uint32_t checksum = in.u32();
    std::uint32_t stamp = in.u32();
    std::uint32_t echo = in.u32();
    std::uint16_t held = in.u16();
    if (!in.ok())
    {
        return false;
    }

    host.heard = true;
    host.lastHeardMs = nowMs;
    host.ack = std::max(host.ack, ack);
    if (hostFrame >= mHostFrame)
    {
        mHostFrame = hostFrame;
        mHostFrameAt = nowMs;
    }
    if (stamp != 0)
    {
        host.theirStamp = stamp;
        host.theirStampAt = nowMs;
    }
    notePing(host, echo, held, nowMs);
    mSession.receiveConfirmed(first, frames);

    std::uint32_t ours = 0;
    if (checkFrame != -1 && mSession.getChecksum(checkFrame, ours) && ours != checksum && checkFrame > mSnapshotAskedFrame)
    {
        mSnapshotWanted = true;
        mSnapshotAskedFrame = mSession.getFrame(); // Don't ask again until the snapshot has had time to land
    }
    return true;
}

int MatchNet::ticksThisFrame(std::uint32_t nowMs) const
{
    if (!mPeers[0].heard)
    {
        return mSession.canAdvance() ? 1 : 0;
    }
    // Where the host should be by now: its last frame count, plus the time since, plus half a round trip
    float elapsed = (float)(std::uint32_t)(nowMs - mHostFrameAt) + mPeers[0].pingMs / 2.0f;
    float estimate = (float)mHostFrame + std::min(elapsed, 1000.0f) * 60.0f / 1000.0f;
    float drift = (float)mSession.getFrame() - estimate;
    bool frozen = mSession.isFrozen();
    int ticks = 1;
    if (drift > 1.5f && (frozen || drift > 4.0f))
    {
        ticks = 0;
    }
    else if (drift < -1.5f && (frozen || drift < -4.0f))
    {
        ticks = 2;
    }
    return mSession.canAdvance() ? ticks : 0;
}

bool MatchNet::takeSnapshotWanted()
{
    bool wanted = mSnapshotWanted;
    mSnapshotWanted = false;
    return wanted;
}

int MatchNet::addGuest(const std::vector<int>& players)
{
    Peer peer;
    peer.players = players;
    peer.ack = mSession.getConfig().inputDelay;
    mPeers.push_back(peer);
    return (int)mPeers.size() - 1;
}

std::vector<std::uint8_t> MatchNet::makeHostPacket(int guest, std::uint32_t nowMs)
{
    if (guest < 1 || guest >= (int)mPeers.size())
    {
        return {};
    }
    Peer& peer = mPeers[guest];
    int end = mSession.getConfirmedEnd();
    int first = std::clamp(peer.ack, std::max(0, end - RollbackSession::INPUT_RING / 2), end);
    int count = std::min(MAX_FRAMES_PER_PACKET, end - first);
    int ack = 1 << 30;
    for (int player : peer.players)
    {
        ack = std::min(ack, mSession.getReceivedEnd(player));
    }
    int players = mSession.getConfig().players;
    int checkFrame = mSession.getLatestCheckedFrame();
    std::uint32_t checksum = 0;
    if (!mSession.getChecksum(checkFrame, checksum))
    {
        checkFrame = -1;
    }

    wire::Writer out;
    out.u8(HOST_PACKET);
    out.u32((std::uint32_t)mSession.getFrame());
    out.u32((std::uint32_t)(peer.players.empty() ? 0 : ack));
    out.u32((std::uint32_t)first);
    out.u8((std::uint8_t)count);
    out.u8((std::uint8_t)players);
    for (int frame = first; frame < first + count; ++frame)
    {
        RollbackSession::FrameInputs inputs = mSession.getConfirmedInputs(frame);
        for (int player = 0; player < players; ++player)
        {
            writeInput(out, inputs[player]);
        }
    }
    out.u32((std::uint32_t)checkFrame);
    out.u32(checksum);
    out.u32(std::max(1u, nowMs));
    out.u32(peer.theirStamp);
    out.u16((std::uint16_t)std::min<std::uint32_t>(65535, peer.heard ? nowMs - peer.theirStampAt : 0));
    return out.take();
}

bool MatchNet::readGuestPacket(int guest, const std::uint8_t* pData, std::size_t size, std::uint32_t nowMs)
{
    if (guest < 1 || guest >= (int)mPeers.size())
    {
        return false;
    }
    Peer& peer = mPeers[guest];
    wire::Reader in(pData, size);
    if (in.u8() != GUEST_PACKET)
    {
        return false;
    }
    int ack = (int)in.u32();
    int first = (int)in.u32();
    int count = in.u8();
    int locals = in.u8();
    if (locals != (int)peer.players.size())
    {
        return false;
    }
    std::vector<std::vector<InputFrame>> inputs((std::size_t)locals, std::vector<InputFrame>((std::size_t)count));
    for (int frame = 0; frame < count; ++frame)
    {
        for (int index = 0; index < locals; ++index)
        {
            inputs[index][frame] = readInput(in);
        }
    }
    std::uint32_t stamp = in.u32();
    std::uint32_t echo = in.u32();
    std::uint16_t held = in.u16();
    if (!in.ok())
    {
        return false;
    }
    peer.heard = true;
    peer.lastHeardMs = nowMs;
    peer.ack = std::max(peer.ack, ack);
    if (stamp != 0)
    {
        peer.theirStamp = stamp;
        peer.theirStampAt = nowMs;
    }
    notePing(peer, echo, held, nowMs);
    for (int index = 0; index < locals; ++index)
    {
        mSession.receivePlayerInputs(peer.players[index], first, inputs[index]);
    }
    return true;
}

float MatchNet::getPingMs(int guest) const
{
    return guest >= 0 && guest < (int)mPeers.size() ? mPeers[guest].pingMs : 0.0f;
}

std::uint32_t MatchNet::getLastHeardMs(int guest) const
{
    return guest >= 0 && guest < (int)mPeers.size() ? mPeers[guest].lastHeardMs : 0;
}

bool MatchNet::hasHeard(int guest) const
{
    return guest >= 0 && guest < (int)mPeers.size() && mPeers[guest].heard;
}

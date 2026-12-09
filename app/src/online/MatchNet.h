#pragma once

#include <cstdint>
#include <vector>

#include "RollbackSession.h"

// The per-frame input packets of an online match. Each repeats everything not yet acknowledged, so a lost one costs
// nothing, and carries time stamps for the round trip and the host's frame count, so a guest can stay level with it.
class MatchNet
{
public:
    static constexpr int MAX_FRAMES_PER_PACKET = 40;
    static constexpr std::uint8_t GUEST_PACKET = 1;
    static constexpr std::uint8_t HOST_PACKET = 2;

    explicit MatchNet(RollbackSession& session) : mSession(session), mPeers(1) {}

    // Guest
    std::vector<std::uint8_t> makeGuestPacket(std::uint32_t nowMs);
    bool readHostPacket(const std::uint8_t* pData, std::size_t size, std::uint32_t nowMs);
    int ticksThisFrame(std::uint32_t nowMs) const; // 0 to wait for the host, 1, or 2 to catch up
    bool takeSnapshotWanted(); // True once when a checksum from the host didn't match ours
    float getPingMs() const { return getPingMs(0); }

    // Host: each guest and the players it controls; guests are numbered from 1
    int addGuest(const std::vector<int>& players);
    std::vector<std::uint8_t> makeHostPacket(int guest, std::uint32_t nowMs);
    bool readGuestPacket(int guest, const std::uint8_t* pData, std::size_t size, std::uint32_t nowMs);
    float getPingMs(int guest) const;

    // When a packet last came in, for timeouts (a guest's index 0 is the host)
    std::uint32_t getLastHeardMs(int guest = 0) const;
    bool hasHeard(int guest = 0) const;

private:
    struct Peer
    {
        std::vector<int> players;
        int ack = 0; // The first frame they're missing from us
        std::uint32_t theirStamp = 0; // Their latest time stamp, and when it came, to echo back
        std::uint32_t theirStampAt = 0;
        bool heard = false;
        std::uint32_t lastHeardMs = 0;
        float pingMs = 0.0f;
    };

    void notePing(Peer& peer, std::uint32_t echo, std::uint16_t held, std::uint32_t nowMs);

    RollbackSession& mSession;
    std::vector<Peer> mPeers; // A guest's first is the host; the host's first is unused
    int mHostFrame = 0;
    std::uint32_t mHostFrameAt = 0;
    bool mSnapshotWanted = false;
    int mSnapshotAskedFrame = -1000;
};

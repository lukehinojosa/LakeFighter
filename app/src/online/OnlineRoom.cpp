#include "OnlineRoom.h"

#include <algorithm>
#include <random>

#include "WireBytes.h"

namespace
{
    const std::uint8_t kProtocolVersion = 1;
    const double kPingEvery = 0.5;

    std::vector<std::uint8_t> withHeader(std::uint8_t type, const std::vector<std::uint8_t>& body = {})
    {
        std::vector<std::uint8_t> bytes{ type };
        bytes.insert(bytes.end(), body.begin(), body.end());
        return bytes;
    }

    std::string playerLabel(int index)
    {
        return "P" + std::to_string(index + 1);
    }
}

void OnlineRoom::host()
{
    leave();
    mHub.host();
    mState = State::Lobby;
    mDevice = 0;
    mLobby = Lobby{};
    mLobby.addPlayer(0);
    mFailure.clear();
    mWasConnected = true;
}

void OnlineRoom::join(const std::string& code)
{
    leave();
    mHub.join(code);
    mState = State::Connecting;
    mLobby = Lobby{};
    mFailure.clear();
    mWasConnected = false;
}

void OnlineRoom::leave()
{
    if (mHub.isActive())
    {
        std::vector<std::uint8_t> bye = withHeader(Refuse);
        wire::Writer reason;
        reason.text(isHost() ? "The host closed the lobby" : "");
        std::vector<std::uint8_t> text = reason.take();
        bye.insert(bye.end(), text.begin(), text.end());
        broadcast(bye, true);
    }
    mHub.close();
    endMatch();
    mPeers.clear();
    mState = State::Idle;
    mNotice.clear();
}

std::string OnlineRoom::takeNotice()
{
    std::string notice = std::move(mNotice);
    mNotice.clear();
    return notice;
}

void OnlineRoom::failWith(const std::string& reason)
{
    mHub.close();
    endMatch();
    mPeers.clear();
    mFailure = reason;
    mState = State::Failed;
}

void OnlineRoom::sendTo(int device, const std::vector<std::uint8_t>& data, bool reliable)
{
    mHub.send(device, data, reliable);
}

void OnlineRoom::broadcast(const std::vector<std::uint8_t>& data, bool reliable)
{
    if (!isHost())
    {
        sendTo(0, data, reliable);
        return;
    }
    for (const auto& entry : mPeers)
    {
        sendTo(entry.first, data, reliable);
    }
}

void OnlineRoom::lobbyChanged()
{
    if (isHost())
    {
        broadcast(withHeader(LobbyState, mLobby.encode()), true);
    }
}

void OnlineRoom::addLocalPlayer()
{
    if (isHost())
    {
        if (mLobby.addPlayer(0))
        {
            lobbyChanged();
        }
        return;
    }
    sendTo(0, withHeader(AddPlayer), true);
}

void OnlineRoom::removeLocalPlayer()
{
    if (isHost())
    {
        if (mLobby.removePlayer(0))
        {
            lobbyChanged();
        }
        return;
    }
    sendTo(0, withHeader(RemovePlayer), true);
}

void OnlineRoom::dropDevice(int device, const std::string& notice)
{
    std::vector<int> players = mLobby.localPlayers(device);
    mHub.drop(device);
    mPeers.erase(device);
    if (!players.empty())
    {
        mNotice = notice.empty() ? "A player left" : notice;
    }
    if (mState == State::Match)
    {
        returnToLobby(mNotice);
    }
    mLobby.removeDevice(device);
    lobbyChanged();
}

void OnlineRoom::update(double now)
{
    mNow = now;
    mHub.setAccepting(mState == State::Lobby && (int)mLobby.players.size() < Lobby::MAX_PLAYERS,
                      mState == State::Match ? "That lobby is in a match. Try again soon." : "That lobby is full");
    mHub.update(now);
    OnlineHub::Event event;
    while (mHub.poll(event))
    {
        handle(event);
        if (mState == State::Failed || mState == State::Idle)
        {
            return;
        }
    }

    for (auto it = mPeers.begin(); it != mPeers.end();)
    {
        int device = it->first;
        Peer& peer = it->second;
        if (now - peer.lastHeard > TIMEOUT_SECONDS)
        {
            if (!isHost())
            {
                failWith("Lost the connection to the host");
                return;
            }
            ++it;
            dropDevice(device, "A player's connection timed out");
            it = mPeers.upper_bound(device);
            continue;
        }
        if (now - peer.lastPing > kPingEvery)
        {
            peer.lastPing = now;
            wire::Writer out;
            out.u8(Ping);
            out.u32(std::max(1u, nowMs()));
            sendTo(device, out.take(), false);
        }
        ++it;
    }
}

void OnlineRoom::handle(const OnlineHub::Event& event)
{
    switch (event.type)
    {
    case OnlineHub::EventType::Joined:
    {
        Peer peer;
        peer.lastHeard = mNow;
        mPeers[event.device] = peer;
        if (!isHost())
        {
            wire::Writer out;
            out.u8(Hello);
            out.u8(kProtocolVersion);
            sendTo(0, out.take(), true);
        }
        break;
    }
    case OnlineHub::EventType::Left:
        if (isHost())
        {
            dropDevice(event.device, "A player left");
        }
        else
        {
            failWith("Lost the connection to the host");
        }
        break;
    case OnlineHub::EventType::Failed:
        failWith(event.reason);
        break;
    case OnlineHub::EventType::GuestFailed:
        mNotice = "Someone couldn't connect: " + event.reason;
        break;
    case OnlineHub::EventType::Message:
        if (mPeers.count(event.device) > 0)
        {
            mPeers[event.device].lastHeard = mNow;
            handleMessage(event.device, event.data);
        }
        break;
    }
}

void OnlineRoom::handleMessage(int device, const std::vector<std::uint8_t>& data)
{
    if (data.empty())
    {
        return;
    }
    wire::Reader in(data.data() + 1, data.size() - 1);
    std::uint8_t type = data[0];
    Peer& peer = mPeers[device];

    if (type == Ping)
    {
        wire::Writer out;
        out.u8(Pong);
        out.u32(in.u32());
        sendTo(device, out.take(), false);
        return;
    }
    if (type == Pong)
    {
        std::uint32_t stamp = in.u32();
        float sample = std::min(5000.0f, (float)(std::uint32_t)(nowMs() - stamp));
        peer.pingMs = peer.pingMs <= 0.0f ? sample : peer.pingMs * 0.8f + sample * 0.2f;
        return;
    }
    if (type == Refuse)
    {
        if (!isHost())
        {
            std::string reason = in.text();
            failWith(reason.empty() ? "The host closed the lobby" : reason);
        }
        else
        {
            dropDevice(device, "A player left");
        }
        return;
    }

    if (isHost())
    {
        if (type == Hello)
        {
            std::uint8_t version = in.u8();
            std::string problem;
            if (version != kProtocolVersion)
            {
                problem = "That lobby runs a different version of the game";
            }
            else if (mState != State::Lobby)
            {
                problem = "That lobby is in a match. Try again soon.";
            }
            else if (!mLobby.addPlayer(device))
            {
                problem = "That lobby is full";
            }
            if (!problem.empty())
            {
                wire::Writer out;
                out.u8(Refuse);
                out.text(problem);
                sendTo(device, out.take(), true);
                mHub.drop(device);
                mPeers.erase(device);
                return;
            }
            peer.welcomed = true;
            wire::Writer out;
            out.u8(Welcome);
            out.u8((std::uint8_t)device);
            sendTo(device, out.take(), true);
            lobbyChanged();
            mNotice = playerLabel(mLobby.localPlayers(device).front()) + " joined";
        }
        else if (type == AddPlayer && mState == State::Lobby)
        {
            if (mLobby.addPlayer(device))
            {
                lobbyChanged();
            }
        }
        else if (type == RemovePlayer && mState == State::Lobby)
        {
            if (mLobby.removePlayer(device))
            {
                lobbyChanged();
            }
        }
        else if (type == WantSnapshot && mState == State::Match && mpSession)
        {
            int frame = 0;
            std::vector<std::uint8_t> snapshot = mpSession->makeSnapshot(frame);
            if (!snapshot.empty())
            {
                wire::Writer out;
                out.u8(Snapshot);
                out.u8(mMatchNumber);
                out.u32((std::uint32_t)frame);
                out.bytes(snapshot);
                sendTo(device, out.take(), true);
                ++mResyncs;
            }
        }
        else if (type == MatchPacket && mState == State::Match && mpNet && in.u8() == mMatchNumber)
        {
            mpNet->readGuestPacket(peer.netIndex, data.data() + 2, data.size() - 2, nowMs());
        }
        return;
    }

    if (type == Welcome)
    {
        mDevice = in.u8();
        mState = State::Lobby;
        mWasConnected = true;
    }
    else if (type == LobbyState)
    {
        std::optional<Lobby> lobby = Lobby::decode(data.data() + 1, data.size() - 1);
        if (lobby)
        {
            mLobby = *lobby;
        }
    }
    else if (type == Start)
    {
        mMatchNumber = in.u8();
        std::optional<Lobby> lobby = Lobby::decode(data.data() + 2, data.size() - 2);
        if (lobby)
        {
            mLobby = *lobby;
            beginMatch(mLobby);
        }
    }
    else if (type == ToLobby)
    {
        std::string reason = in.text();
        endMatch();
        mState = State::Lobby;
        if (!reason.empty())
        {
            mNotice = reason;
        }
    }
    else if (type == Snapshot && mState == State::Match && mpSession)
    {
        std::uint8_t number = in.u8();
        int frame = (int)in.u32();
        std::vector<std::uint8_t> snapshot = in.bytes();
        if (in.ok() && number == mMatchNumber)
        {
            mpSession->loadSnapshot(frame, snapshot);
        }
    }
    else if (type == MatchPacket && mState == State::Match && mpNet && in.u8() == mMatchNumber)
    {
        mpNet->readHostPacket(data.data() + 2, data.size() - 2, nowMs());
        if (mpNet->takeSnapshotWanted())
        {
            sendTo(0, withHeader(WantSnapshot), true);
            ++mResyncs;
        }
    }
}

void OnlineRoom::setArcadeData(const ArcadeData* pArcade)
{
    mpArcade = pArcade;
    mArcadeEnemies = pArcade != nullptr ? pArcade->enemyLookup() : std::map<std::string, const CharacterData*>{};
}

bool OnlineRoom::startMatch()
{
    if (!isHost() || mState != State::Lobby || !mLobby.canStart() || (mLobby.arcade && getStageCount() == 0))
    {
        return false;
    }
    ++mMatchNumber;
    beginMatch(mLobby);
    std::vector<std::uint8_t> start{ Start, mMatchNumber };
    std::vector<std::uint8_t> lobby = mLobby.encode();
    start.insert(start.end(), lobby.begin(), lobby.end());
    broadcast(start, true);
    return true;
}

void OnlineRoom::beginMatch(const Lobby& lobby)
{
    std::unique_ptr<RollbackGame> pGame;
    if (lobby.arcade && mpArcade != nullptr && !mpArcade->stages.empty())
    {
        std::vector<const CharacterData*> players(lobby.players.size(), &mpArcade->player);
        int stage = std::clamp(lobby.stage, 0, (int)mpArcade->stages.size() - 1);
        unsigned seed = 1u + 7919u * mMatchNumber; // The same on every machine
        pGame = std::make_unique<RollbackGameOf<ArcadeRun>>(ArcadeRun(players, mpArcade->stages, mArcadeEnemies, stage, seed));
    }
    else
    {
        std::vector<const CharacterData*> fighters(lobby.players.size(), &mFighter);
        VersusMatch match(fighters, lobby.teams(), lobby.rules());
        match.start();
        pGame = std::make_unique<RollbackGameOf<VersusMatch>>(match);
    }
    RollbackSession::Config config;
    config.players = (int)lobby.players.size();
    config.local = lobby.localPlayers(mDevice);
    config.host = isHost();
    config.inputDelay = INPUT_DELAY;
    mpSession = std::make_unique<RollbackSession>(std::move(pGame), config);
    mpNet = std::make_unique<MatchNet>(*mpSession);
    if (isHost())
    {
        for (auto& entry : mPeers)
        {
            entry.second.netIndex = mpNet->addGuest(lobby.localPlayers(entry.first));
        }
    }
    mResultsFrom = -1;
    mWaiting = false;
    mState = State::Match;
}

void OnlineRoom::endMatch()
{
    mpNet.reset();
    mpSession.reset();
    mWaiting = false;
}

void OnlineRoom::returnToLobby(const std::string& reason)
{
    if (!isHost())
    {
        return;
    }
    wire::Writer out;
    out.u8(ToLobby);
    out.text(reason);
    broadcast(out.take(), true);
    endMatch();
    mState = State::Lobby;
}

void OnlineRoom::stepMatch(const std::vector<InputFrame>& localInputs)
{
    if (mState != State::Match || !mpSession)
    {
        return;
    }
    RollbackSession& session = *mpSession;
    std::uint32_t now = nowMs();
    int ticks = isHost() ? 1 : mpNet->ticksThisFrame(now);
    mWaiting = ticks == 0;
    for (int tick = 0; tick < ticks && session.canAdvance(); ++tick)
    {
        std::vector<InputFrame> inputs = localInputs;
        if (tick > 0)
        {
            for (InputFrame& input : inputs)
            {
                input.pressed = 0; // A doubled step holds the buttons without pressing them again
                input.released = 0;
            }
        }
        session.setLocalInputs(inputs);
        session.advance();
    }

    if (isHost())
    {
        for (auto& entry : mPeers)
        {
            std::vector<std::uint8_t> packet{ MatchPacket, mMatchNumber };
            std::vector<std::uint8_t> body = mpNet->makeHostPacket(entry.second.netIndex, now);
            packet.insert(packet.end(), body.begin(), body.end());
            sendTo(entry.first, packet, false);
        }
        if (session.isOver() && session.getConfirmedEnd() >= session.getFrame() - 1)
        {
            if (mResultsFrom < 0)
            {
                mResultsFrom = session.getFrame();
            }
            if (session.getFrame() - mResultsFrom > (getArcade() != nullptr ? ARCADE_RESULTS_FRAMES : RESULTS_FRAMES))
            {
                returnToLobby("");
            }
        }
        return;
    }
    std::vector<std::uint8_t> packet{ MatchPacket, mMatchNumber };
    std::vector<std::uint8_t> body = mpNet->makeGuestPacket(now);
    packet.insert(packet.end(), body.begin(), body.end());
    sendTo(0, packet, false);
}

float OnlineRoom::getPingMs() const
{
    float slowest = 0.0f;
    for (const auto& entry : mPeers)
    {
        float ping = entry.second.pingMs;
        if (mpNet)
        {
            ping = mpNet->getPingMs(isHost() ? entry.second.netIndex : 0);
        }
        slowest = std::max(slowest, ping);
    }
    return slowest;
}

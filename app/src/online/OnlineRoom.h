#pragma once

#include <array>
#include <cstdint>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include "../stage/ArcadeData.h"
#include "ArcadeRun.h"
#include "Lobby.h"
#include "MatchNet.h"
#include "OnlineHub.h"
#include "RollbackSession.h"

// An online lobby and its matches over the hub's links. The host owns the lobby and every match's settled inputs;
// guests send requests and inputs. Lobby messages use the sure channel, inputs and pings the fast one.
class OnlineRoom
{
public:
    enum class State
    {
        Idle,
        Connecting, // Guest: finding the host, or waiting to be let in
        Lobby,
        Match,
        Failed
    };

    static constexpr int INPUT_DELAY = 2;
    static constexpr double TIMEOUT_SECONDS = 8.0;
    static constexpr int RESULTS_FRAMES = 330; // How long the results show before everyone goes back to the lobby
    static constexpr int ARCADE_RESULTS_FRAMES = 600; // Long enough for the ending's count

    explicit OnlineRoom(const CharacterData& fighter) : mFighter(fighter) {}

    // What an arcade run is played with; without it the lobby can't start one
    void setArcadeData(const ArcadeData* pArcade);
    int getStageCount() const { return mpArcade != nullptr ? (int)mpArcade->stages.size() : 0; }

    void host();
    void join(const std::string& code);
    void leave();

    // Every frame: handles the network and keeps time for timeouts
    void update(double now);

    // Every fixed step of a match, with this device's players' inputs
    void stepMatch(const std::vector<InputFrame>& localInputs);

    State getState() const { return mState; }
    bool isHost() const { return mHub.isHost(); }
    int getDevice() const { return mDevice; }
    const std::string& getCode() const { return mHub.getCode(); }
    const OnlineHub& getHub() const { return mHub; }
    const std::string& getFailure() const { return mFailure; }
    bool wasConnected() const { return mWasConnected; } // Whether the failure came after making it into the lobby
    std::string takeNotice();

    const Lobby& getLobby() const { return mLobby; }
    int getLocalCount() const { return mLobby.countOnDevice(mDevice); }

    // Host: change the lobby, then call lobbyChanged to send it out
    Lobby& editLobby() { return mLobby; }
    void lobbyChanged();
    bool startMatch();

    void addLocalPlayer();
    void removeLocalPlayer();

    const VersusMatch* getMatch() const { return mpSession ? mpSession->getGame<VersusMatch>() : nullptr; }
    const ArcadeRun* getArcade() const { return mpSession ? mpSession->getGame<ArcadeRun>() : nullptr; }
    ArcadeRun* getArcadeForSounds() { return mpSession ? mpSession->getGameForSounds<ArcadeRun>() : nullptr; }
    const RollbackSession* getSession() const { return mpSession.get(); }
    VersusMatch* getMatchForSounds() { return mpSession ? mpSession->getGameForSounds<VersusMatch>() : nullptr; }
    std::vector<int> getMyPlayers() const { return mLobby.localPlayers(mDevice); }
    float getPingMs() const; // Guest: to the host. Host: the slowest guest.
    bool isWaiting() const { return mWaiting; } // A guest held up by the host, for a "waiting" sign
    int getResyncs() const { return mResyncs; } // Snapshots asked for or sent because two copies of a match differed

private:
    enum Message : std::uint8_t
    {
        Hello = 1,
        Welcome,
        LobbyState,
        AddPlayer,
        RemovePlayer,
        Start,
        ToLobby,
        WantSnapshot,
        Snapshot,
        Refuse,
        Ping = 20,
        Pong,
        MatchPacket = 30
    };

    struct Peer
    {
        double lastHeard = 0.0;
        double lastPing = 0.0;
        float pingMs = 0.0f;
        int netIndex = 0;
        bool welcomed = false;
    };

    void handle(const OnlineHub::Event& event);
    void handleMessage(int device, const std::vector<std::uint8_t>& data);
    void sendTo(int device, const std::vector<std::uint8_t>& data, bool reliable);
    void broadcast(const std::vector<std::uint8_t>& data, bool reliable);
    void dropDevice(int device, const std::string& notice);
    void beginMatch(const Lobby& lobby);
    void endMatch();
    void returnToLobby(const std::string& reason);
    void failWith(const std::string& reason);
    std::uint32_t nowMs() const { return (std::uint32_t)(mNow * 1000.0); }

    const CharacterData& mFighter;
    const ArcadeData* mpArcade = nullptr;
    std::map<std::string, const CharacterData*> mArcadeEnemies;
    OnlineHub mHub;
    State mState = State::Idle;
    Lobby mLobby;
    int mDevice = 0;
    std::map<int, Peer> mPeers; // Host: each guest device. Guest: just the host, as 0.
    std::unique_ptr<RollbackSession> mpSession;
    std::unique_ptr<MatchNet> mpNet;
    std::uint8_t mMatchNumber = 0;
    int mResultsFrom = -1;
    int mResyncs = 0;
    bool mWasConnected = false;
    bool mWaiting = false;
    double mNow = 0.0;
    std::string mFailure;
    std::string mNotice;
};

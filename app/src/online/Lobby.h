#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "../versus/VersusMatch.h"

// Who is in an online lobby and how the match will be played. The host keeps the real one and sends a copy to every
// guest whenever it changes; a guest only ever shows its copy and asks the host for changes.
struct LobbyPlayer
{
    std::uint8_t device = 0; // 0 is the host
    std::uint8_t local = 0; // Which of that device's players: 0 or 1
    std::uint8_t team = 0;
};

struct Lobby
{
    static constexpr int MAX_PLAYERS = 4;
    static constexpr int MAX_ARCADE_PLAYERS = 2;
    static constexpr int MAX_LOCAL = 2;
    static constexpr int MAX_LIVES = 9;
    static constexpr int TIME_CHOICES[] = { 60, 99, 120, 180, 300, 0 }; // Seconds, 0 for no limit

    std::vector<LobbyPlayer> players;
    bool twoOnTwo = false;
    bool arcade = false; // The arcade run together instead of a versus match
    int stage = 0; // Where an arcade run starts
    int lives = 3;
    int seconds = 99;

    int neededPlayers() const { return arcade ? 1 : (twoOnTwo ? 4 : 2); }
    int maxPlayers() const { return arcade ? MAX_ARCADE_PLAYERS : MAX_PLAYERS; }
    int countOnDevice(int device) const;
    int countOnTeam(int team) const;
    bool hasDevice(int device) const { return countOnDevice(device) > 0; }

    // Each returns false and changes nothing when it isn't allowed
    bool addPlayer(int device);
    bool removePlayer(int device); // Takes away that device's second player
    void removeDevice(int device);
    bool setTeam(int index, int team);
    void randomizeTeams(std::uint32_t seed);
    void setTwoOnTwo(bool twoOnTwo);
    void setArcade(bool arcade);
    void setStage(int stage, int stageCount);
    void stepLives(int delta);
    void stepTime(int delta);

    bool canStart() const; // The right number of players, split evenly
    std::string startProblem() const; // Why not, for the host's screen

    MatchRules rules() const;
    std::vector<int> teams() const;
    std::vector<int> localPlayers(int device) const; // Match indices of a device's players, in local order

    std::vector<std::uint8_t> encode() const;
    static std::optional<Lobby> decode(const std::uint8_t* pData, std::size_t size);
};

#include "Lobby.h"

#include <algorithm>
#include <random>

#include "WireBytes.h"

int Lobby::countOnDevice(int device) const
{
    return (int)std::count_if(players.begin(), players.end(), [device](const LobbyPlayer& player) { return player.device == device; });
}

int Lobby::countOnTeam(int team) const
{
    return (int)std::count_if(players.begin(), players.end(), [team](const LobbyPlayer& player) { return player.team == team; });
}

bool Lobby::addPlayer(int device)
{
    int onDevice = countOnDevice(device);
    if ((int)players.size() >= maxPlayers() || onDevice >= MAX_LOCAL || device < 0 || device > 255)
    {
        return false;
    }
    LobbyPlayer player;
    player.device = (std::uint8_t)device;
    player.local = (std::uint8_t)onDevice;
    player.team = countOnTeam(0) <= countOnTeam(1) ? 0 : 1;
    players.push_back(player);
    return true;
}

bool Lobby::removePlayer(int device)
{
    for (auto it = players.begin(); it != players.end(); ++it)
    {
        if (it->device == device && it->local == 1)
        {
            players.erase(it);
            return true;
        }
    }
    return false;
}

void Lobby::removeDevice(int device)
{
    players.erase(std::remove_if(players.begin(), players.end(), [device](const LobbyPlayer& player) { return player.device == device; }), players.end());
}

bool Lobby::setTeam(int index, int team)
{
    if (index < 0 || index >= (int)players.size() || team < 0 || team > 1)
    {
        return false;
    }
    players[index].team = (std::uint8_t)team;
    return true;
}

void Lobby::randomizeTeams(std::uint32_t seed)
{
    std::vector<int> order(players.size());
    for (int index = 0; index < (int)order.size(); ++index)
    {
        order[index] = index;
    }
    std::mt19937 random(seed);
    std::shuffle(order.begin(), order.end(), random);
    for (int slot = 0; slot < (int)order.size(); ++slot)
    {
        players[order[slot]].team = (std::uint8_t)(slot % 2);
    }
}

void Lobby::setTwoOnTwo(bool value)
{
    twoOnTwo = value;
}

void Lobby::setArcade(bool value)
{
    arcade = value;
}

void Lobby::setStage(int value, int stageCount)
{
    stage = std::clamp(value, 0, std::max(0, stageCount - 1));
}

void Lobby::stepLives(int delta)
{
    lives = std::clamp(lives + delta, 1, MAX_LIVES);
}

void Lobby::stepTime(int delta)
{
    const int count = (int)(sizeof(TIME_CHOICES) / sizeof(TIME_CHOICES[0]));
    int at = 0;
    for (int index = 0; index < count; ++index)
    {
        if (TIME_CHOICES[index] == seconds)
        {
            at = index;
        }
    }
    seconds = TIME_CHOICES[(at + delta % count + count) % count];
}

bool Lobby::canStart() const
{
    return startProblem().empty();
}

std::string Lobby::startProblem() const
{
    if (arcade)
    {
        return (int)players.size() > MAX_ARCADE_PLAYERS ? "Arcade is for 1 or 2 players" : "";
    }
    int needed = neededPlayers();
    if ((int)players.size() < needed)
    {
        int missing = needed - (int)players.size();
        return "Waiting for " + std::to_string(missing) + (missing == 1 ? " more player" : " more players");
    }
    if ((int)players.size() > needed)
    {
        return twoOnTwo ? "Too many players" : "1v1 needs exactly 2 players";
    }
    if (countOnTeam(0) != countOnTeam(1))
    {
        return "Teams need to be even";
    }
    return "";
}

MatchRules Lobby::rules() const
{
    MatchRules rules;
    rules.mode = MatchRules::Mode::Lives;
    rules.lives = lives;
    rules.seconds = seconds;
    return rules;
}

std::vector<int> Lobby::teams() const
{
    std::vector<int> result;
    for (const LobbyPlayer& player : players)
    {
        result.push_back(player.team);
    }
    return result;
}

std::vector<int> Lobby::localPlayers(int device) const
{
    std::vector<int> result;
    for (int local = 0; local < MAX_LOCAL; ++local)
    {
        for (int index = 0; index < (int)players.size(); ++index)
        {
            if (players[index].device == device && players[index].local == local)
            {
                result.push_back(index);
            }
        }
    }
    return result;
}

std::vector<std::uint8_t> Lobby::encode() const
{
    wire::Writer out;
    out.u8((std::uint8_t)((twoOnTwo ? 1 : 0) | (arcade ? 2 : 0)));
    out.u8((std::uint8_t)stage);
    out.u8((std::uint8_t)lives);
    out.u16((std::uint16_t)seconds);
    out.u8((std::uint8_t)players.size());
    for (const LobbyPlayer& player : players)
    {
        out.u8(player.device);
        out.u8(player.local);
        out.u8(player.team);
    }
    return out.take();
}

std::optional<Lobby> Lobby::decode(const std::uint8_t* pData, std::size_t size)
{
    wire::Reader in(pData, size);
    Lobby lobby;
    std::uint8_t mode = in.u8();
    lobby.twoOnTwo = (mode & 1) != 0;
    lobby.arcade = (mode & 2) != 0;
    lobby.stage = in.u8();
    lobby.lives = std::clamp((int)in.u8(), 1, MAX_LIVES);
    lobby.seconds = in.u16();
    int count = in.u8();
    if (count > MAX_PLAYERS)
    {
        return std::nullopt;
    }
    for (int index = 0; index < count; ++index)
    {
        LobbyPlayer player;
        player.device = in.u8();
        player.local = (std::uint8_t)std::min<int>(in.u8(), MAX_LOCAL - 1);
        player.team = (std::uint8_t)std::min<int>(in.u8(), 1);
        lobby.players.push_back(player);
    }
    if (!in.ok())
    {
        return std::nullopt;
    }
    return lobby;
}

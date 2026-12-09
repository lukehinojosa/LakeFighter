#include <doctest/doctest.h>

#include <cstdint>
#include <deque>
#include <memory>
#include <random>
#include <string>
#include <vector>

#include "combat/MoveData.h"
#include "online/Lobby.h"
#include "online/MatchNet.h"
#include "online/RollbackSession.h"
#include "online/WireBytes.h"
#include "versus/VersusMatch.h"

namespace
{
    CharacterData loadFighter()
    {
        CharacterData data;
        std::string error = loadCharacterFile(std::string(LAKE_CONFIG_DIR) + "/characters/lampsilis.yaml", data);
        INFO(error);
        REQUIRE(error.empty());
        return data;
    }

    // Each player mashes a different pattern, so there is plenty for predictions to get wrong
    InputFrame scripted(int frame, int player)
    {
        unsigned seed = (unsigned)(frame / 5) * 2654435761u + (unsigned)player * 40503u;
        seed ^= seed >> 13;
        InputFrame input;
        input.direction = 1 + (int)(seed % 9);
        if (frame % 5 == 0)
        {
            Button button = (Button)((seed >> 4) % 6);
            input.held = maskOf(button);
            input.pressed = maskOf(button);
        }
        return input;
    }

    // One direction of a connection: packets arrive late, out of order, or not at all
    struct Wire
    {
        struct Packet
        {
            std::uint32_t arrive;
            std::vector<std::uint8_t> bytes;
        };

        std::uint32_t latencyMs = 0;
        std::uint32_t jitterMs = 0;
        int lossPercent = 0;
        std::mt19937 random{ 7 };
        std::vector<Packet> inFlight;

        void send(std::vector<std::uint8_t> bytes, std::uint32_t now)
        {
            if ((int)(random() % 100) < lossPercent)
            {
                return;
            }
            std::uint32_t jitter = jitterMs > 0 ? random() % jitterMs : 0;
            inFlight.push_back({ now + latencyMs + jitter, std::move(bytes) });
        }

        std::vector<std::vector<std::uint8_t>> receive(std::uint32_t now)
        {
            std::vector<std::vector<std::uint8_t>> arrived;
            for (auto it = inFlight.begin(); it != inFlight.end();)
            {
                if (it->arrive <= now)
                {
                    arrived.push_back(std::move(it->bytes));
                    it = inFlight.erase(it);
                }
                else
                {
                    ++it;
                }
            }
            return arrived;
        }
    };

    struct Machine
    {
        std::unique_ptr<RollbackSession> pSession;
        std::unique_ptr<MatchNet> pNet;
        Wire out;
        int snapshotsWanted = 0;
    };

    struct OnlineMatch
    {
        CharacterData fighter = loadFighter();
        std::vector<Machine> machines; // 0 is the host
        std::uint32_t nowMs = 0;

        OnlineMatch(int players, const std::vector<std::vector<int>>& locals, std::uint32_t latencyMs, std::uint32_t jitterMs, int lossPercent)
        {
            MatchRules rules;
            rules.mode = MatchRules::Mode::Lives;
            rules.lives = 2;
            std::vector<int> teams = players == 4 ? std::vector<int>{ 0, 0, 1, 1 } : std::vector<int>{ 0, 1 };
            VersusMatch match(std::vector<const CharacterData*>(players, &fighter), teams, rules);
            machines.resize(locals.size());
            for (int index = 0; index < (int)locals.size(); ++index)
            {
                RollbackSession::Config config;
                config.players = players;
                config.local = locals[index];
                config.host = index == 0;
                machines[index].pSession = std::make_unique<RollbackSession>(match, config);
                machines[index].pNet = std::make_unique<MatchNet>(*machines[index].pSession);
                machines[index].out.latencyMs = latencyMs;
                machines[index].out.jitterMs = jitterMs;
                machines[index].out.lossPercent = lossPercent;
                machines[index].out.random.seed(11 + index);
            }
            for (int guest = 1; guest < (int)locals.size(); ++guest)
            {
                machines[0].pNet->addGuest(locals[guest]);
            }
        }

        void tickMachine(Machine& machine, int ticks)
        {
            RollbackSession& session = *machine.pSession;
            for (int tick = 0; tick < ticks && session.canAdvance(); ++tick)
            {
                std::vector<InputFrame> inputs;
                for (int player : session.getConfig().local)
                {
                    inputs.push_back(scripted(session.getLocalEnd(), player));
                }
                session.setLocalInputs(inputs);
                session.advance();
            }
        }

        void frame()
        {
            nowMs += 16;
            Machine& host = machines[0];
            for (int guest = 1; guest < (int)machines.size(); ++guest)
            {
                for (auto& bytes : machines[guest].out.receive(nowMs))
                {
                    host.pNet->readGuestPacket(guest, bytes.data(), bytes.size(), nowMs);
                }
            }
            tickMachine(host, 1);
            for (int guest = 1; guest < (int)machines.size(); ++guest)
            {
                // The host's outgoing wire is shared, so each packet starts with who it's for
                std::vector<std::uint8_t> bytes = host.pNet->makeHostPacket(guest, nowMs);
                bytes.insert(bytes.begin(), (std::uint8_t)guest);
                host.out.send(std::move(bytes), nowMs);
            }
            for (auto& bytes : host.out.receive(nowMs))
            {
                Machine& guest = machines[bytes[0]];
                guest.pNet->readHostPacket(bytes.data() + 1, bytes.size() - 1, nowMs);
                if (guest.pNet->takeSnapshotWanted())
                {
                    ++guest.snapshotsWanted;
                }
            }
            for (int guest = 1; guest < (int)machines.size(); ++guest)
            {
                Machine& machine = machines[guest];
                tickMachine(machine, machine.pNet->ticksThisFrame(nowMs));
                machine.out.send(machine.pNet->makeGuestPacket(nowMs), nowMs);
            }
        }
    };

    // Every checksum both copies took must agree
    int compareChecksums(const RollbackSession& host, const RollbackSession& guest)
    {
        int compared = 0;
        for (int frame = 0; frame <= std::min(host.getLatestCheckedFrame(), guest.getLatestCheckedFrame()); frame += RollbackSession::CHECK_EVERY)
        {
            std::uint32_t a = 0;
            std::uint32_t b = 0;
            if (host.getChecksum(frame, a) && guest.getChecksum(frame, b))
            {
                INFO("frame " << frame);
                CHECK(a == b);
                ++compared;
            }
        }
        return compared;
    }
}

TEST_CASE("Wire bytes read back what was written, and a short message reads as not ok")
{
    wire::Writer out;
    out.u8(200);
    out.u16(54321);
    out.u32(4000000000u);
    out.text("LAKE");
    out.bytes({ 1, 2, 3 });
    std::vector<std::uint8_t> bytes = out.take();
    wire::Reader in(bytes.data(), bytes.size());
    CHECK(in.u8() == 200);
    CHECK(in.u16() == 54321);
    CHECK(in.u32() == 4000000000u);
    CHECK(in.text() == "LAKE");
    CHECK(in.bytes() == std::vector<std::uint8_t>{ 1, 2, 3 });
    CHECK(in.ok());
    CHECK(in.atEnd());
    wire::Reader shortIn(bytes.data(), 5);
    shortIn.u8();
    shortIn.u16();
    shortIn.u32();
    CHECK_FALSE(shortIn.ok());
}

TEST_CASE("A lobby holds up to two players a device and four in all, and starts only when even")
{
    Lobby lobby;
    CHECK(lobby.addPlayer(0));
    CHECK(lobby.addPlayer(0));
    CHECK_FALSE(lobby.addPlayer(0));
    CHECK(lobby.canStart()); // Two on the host's device can play one on one
    CHECK(lobby.players[0].team != lobby.players[1].team);
    CHECK(lobby.addPlayer(1));
    CHECK_FALSE(lobby.canStart());
    lobby.setTwoOnTwo(true);
    CHECK_FALSE(lobby.canStart());
    CHECK(lobby.addPlayer(2));
    CHECK_FALSE(lobby.addPlayer(3));
    CHECK(lobby.canStart());
    lobby.setTeam(0, 1);
    CHECK(lobby.startProblem() == "Teams need to be even");
    lobby.randomizeTeams(1234);
    CHECK(lobby.canStart());
    CHECK(lobby.localPlayers(0) == std::vector<int>{ 0, 1 });
    CHECK(lobby.localPlayers(1) == std::vector<int>{ 2 });

    lobby.removeDevice(1);
    CHECK(lobby.players.size() == 3);
    CHECK_FALSE(lobby.removePlayer(2)); // A device's only player stays until it leaves
    CHECK(lobby.removePlayer(0));

    lobby.seconds = 99;
    lobby.stepTime(-1);
    CHECK(lobby.seconds == 60);
    lobby.stepTime(-1);
    CHECK(lobby.seconds == 0);
    lobby.stepLives(20);
    CHECK(lobby.lives == Lobby::MAX_LIVES);

    std::vector<std::uint8_t> bytes = lobby.encode();
    std::optional<Lobby> copy = Lobby::decode(bytes.data(), bytes.size());
    REQUIRE(copy.has_value());
    CHECK(copy->encode() == bytes);
    CHECK_FALSE(Lobby::decode(bytes.data(), 3).has_value());
}

TEST_CASE("Online copies of a match stay identical over a slow, lossy connection")
{
    OnlineMatch online(2, { { 0 }, { 1 } }, 60, 30, 15);
    for (int frame = 0; frame < 1500; ++frame)
    {
        online.frame();
    }
    const RollbackSession& host = *online.machines[0].pSession;
    const RollbackSession& guest = *online.machines[1].pSession;
    CHECK(host.getFrame() > 1400);
    CHECK(std::abs(host.getFrame() - guest.getFrame()) < 10);
    CHECK(guest.getRollbackFrames() > 0);
    CHECK(compareChecksums(host, guest) > 30);
    CHECK(online.machines[1].snapshotsWanted == 0);
    CHECK(online.machines[0].pNet->getPingMs(1) > 80.0f);
}

TEST_CASE("Four players on three devices stay in step, two of them on the host")
{
    OnlineMatch online(4, { { 0, 2 }, { 1 }, { 3 } }, 40, 20, 10);
    for (int frame = 0; frame < 1200; ++frame)
    {
        online.frame();
    }
    for (int guest = 1; guest < 3; ++guest)
    {
        INFO("guest " << guest);
        CHECK(compareChecksums(*online.machines[0].pSession, *online.machines[guest].pSession) > 20);
        CHECK(online.machines[guest].snapshotsWanted == 0);
    }
}

TEST_CASE("A guest that can't hear the host waits instead of guessing forever, then catches up")
{
    OnlineMatch online(2, { { 0 }, { 1 } }, 30, 0, 0);
    for (int frame = 0; frame < 200; ++frame)
    {
        online.frame();
    }
    online.machines[0].out.lossPercent = 100;
    for (int frame = 0; frame < 120; ++frame)
    {
        online.frame();
    }
    const RollbackSession& guest = *online.machines[1].pSession;
    CHECK(guest.getFrame() - guest.getConfirmedEnd() <= guest.getConfig().maxRollback);
    online.machines[0].out.lossPercent = 0;
    for (int frame = 0; frame < 300; ++frame)
    {
        online.frame();
    }
    CHECK(std::abs(online.machines[0].pSession->getFrame() - guest.getFrame()) < 10);
    CHECK(compareChecksums(*online.machines[0].pSession, guest) > 10);
}

TEST_CASE("A guest whose copy drifted asks for a snapshot and matches again after loading it")
{
    OnlineMatch online(2, { { 0 }, { 1 } }, 30, 0, 0);
    for (int frame = 0; frame < 200; ++frame)
    {
        online.frame();
    }
    // Knock the guest's copy out of line by loading a snapshot of a different moment
    RollbackSession& guest = *online.machines[1].pSession;
    RollbackSession& host = *online.machines[0].pSession;
    VersusMatch other = host.getMatch();
    for (int tick = 0; tick < 30; ++tick)
    {
        other.tick(scripted(tick, 0), scripted(tick, 1));
    }
    int guestFrame = 0;
    guest.makeSnapshot(guestFrame);
    REQUIRE(guest.loadSnapshot(guestFrame, other.saveState()));
    for (int frame = 0; frame < 120 && online.machines[1].snapshotsWanted == 0; ++frame)
    {
        online.frame();
    }
    REQUIRE(online.machines[1].snapshotsWanted == 1);

    int frame = 0;
    std::vector<std::uint8_t> snapshot = host.makeSnapshot(frame);
    REQUIRE_FALSE(snapshot.empty());
    CHECK(snapshot.size() < 60000); // Small enough for one data channel message
    REQUIRE(guest.loadSnapshot(frame, snapshot));
    for (int step = 0; step < 200; ++step)
    {
        online.frame();
    }
    int afterFrame = frame + RollbackSession::CHECK_EVERY;
    int compared = 0;
    for (int check = (afterFrame / RollbackSession::CHECK_EVERY + 1) * RollbackSession::CHECK_EVERY; check <= guest.getLatestCheckedFrame(); check += RollbackSession::CHECK_EVERY)
    {
        std::uint32_t a = 0;
        std::uint32_t b = 0;
        if (host.getChecksum(check, a) && guest.getChecksum(check, b))
        {
            CHECK(a == b);
            ++compared;
        }
    }
    CHECK(compared > 2);
}

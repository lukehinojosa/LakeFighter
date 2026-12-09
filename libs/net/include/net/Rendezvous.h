#pragma once

#include <cstdint>
#include <deque>
#include <memory>
#include <random>
#include <string>
#include <unordered_set>
#include <vector>

#include "WebSocket.h"

namespace net
{
    // Carries the handshake for a PeerLink with no server of our own: every message goes out on several free public MQTT
    // brokers and the PeerJS server at once, and copies are dropped. The host listens as "host"; call update() each frame.
    class Rendezvous
    {
    public:
        struct Message
        {
            std::string from;
            std::string text;
        };

        Rendezvous();
        ~Rendezvous();

        Rendezvous(const Rendezvous&) = delete;
        Rendezvous& operator=(const Rendezvous&) = delete;

        void listen(const std::string& code, const std::string& id);
        void send(const std::string& to, const std::string& text);
        void close();

        // now is in seconds, from any steady clock; it paces pings and reconnects
        void update(double now);
        bool poll(Message& outMessage);

        int getConnectedCount() const; // Relays up and listening
        int getRelayCount() const;
        std::string makeId(); // Random letters, for a joiner's id or a message's

        static const char* const CODE_LETTERS; // Codes use these, leaving out 0, O, 1 and I, which are easy to misread
        std::string makeCode(int length = 6);

        struct Relay;

    private:
        void deliver(const std::string& envelope);
        void deliverChecked(const std::string& envelope);

        std::vector<std::unique_ptr<Relay>> mRelays;
        std::string mCode;
        std::string mId;
        std::deque<Message> mInbox;
        std::unordered_set<std::string> mSeen;
        std::deque<std::string> mSeenOrder;
        std::mt19937_64 mRandom;
    };
}

#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace net
{
    enum class PeerEventType
    {
        DESCRIPTION, // The local offer or answer is ready to hand to the other side, candidates and all
        OPENED, // Both channels are open
        MESSAGE,
        CLOSED,
        FAILED
    };

    struct PeerEvent
    {
        PeerEventType type = PeerEventType::CLOSED;
        std::string text; // DESCRIPTION's offer or answer, or FAILED's reason
        std::vector<std::uint8_t> data; // MESSAGE's bytes
        bool reliable = false; // Which channel a MESSAGE came on
    };

    // A direct WebRTC link to one other player, on desktop or the web, with a fast channel that may drop messages and
    // a sure one that doesn't. The offer and answer each go whole in one message; poll events on your own thread.
    class PeerLink
    {
    public:
        PeerLink();
        ~PeerLink();

        PeerLink(const PeerLink&) = delete;
        PeerLink& operator=(const PeerLink&) = delete;

        // The side that starts: DESCRIPTION brings the offer to send
        void createOffer();

        // The side that answers: DESCRIPTION brings the answer to send back
        void acceptOffer(const std::string& offer);

        // The starting side, once the answer comes back
        void acceptAnswer(const std::string& answer);

        bool isOpen() const;
        bool send(const std::uint8_t* data, std::size_t size, bool reliable);
        bool send(const std::vector<std::uint8_t>& data, bool reliable) { return send(data.data(), data.size(), reliable); }
        void close();

        // Returns false once the queue is empty
        bool pollEvent(PeerEvent& outEvent);

        struct Impl;

    private:
        std::shared_ptr<Impl> mpImpl;
    };
}

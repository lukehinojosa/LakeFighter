#ifndef __EMSCRIPTEN__

#include "net/PeerLink.h"

#include <deque>
#include <mutex>

#include <rtc/rtc.hpp>

namespace net
{
    struct PeerLink::Impl
    {
        std::shared_ptr<rtc::PeerConnection> connection;
        std::shared_ptr<rtc::DataChannel> fast;
        std::shared_ptr<rtc::DataChannel> sure;
        std::mutex mutex;
        std::deque<PeerEvent> events;
        bool openSent = false;
        bool descriptionSent = false;

        void push(PeerEvent event)
        {
            std::lock_guard<std::mutex> lock(mutex);
            events.push_back(std::move(event));
        }

        // Called on libdatachannel's thread whenever a channel opens
        void checkOpen()
        {
            std::lock_guard<std::mutex> lock(mutex);
            if (!openSent && fast && sure && fast->isOpen() && sure->isOpen())
            {
                openSent = true;
                events.push_back(PeerEvent{ PeerEventType::OPENED, {}, {}, false });
            }
        }
    };

    namespace
    {
        rtc::Configuration makeConfig()
        {
            rtc::Configuration config;
            config.iceServers.emplace_back("stun:stun.l.google.com:19302");
            config.iceServers.emplace_back("stun:stun.cloudflare.com:3478");
            return config;
        }

        void watchChannel(const std::shared_ptr<rtc::DataChannel>& channel, std::weak_ptr<PeerLink::Impl> weakImpl, bool reliable)
        {
            channel->onOpen([weakImpl]() {
                if (auto pImpl = weakImpl.lock())
                {
                    pImpl->checkOpen();
                }
            });
            channel->onClosed([weakImpl]() {
                if (auto pImpl = weakImpl.lock())
                {
                    pImpl->push(PeerEvent{ PeerEventType::CLOSED, {}, {}, false });
                }
            });
            channel->onMessage([weakImpl, reliable](rtc::message_variant message) {
                auto pImpl = weakImpl.lock();
                if (!pImpl || !std::holds_alternative<rtc::binary>(message))
                {
                    return;
                }
                const rtc::binary& bytes = std::get<rtc::binary>(message);
                PeerEvent event{ PeerEventType::MESSAGE, {}, {}, reliable };
                event.data.resize(bytes.size());
                for (std::size_t index = 0; index < bytes.size(); ++index)
                {
                    event.data[index] = static_cast<std::uint8_t>(bytes[index]);
                }
                pImpl->push(std::move(event));
            });
        }

        void start(const std::shared_ptr<PeerLink::Impl>& pImpl)
        {
            pImpl->connection = std::make_shared<rtc::PeerConnection>(makeConfig());
            std::weak_ptr<PeerLink::Impl> weakImpl = pImpl;
            // The description goes out once gathering is done, so it already lists every way to reach us
            pImpl->connection->onGatheringStateChange([weakImpl](rtc::PeerConnection::GatheringState state) {
                auto pImpl = weakImpl.lock();
                if (!pImpl || state != rtc::PeerConnection::GatheringState::Complete)
                {
                    return;
                }
                auto description = pImpl->connection->localDescription();
                if (description && !pImpl->descriptionSent)
                {
                    pImpl->descriptionSent = true;
                    std::string text = std::string(*description);
                    // Our encryption can't read a browser's opening message, which comes in pieces, so we always open
                    for (std::size_t at = text.find("a=setup:actpass"); at != std::string::npos; at = text.find("a=setup:actpass", at))
                    {
                        text.replace(at, 15, "a=setup:active");
                    }
                    pImpl->push(PeerEvent{ PeerEventType::DESCRIPTION, text, {}, false });
                }
            });
            pImpl->connection->onStateChange([weakImpl](rtc::PeerConnection::State state) {
                auto pImpl = weakImpl.lock();
                if (!pImpl)
                {
                    return;
                }
                if (state == rtc::PeerConnection::State::Failed)
                {
                    pImpl->push(PeerEvent{ PeerEventType::FAILED, "Couldn't reach the other player", {}, false });
                }
                else if (state == rtc::PeerConnection::State::Closed || state == rtc::PeerConnection::State::Disconnected)
                {
                    pImpl->push(PeerEvent{ PeerEventType::CLOSED, {}, {}, false });
                }
            });
            pImpl->connection->onDataChannel([weakImpl](std::shared_ptr<rtc::DataChannel> channel) {
                auto pImpl = weakImpl.lock();
                if (!pImpl)
                {
                    return;
                }
                bool reliable = channel->label() == "sure";
                {
                    std::lock_guard<std::mutex> lock(pImpl->mutex);
                    (reliable ? pImpl->sure : pImpl->fast) = channel;
                }
                watchChannel(channel, weakImpl, reliable);
                pImpl->checkOpen();
            });
        }
    }

    PeerLink::PeerLink() : mpImpl(std::make_shared<Impl>())
    {
    }

    PeerLink::~PeerLink()
    {
        close();
    }

    void PeerLink::createOffer()
    {
        close();
        try
        {
            start(mpImpl);
            rtc::DataChannelInit fastInit;
            fastInit.reliability.unordered = true;
            fastInit.reliability.maxRetransmits = 0;
            mpImpl->fast = mpImpl->connection->createDataChannel("fast", fastInit);
            mpImpl->sure = mpImpl->connection->createDataChannel("sure");
            watchChannel(mpImpl->fast, mpImpl, false);
            watchChannel(mpImpl->sure, mpImpl, true);
        }
        catch (const std::exception& e)
        {
            mpImpl->push(PeerEvent{ PeerEventType::FAILED, e.what(), {}, false });
        }
    }

    void PeerLink::acceptOffer(const std::string& offer)
    {
        close();
        try
        {
            start(mpImpl);
            mpImpl->connection->setRemoteDescription(rtc::Description(offer, rtc::Description::Type::Offer));
        }
        catch (const std::exception& e)
        {
            mpImpl->push(PeerEvent{ PeerEventType::FAILED, e.what(), {}, false });
        }
    }

    void PeerLink::acceptAnswer(const std::string& answer)
    {
        if (!mpImpl->connection)
        {
            return;
        }
        try
        {
            mpImpl->connection->setRemoteDescription(rtc::Description(answer, rtc::Description::Type::Answer));
        }
        catch (const std::exception& e)
        {
            mpImpl->push(PeerEvent{ PeerEventType::FAILED, e.what(), {}, false });
        }
    }

    bool PeerLink::isOpen() const
    {
        std::lock_guard<std::mutex> lock(mpImpl->mutex);
        return mpImpl->openSent;
    }

    bool PeerLink::send(const std::uint8_t* data, std::size_t size, bool reliable)
    {
        std::shared_ptr<rtc::DataChannel> channel;
        {
            std::lock_guard<std::mutex> lock(mpImpl->mutex);
            channel = reliable ? mpImpl->sure : mpImpl->fast;
        }
        if (!channel || !channel->isOpen())
        {
            return false;
        }
        try
        {
            return channel->send(reinterpret_cast<const std::byte*>(data), size);
        }
        catch (const std::exception&)
        {
            return false;
        }
    }

    void PeerLink::close()
    {
        std::shared_ptr<rtc::PeerConnection> connection;
        std::shared_ptr<rtc::DataChannel> fast;
        std::shared_ptr<rtc::DataChannel> sure;
        {
            std::lock_guard<std::mutex> lock(mpImpl->mutex);
            connection = std::move(mpImpl->connection);
            fast = std::move(mpImpl->fast);
            sure = std::move(mpImpl->sure);
            mpImpl->events.clear();
            mpImpl->openSent = false;
            mpImpl->descriptionSent = false;
        }
        for (auto& channel : { fast, sure })
        {
            if (channel)
            {
                channel->resetCallbacks();
                channel->close();
            }
        }
        if (connection)
        {
            connection->resetCallbacks();
            connection->close();
        }
    }

    bool PeerLink::pollEvent(PeerEvent& outEvent)
    {
        std::lock_guard<std::mutex> lock(mpImpl->mutex);
        if (mpImpl->events.empty())
        {
            return false;
        }
        outEvent = std::move(mpImpl->events.front());
        mpImpl->events.pop_front();
        return true;
    }
}

#endif

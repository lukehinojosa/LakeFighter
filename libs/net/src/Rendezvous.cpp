#include "net/Rendezvous.h"

#include <nlohmann/json.hpp>

namespace net
{
    namespace
    {
        using json = nlohmann::json;

        const char* const kBrokers[] = {
            "wss://broker.emqx.io:8084/mqtt",
            "wss://broker.hivemq.com:8884/mqtt",
            "wss://test.mosquitto.org:8081/mqtt",
        };
        const char* const kPeerJsUrl = "wss://0.peerjs.com/peerjs?key=peerjs";
        const char* const kTopicRoot = "lakefighter/v1/";
        const double kRetrySeconds = 5.0;
        const std::size_t kMaxQueued = 32;
    }

    // One public service messages can travel through
    struct Rendezvous::Relay
    {
        virtual ~Relay() = default;
        virtual void listen(const std::string& code, const std::string& id, const std::string& token) = 0;
        virtual void send(const std::string& to, const std::string& envelope) = 0;
        virtual void update(double now, std::vector<std::string>& outEnvelopes) = 0;
        virtual bool isConnected() const = 0;
        virtual void close() = 0;
    };

    namespace
    {
        // Just enough MQTT 3.1.1 over a WebSocket: connect, subscribe to our own topic, publish to others' topics
        class MqttRelay : public Rendezvous::Relay
        {
        public:
            explicit MqttRelay(std::string url) : mUrl(std::move(url)) {}

            void listen(const std::string& code, const std::string& id, const std::string& token) override
            {
                mCode = code;
                mId = id;
                mClientId = "lf" + token;
                mRetryAt = 0.0;
                mGivenUp = false;
                connect();
            }

            void send(const std::string& to, const std::string& envelope) override
            {
                std::string topic = kTopicRoot + mCode + "/" + to;
                if (!mSubscribed)
                {
                    if (mQueue.size() < kMaxQueued)
                    {
                        mQueue.push_back({ topic, envelope });
                    }
                    return;
                }
                publish(topic, envelope);
            }

            void update(double now, std::vector<std::string>& outEnvelopes) override
            {
                mNow = now;
                SocketEvent event;
                while (mSocket.pollEvent(event))
                {
                    if (event.type == SocketEventType::OPENED)
                    {
                        sendConnect();
                    }
                    else if (event.type == SocketEventType::BINARY)
                    {
                        mBuffer.insert(mBuffer.end(), event.binary.begin(), event.binary.end());
                        readPackets(outEnvelopes);
                    }
                    else if (event.type == SocketEventType::CLOSED || event.type == SocketEventType::FAILED)
                    {
                        dropped();
                    }
                }
                if (!mCode.empty() && !mConnecting && !mSubscribed && !mGivenUp && now >= mRetryAt)
                {
                    connect();
                }
                if (mSubscribed && now - mLastPing > 20.0)
                {
                    mLastPing = now;
                    const std::uint8_t ping[] = { 0xC0, 0x00 };
                    mSocket.sendBinary(ping, sizeof(ping));
                }
            }

            bool isConnected() const override { return mSubscribed; }

            void close() override
            {
                if (mSocket.isOpen())
                {
                    const std::uint8_t disconnect[] = { 0xE0, 0x00 };
                    mSocket.sendBinary(disconnect, sizeof(disconnect));
                }
                mSocket.close();
                mCode.clear();
                mSubscribed = false;
                mConnecting = false;
                mQueue.clear();
                mBuffer.clear();
            }

        private:
            void connect()
            {
                mConnecting = true;
                mSubscribed = false;
                mBuffer.clear();
                mSocket.open(mUrl, "mqtt");
            }

            void dropped()
            {
                mSocket.close();
                mConnecting = false;
                mSubscribed = false;
                mRetryAt = mNow + kRetrySeconds;
                mGivenUp = ++mFailures > 6; // A broker that keeps failing is left alone; the others carry on
            }

            static void putLength(std::vector<std::uint8_t>& out, std::size_t length)
            {
                do
                {
                    std::uint8_t byte = length % 128;
                    length /= 128;
                    out.push_back(length > 0 ? (std::uint8_t)(byte | 0x80) : byte);
                } while (length > 0);
            }

            static void putString(std::vector<std::uint8_t>& out, const std::string& text)
            {
                out.push_back((std::uint8_t)((text.size() >> 8) & 0xFF));
                out.push_back((std::uint8_t)(text.size() & 0xFF));
                out.insert(out.end(), text.begin(), text.end());
            }

            void sendPacket(std::uint8_t header, const std::vector<std::uint8_t>& body)
            {
                std::vector<std::uint8_t> packet{ header };
                putLength(packet, body.size());
                packet.insert(packet.end(), body.begin(), body.end());
                mSocket.sendBinary(packet.data(), packet.size());
            }

            void sendConnect()
            {
                std::vector<std::uint8_t> body;
                putString(body, "MQTT");
                body.push_back(4); // Protocol level 3.1.1
                body.push_back(0x02); // Clean session
                body.push_back(0);
                body.push_back(60); // Keepalive seconds
                putString(body, mClientId);
                sendPacket(0x10, body);
            }

            void subscribe()
            {
                std::vector<std::uint8_t> body{ 0x00, 0x01 };
                putString(body, kTopicRoot + mCode + "/" + mId);
                body.push_back(0); // At most once
                sendPacket(0x82, body);
            }

            void publish(const std::string& topic, const std::string& payload)
            {
                std::vector<std::uint8_t> body;
                putString(body, topic);
                body.insert(body.end(), payload.begin(), payload.end());
                sendPacket(0x30, body);
            }

            void readPackets(std::vector<std::string>& outEnvelopes)
            {
                while (mBuffer.size() >= 2)
                {
                    std::size_t length = 0;
                    std::size_t offset = 1;
                    int shift = 0;
                    bool complete = false;
                    while (offset < mBuffer.size() && offset <= 4)
                    {
                        std::uint8_t byte = mBuffer[offset++];
                        length |= (std::size_t)(byte & 0x7F) << shift;
                        shift += 7;
                        if ((byte & 0x80) == 0)
                        {
                            complete = true;
                            break;
                        }
                    }
                    if (!complete || mBuffer.size() < offset + length)
                    {
                        return; // The rest is still on its way
                    }
                    std::uint8_t type = mBuffer[0] >> 4;
                    std::uint8_t flags = mBuffer[0] & 0x0F;
                    const std::uint8_t* pBody = mBuffer.data() + offset;
                    if (type == 2 && length >= 2)
                    {
                        if (pBody[1] == 0)
                        {
                            subscribe();
                        }
                        else
                        {
                            mGivenUp = true;
                        }
                    }
                    else if (type == 9)
                    {
                        mConnecting = false;
                        mSubscribed = true;
                        mFailures = 0;
                        mLastPing = mNow;
                        for (const auto& queued : mQueue)
                        {
                            publish(queued.first, queued.second);
                        }
                        mQueue.clear();
                    }
                    else if (type == 3 && length >= 2)
                    {
                        std::size_t topicLength = ((std::size_t)pBody[0] << 8) | pBody[1];
                        std::size_t start = 2 + topicLength + (((flags >> 1) & 3) > 0 ? 2 : 0);
                        if (start <= length)
                        {
                            outEnvelopes.emplace_back(reinterpret_cast<const char*>(pBody + start), length - start);
                        }
                    }
                    mBuffer.erase(mBuffer.begin(), mBuffer.begin() + (std::ptrdiff_t)(offset + length));
                }
            }

            std::string mUrl;
            std::string mCode;
            std::string mId;
            std::string mClientId;
            WebSocket mSocket;
            std::vector<std::uint8_t> mBuffer;
            std::vector<std::pair<std::string, std::string>> mQueue;
            bool mConnecting = false;
            bool mSubscribed = false;
            bool mGivenUp = false;
            int mFailures = 0;
            double mNow = 0.0;
            double mRetryAt = 0.0;
            double mLastPing = 0.0;
        };

        // The PeerJS public server forwards messages between ids; ours ride inside its OFFER messages
        class PeerJsRelay : public Rendezvous::Relay
        {
        public:
            void listen(const std::string& code, const std::string& id, const std::string& token) override
            {
                mCode = code;
                mToken = token;
                mPeerId = peerId(id);
                mRetryAt = 0.0;
                mGivenUp = false;
                connect();
            }

            void send(const std::string& to, const std::string& envelope) override
            {
                json message{ { "type", "OFFER" }, { "dst", peerId(to) }, { "payload", { { "e", envelope } } } };
                if (!mOpen)
                {
                    if (mQueue.size() < kMaxQueued)
                    {
                        mQueue.push_back(message.dump());
                    }
                    return;
                }
                mSocket.sendText(message.dump());
            }

            void update(double now, std::vector<std::string>& outEnvelopes) override
            {
                mNow = now;
                SocketEvent event;
                while (mSocket.pollEvent(event))
                {
                    if (event.type == SocketEventType::TEXT)
                    {
                        try
                        {
                            read(event.text, outEnvelopes);
                        }
                        catch (const std::exception&)
                        {
                            // Anything from a public server can be malformed; it is skipped
                        }
                    }
                    else if (event.type == SocketEventType::CLOSED || event.type == SocketEventType::FAILED)
                    {
                        mSocket.close();
                        mConnecting = false;
                        mOpen = false;
                        mRetryAt = now + kRetrySeconds;
                        mGivenUp = mGivenUp || ++mFailures > 6;
                    }
                }
                if (!mCode.empty() && !mConnecting && !mOpen && !mGivenUp && now >= mRetryAt)
                {
                    connect();
                }
                if (mOpen && now - mLastBeat > 5.0)
                {
                    mLastBeat = now;
                    mSocket.sendText(R"({"type":"HEARTBEAT"})");
                }
            }

            bool isConnected() const override { return mOpen; }

            void close() override
            {
                mSocket.close();
                mCode.clear();
                mOpen = false;
                mConnecting = false;
                mQueue.clear();
            }

        private:
            std::string peerId(const std::string& id) const { return "lakefighter-v1-" + mCode + "-" + id; }

            void connect()
            {
                mConnecting = true;
                mSocket.open(std::string(kPeerJsUrl) + "&id=" + mPeerId + "&token=" + mToken);
            }

            void read(const std::string& text, std::vector<std::string>& outEnvelopes)
            {
                json message = json::parse(text, nullptr, false);
                if (message.is_discarded() || !message.is_object())
                {
                    return;
                }
                std::string type = message.value("type", "");
                if (type == "OPEN")
                {
                    mConnecting = false;
                    mOpen = true;
                    mFailures = 0;
                    mLastBeat = mNow;
                    for (const std::string& queued : mQueue)
                    {
                        mSocket.sendText(queued);
                    }
                    mQueue.clear();
                }
                else if (type == "ID-TAKEN" || type == "INVALID-KEY")
                {
                    mGivenUp = true; // Someone else holds this name here; the brokers still work
                    mSocket.close();
                    mConnecting = false;
                }
                else if (type == "OFFER" && message.contains("payload") && message["payload"].is_object())
                {
                    std::string envelope = message["payload"].value("e", "");
                    if (!envelope.empty())
                    {
                        outEnvelopes.push_back(std::move(envelope));
                    }
                }
            }

            std::string mCode;
            std::string mToken;
            std::string mPeerId;
            WebSocket mSocket;
            std::vector<std::string> mQueue;
            bool mConnecting = false;
            bool mOpen = false;
            bool mGivenUp = false;
            int mFailures = 0;
            double mNow = 0.0;
            double mRetryAt = 0.0;
            double mLastBeat = 0.0;
        };
    }

    const char* const Rendezvous::CODE_LETTERS = "ABCDEFGHJKLMNPQRSTUVWXYZ23456789";

    Rendezvous::Rendezvous() : mRandom(std::random_device{}())
    {
    }

    Rendezvous::~Rendezvous()
    {
        close();
    }

    std::string Rendezvous::makeId()
    {
        static const char kLetters[] = "abcdefghijklmnopqrstuvwxyz0123456789";
        std::uniform_int_distribution<int> pick(0, (int)sizeof(kLetters) - 2);
        std::string id(12, ' ');
        for (char& letter : id)
        {
            letter = kLetters[pick(mRandom)];
        }
        return id;
    }

    std::string Rendezvous::makeCode(int length)
    {
        std::uniform_int_distribution<int> pick(0, 31);
        std::string code((std::size_t)length, ' ');
        for (char& letter : code)
        {
            letter = CODE_LETTERS[pick(mRandom)];
        }
        return code;
    }

    void Rendezvous::listen(const std::string& code, const std::string& id)
    {
        close();
        mCode = code;
        mId = id;
        for (const char* broker : kBrokers)
        {
            mRelays.push_back(std::make_unique<MqttRelay>(broker));
        }
        mRelays.push_back(std::make_unique<PeerJsRelay>());
        for (auto& pRelay : mRelays)
        {
            pRelay->listen(code, id, makeId());
        }
    }

    void Rendezvous::send(const std::string& to, const std::string& text)
    {
        std::string envelope = json{ { "m", makeId() }, { "f", mId }, { "t", to }, { "b", text } }.dump();
        for (auto& pRelay : mRelays)
        {
            pRelay->send(to, envelope);
        }
    }

    void Rendezvous::close()
    {
        for (auto& pRelay : mRelays)
        {
            pRelay->close();
        }
        mRelays.clear();
        mInbox.clear();
    }

    void Rendezvous::update(double now)
    {
        std::vector<std::string> envelopes;
        for (auto& pRelay : mRelays)
        {
            pRelay->update(now, envelopes);
        }
        for (const std::string& envelope : envelopes)
        {
            deliver(envelope);
        }
    }

    void Rendezvous::deliver(const std::string& envelope)
    {
        try
        {
            deliverChecked(envelope);
        }
        catch (const std::exception&)
        {
            // A message with the wrong shape, which anyone on a public broker could send; it is skipped
        }
    }

    void Rendezvous::deliverChecked(const std::string& envelope)
    {
        json message = json::parse(envelope, nullptr, false);
        if (message.is_discarded() || !message.is_object() || message.value("t", "") != mId)
        {
            return;
        }
        std::string key = message.value("m", "");
        if (key.empty() || !mSeen.insert(key).second)
        {
            return; // The same message by another relay
        }
        mSeenOrder.push_back(key);
        if (mSeenOrder.size() > 4096)
        {
            mSeen.erase(mSeenOrder.front());
            mSeenOrder.pop_front();
        }
        mInbox.push_back(Message{ message.value("f", ""), message.value("b", "") });
    }

    bool Rendezvous::poll(Message& outMessage)
    {
        if (mInbox.empty())
        {
            return false;
        }
        outMessage = std::move(mInbox.front());
        mInbox.pop_front();
        return true;
    }

    int Rendezvous::getConnectedCount() const
    {
        int count = 0;
        for (const auto& pRelay : mRelays)
        {
            count += pRelay->isConnected() ? 1 : 0;
        }
        return count;
    }

    int Rendezvous::getRelayCount() const
    {
        return (int)mRelays.size();
    }
}

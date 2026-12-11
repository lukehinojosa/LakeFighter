#include "OnlineHub.h"

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <cstring>

#include <nlohmann/json.hpp>

#ifdef __EMSCRIPTEN__
#include <emscripten/emscripten.h>
#endif

namespace
{
    using json = nlohmann::json;
    const double kOfferEvery = 2.5;
    const double kGiveUpAfter = 30.0;
    const double kLinkTimeout = 25.0;
    const double kDirectWait = 10.0; // How long a direct link gets to open before the relays carry the game instead
    const double kRelayTimeout = 30.0; // To open a relayed link, once one side has switched
    const double kRelaySilence = 10.0; // An open relayed link quiet this long is gone
    const double kFlushEvery = 1.0 / 30.0;
    const double kResendAfter = 0.4;
    const double kHelloEvery = 1.0;
    const double kKeepaliveEvery = 1.0;
    const std::size_t kMaxSurePerFlush = 16;

    const char kBase64[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";

    std::string toBase64(const std::vector<std::uint8_t>& data)
    {
        std::string out;
        out.reserve((data.size() + 2) / 3 * 4);
        for (std::size_t index = 0; index < data.size(); index += 3)
        {
            std::uint32_t chunk = (std::uint32_t)data[index] << 16;
            if (index + 1 < data.size())
            {
                chunk |= (std::uint32_t)data[index + 1] << 8;
            }
            if (index + 2 < data.size())
            {
                chunk |= data[index + 2];
            }
            out += kBase64[(chunk >> 18) & 63];
            out += kBase64[(chunk >> 12) & 63];
            out += index + 1 < data.size() ? kBase64[(chunk >> 6) & 63] : '=';
            out += index + 2 < data.size() ? kBase64[chunk & 63] : '=';
        }
        return out;
    }

    std::vector<std::uint8_t> fromBase64(const std::string& text)
    {
        std::vector<std::uint8_t> out;
        std::uint32_t chunk = 0;
        int bits = 0;
        for (char letter : text)
        {
            const char* pFound = letter == '\0' ? nullptr : std::strchr(kBase64, letter);
            if (pFound == nullptr)
            {
                continue; // Padding, or anything else that isn't a digit
            }
            chunk = (chunk << 6) | (std::uint32_t)(pFound - kBase64);
            bits += 6;
            if (bits >= 8)
            {
                bits -= 8;
                out.push_back((std::uint8_t)((chunk >> bits) & 0xFF));
            }
        }
        return out;
    }

    // For testing the relays: "?relay" on the web page, or LAKE_FORCE_RELAY set on desktop, skips direct links
    bool forceRelay()
    {
#ifdef __EMSCRIPTEN__
        return EM_ASM_INT({ return location.search.indexOf('relay') >= 0 ? 1 : 0; }) != 0;
#else
        return std::getenv("LAKE_FORCE_RELAY") != nullptr;
#endif
    }
}

OnlineHub::OnlineHub() = default;

OnlineHub::~OnlineHub()
{
    close();
}

std::string OnlineHub::normalizeCode(const std::string& typed)
{
    std::string code;
    for (char letter : typed)
    {
        char upper = (char)std::toupper((unsigned char)letter);
        if (std::string(net::Rendezvous::CODE_LETTERS).find(upper) != std::string::npos)
        {
            code += upper;
        }
    }
    return code.substr(0, CODE_LENGTH);
}

void OnlineHub::host()
{
    close();
    mHost = true;
    mActive = true;
    mAccepting = true;
    mCode = mRendezvous.makeCode(CODE_LENGTH);
    mMyId = "host";
    mNextDevice = 1;
    mRendezvous.listen(mCode, mMyId);
}

void OnlineHub::join(const std::string& code)
{
    close();
    mHost = false;
    mActive = true;
    mCode = code;
    mMyId = mRendezvous.makeId();
    mAnswered = false;
    mStartedAt = -1.0;
    mLastOfferAt = -100.0;
    mRendezvous.listen(mCode, mMyId);
    Link link;
    link.id = "host";
    link.pLink = std::make_unique<net::PeerLink>();
    link.pLink->createOffer();
    mLinks.push_back(std::move(link));
}

void OnlineHub::close()
{
    for (Link& link : mLinks)
    {
        if (link.relayed)
        {
            mRendezvous.send(link.id, json{ { "t", "bye" } }.dump());
        }
        link.pLink->close();
    }
    mLinks.clear();
    mRendezvous.close();
    mEvents.clear();
    mActive = false;
    mOffer.clear();
}

void OnlineHub::drop(int device)
{
    for (auto it = mLinks.begin(); it != mLinks.end(); ++it)
    {
        if (it->device == device && (mHost || device == 0))
        {
            if (it->relayed)
            {
                mRendezvous.send(it->id, json{ { "t", "bye" } }.dump());
            }
            it->pLink->close();
            mLinks.erase(it);
            return;
        }
    }
}

void OnlineHub::setAccepting(bool accepting, const std::string& reason)
{
    mAccepting = accepting;
    mRefusal = reason;
}

bool OnlineHub::isGuestConnected() const
{
    return !mHost && !mLinks.empty() && mLinks[0].open;
}

bool OnlineHub::isRelayed() const
{
    return std::any_of(mLinks.begin(), mLinks.end(), [](const Link& link) { return link.open && link.relayed; });
}

void OnlineHub::openLink(Link& link)
{
    if (link.open)
    {
        return;
    }
    link.open = true;
    link.device = mHost ? mNextDevice++ : 0;
    Event joined;
    joined.type = EventType::Joined;
    joined.device = link.device;
    mEvents.push_back(std::move(joined));
}

void OnlineHub::startRelay(Link& link)
{
    if (link.relayed)
    {
        return;
    }
    link.relayed = true;
    link.relayedAt = mNow;
    link.lastHeard = mNow;
    link.lastFlush = mNow;
    link.pLink->close();
    sendHello(link);
}

void OnlineHub::sendHello(Link& link)
{
    link.lastHello = mNow;
    link.lastSent = mNow;
    mRendezvous.send(link.id, json{ { "t", "relay" }, { "h", link.heardRelay } }.dump());
}

void OnlineHub::relayHeard(Link& link, const json& message)
{
    std::string type = message.value("t", "");
    if (type == "bye")
    {
        link.byeHeard = true;
        return;
    }
    if (type != "relay" && type != "d")
    {
        return;
    }
    bool wasRelayed = link.relayed;
    bool wasHeard = link.heardRelay;
    link.heardRelay = true; // Either message means they have switched to the relays
    link.lastHeard = mNow;
    if (!wasRelayed)
    {
        startRelay(link); // Our hello already says we heard them
    }
    else if (type == "relay" && !message.value("h", false))
    {
        sendHello(link); // They haven't heard us yet
    }
    if (!wasHeard)
    {
        link.lastFlush = mNow;
    }
    openLink(link);
    if (type != "d")
    {
        return;
    }

    std::uint32_t ack = message.value("a", 0u);
    while (!link.unacked.empty() && link.unacked.front().seq < ack)
    {
        link.unacked.pop_front();
    }
    if (message.contains("r") && message["r"].is_array())
    {
        link.ackOwed = true;
        for (const json& entry : message["r"])
        {
            if (!entry.is_array() || entry.size() != 2 || !entry[0].is_number_unsigned() || !entry[1].is_string())
            {
                continue;
            }
            std::uint32_t seq = entry[0].get<std::uint32_t>();
            if (seq >= link.nextReceiveSeq && seq < link.nextReceiveSeq + 4096)
            {
                link.early.emplace(seq, fromBase64(entry[1].get<std::string>()));
            }
        }
        for (auto next = link.early.find(link.nextReceiveSeq); next != link.early.end(); next = link.early.find(link.nextReceiveSeq))
        {
            Event event;
            event.type = EventType::Message;
            event.device = link.device;
            event.data = std::move(next->second);
            event.reliable = true;
            mEvents.push_back(std::move(event));
            link.early.erase(next);
            ++link.nextReceiveSeq;
        }
    }
    if (message.contains("u") && message["u"].is_array())
    {
        for (const json& entry : message["u"])
        {
            if (entry.is_string())
            {
                Event event;
                event.type = EventType::Message;
                event.device = link.device;
                event.data = fromBase64(entry.get<std::string>());
                mEvents.push_back(std::move(event));
            }
        }
    }
}

void OnlineHub::flushRelay(Link& link)
{
    if (!link.heardRelay)
    {
        if (mNow - link.lastHello > kHelloEvery)
        {
            sendHello(link);
        }
        return;
    }
    if (mNow - link.lastFlush < kFlushEvery)
    {
        return;
    }
    link.lastFlush = mNow;
    json sure = json::array();
    for (Link::Unacked& waiting : link.unacked)
    {
        if (sure.size() >= kMaxSurePerFlush)
        {
            break;
        }
        if (mNow - waiting.sentAt >= kResendAfter)
        {
            waiting.sentAt = mNow;
            sure.push_back(json::array({ waiting.seq, toBase64(waiting.data) }));
        }
    }
    json fast = json::array();
    for (const auto& entry : link.latestFast)
    {
        fast.push_back(toBase64(entry.second));
    }
    link.latestFast.clear();
    if (sure.empty() && fast.empty() && !link.ackOwed && mNow - link.lastSent < kKeepaliveEvery)
    {
        return;
    }
    json message{ { "t", "d" }, { "a", link.nextReceiveSeq } };
    if (!sure.empty())
    {
        message["r"] = std::move(sure);
    }
    if (!fast.empty())
    {
        message["u"] = std::move(fast);
    }
    mRendezvous.send(link.id, message.dump());
    link.ackOwed = false;
    link.lastSent = mNow;
}

OnlineHub::Link* OnlineHub::findById(const std::string& id)
{
    for (Link& link : mLinks)
    {
        if (link.id == id)
        {
            return &link;
        }
    }
    return nullptr;
}

void OnlineHub::fail(const std::string& reason)
{
    Event event;
    event.type = EventType::Failed;
    event.reason = reason;
    close();
    mEvents.push_back(std::move(event));
}

void OnlineHub::hostHeard(const std::string& from, const std::string& text)
{
    json message = json::parse(text, nullptr, false);
    if (message.is_discarded() || !message.is_object() || from.empty() || from == "host")
    {
        return;
    }
    Link* pKnown = findById(from);
    if (pKnown != nullptr && message.value("t", "") != "offer")
    {
        relayHeard(*pKnown, message);
        return;
    }
    if (message.value("t", "") != "offer")
    {
        return;
    }
    if (pKnown != nullptr)
    {
        if (!pKnown->open && !pKnown->relayed && !pKnown->answer.empty() && mNow - pKnown->answeredAt > kOfferEvery)
        {
            pKnown->answeredAt = mNow; // Still offering, so our answer never reached them
            mRendezvous.send(from, json{ { "t", "answer" }, { "sdp", pKnown->answer } }.dump());
        }
        return;
    }
    int open = (int)mLinks.size();
    if (!mAccepting || open >= MAX_GUESTS)
    {
        std::string reason = !mAccepting && !mRefusal.empty() ? mRefusal : "That lobby is full";
        mRendezvous.send(from, json{ { "t", "full" }, { "why", reason } }.dump());
        return;
    }
    Link link;
    link.id = from;
    link.pLink = std::make_unique<net::PeerLink>();
    link.startedAt = mNow;
    link.pLink->acceptOffer(message.value("sdp", ""));
    mLinks.push_back(std::move(link));
}

void OnlineHub::guestHeard(const std::string& text)
{
    json message = json::parse(text, nullptr, false);
    if (message.is_discarded() || !message.is_object() || mLinks.empty())
    {
        return;
    }
    std::string type = message.value("t", "");
    if (type == "answer" && !mAnswered)
    {
        mAnswered = true;
        mLinks[0].directSince = forceRelay() ? mNow - kDirectWait : mNow;
        mLinks[0].pLink->acceptAnswer(message.value("sdp", ""));
    }
    else if (mAnswered && (type == "relay" || type == "d" || type == "bye"))
    {
        relayHeard(mLinks[0], message);
    }
    else if (type == "full" && !mAnswered)
    {
        fail(message.value("why", std::string("That lobby is full")));
    }
}

void OnlineHub::update(double now)
{
    mNow = now;
    if (!mActive)
    {
        return;
    }
    if (mStartedAt < 0.0)
    {
        mStartedAt = now;
    }
    mRendezvous.update(now);
    net::Rendezvous::Message heard;
    while (mActive && mRendezvous.poll(heard))
    {
        try
        {
            if (mHost)
            {
                hostHeard(heard.from, heard.text);
            }
            else
            {
                guestHeard(heard.text);
            }
        }
        catch (const std::exception&)
        {
            // Something malformed off a public relay
        }
    }
    if (!mActive)
    {
        return;
    }

    for (std::size_t index = 0; index < mLinks.size();)
    {
        Link& link = mLinks[index];
        bool gone = false;
        std::string why;
        net::PeerEvent event;
        if (link.relayed)
        {
            flushRelay(link);
            if (link.byeHeard)
            {
                gone = true;
                why = "they left";
            }
            else if (link.open && now - link.lastHeard > kRelaySilence)
            {
                gone = true;
                why = "the relays went quiet";
            }
            else if (!link.open && now - link.relayedAt > kRelayTimeout)
            {
                gone = true;
                why = "neither a direct link nor the relays could connect you";
            }
        }
        while (!gone && !link.relayed && link.pLink->pollEvent(event))
        {
            if (event.type == net::PeerEventType::DESCRIPTION)
            {
                if (mHost)
                {
                    link.answer = event.text;
                    link.answeredAt = now;
                    link.directSince = forceRelay() ? now - kDirectWait : now;
                    mRendezvous.send(link.id, json{ { "t", "answer" }, { "sdp", event.text } }.dump());
                }
                else
                {
                    mOffer = event.text;
                }
            }
            else if (event.type == net::PeerEventType::OPENED && !link.open)
            {
                openLink(link);
            }
            else if (event.type == net::PeerEventType::MESSAGE && link.open)
            {
                Event message;
                message.type = EventType::Message;
                message.device = link.device;
                message.data = std::move(event.data);
                message.reliable = event.reliable;
                mEvents.push_back(std::move(message));
            }
            else if ((event.type == net::PeerEventType::CLOSED || event.type == net::PeerEventType::FAILED) && link.open)
            {
                gone = true;
                why = event.text;
            }
            else if (event.type == net::PeerEventType::CLOSED || event.type == net::PeerEventType::FAILED)
            {
                if (mHost || mAnswered)
                {
                    link.directSince = now - kDirectWait; // The relays can still carry it
                }
                else
                {
                    gone = true;
                    why = event.text;
                }
            }
        }
        if (!gone && !link.open && !link.relayed && link.directSince >= 0.0 && now - link.directSince >= kDirectWait)
        {
            startRelay(link);
        }
        if (!link.open && !gone && !link.relayed && mHost && now - link.startedAt > kLinkTimeout)
        {
            gone = true; // An offer whose link never opened
            why = link.answer.empty() ? "no answer was made" : "the direct connection timed out";
        }
        if (!gone)
        {
            ++index;
            continue;
        }
        bool wasOpen = link.open;
        int device = link.device;
        link.pLink->close();
        mLinks.erase(mLinks.begin() + (std::ptrdiff_t)index);
        if (!mHost)
        {
            fail(wasOpen ? "Lost the connection to the host" : "Couldn't connect to the host. " + why);
            return;
        }
        if (wasOpen)
        {
            Event left;
            left.type = EventType::Left;
            left.device = device;
            mEvents.push_back(std::move(left));
        }
        else
        {
            Event failed;
            failed.type = EventType::GuestFailed;
            failed.reason = why;
            mEvents.push_back(std::move(failed));
        }
    }

    if (!mHost && !mAnswered)
    {
        if (!mOffer.empty() && now - mLastOfferAt > kOfferEvery)
        {
            mLastOfferAt = now;
            mRendezvous.send("host", json{ { "t", "offer" }, { "sdp", mOffer } }.dump());
        }
        if (now - mStartedAt > kGiveUpAfter)
        {
            fail(mRendezvous.getConnectedCount() == 0 ? "Couldn't reach any relay. Check the internet connection." : "No lobby with that code answered");
        }
    }
    else if (!mHost && mAnswered && !isGuestConnected() && now - mStartedAt > kGiveUpAfter + kDirectWait + kRelayTimeout)
    {
        fail("The host answered, but neither a direct link nor the relays could connect you");
    }
    if (!mHost && isGuestConnected() && !mLinks[0].relayed && mRendezvous.getRelayCount() > 0)
    {
        mRendezvous.close(); // The link is up; the relays are no longer needed
    }
}

bool OnlineHub::poll(Event& outEvent)
{
    if (mEvents.empty())
    {
        return false;
    }
    outEvent = std::move(mEvents.front());
    mEvents.pop_front();
    return true;
}

void OnlineHub::send(int device, const std::vector<std::uint8_t>& data, bool reliable)
{
    for (Link& link : mLinks)
    {
        if (link.open && link.device == device)
        {
            if (!link.relayed)
            {
                link.pLink->send(data, reliable);
            }
            else if (reliable)
            {
                link.unacked.push_back(Link::Unacked{ link.nextSendSeq++, data });
            }
            else if (!data.empty())
            {
                link.latestFast[data[0]] = data; // Each kind repeats what wasn't acknowledged, so only the newest matters
            }
            return;
        }
    }
}

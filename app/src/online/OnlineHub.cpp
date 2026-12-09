#include "OnlineHub.h"

#include <algorithm>
#include <cctype>

#include <nlohmann/json.hpp>

namespace
{
    using json = nlohmann::json;
    const double kOfferEvery = 2.5;
    const double kGiveUpAfter = 30.0;
    const double kLinkTimeout = 25.0;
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
    if (message.is_discarded() || !message.is_object() || message.value("t", "") != "offer" || from.empty() || from == "host")
    {
        return;
    }
    if (Link* pKnown = findById(from))
    {
        if (!pKnown->open && !pKnown->answer.empty() && mNow - pKnown->answeredAt > kOfferEvery)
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
        mLinks[0].pLink->acceptAnswer(message.value("sdp", ""));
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
        while (!gone && link.pLink->pollEvent(event))
        {
            if (event.type == net::PeerEventType::DESCRIPTION)
            {
                if (mHost)
                {
                    link.answer = event.text;
                    link.answeredAt = now;
                    mRendezvous.send(link.id, json{ { "t", "answer" }, { "sdp", event.text } }.dump());
                }
                else
                {
                    mOffer = event.text;
                }
            }
            else if (event.type == net::PeerEventType::OPENED && !link.open)
            {
                link.open = true;
                link.device = mHost ? mNextDevice++ : 0;
                Event joined;
                joined.type = EventType::Joined;
                joined.device = link.device;
                mEvents.push_back(std::move(joined));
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
            else if (event.type == net::PeerEventType::CLOSED || event.type == net::PeerEventType::FAILED)
            {
                gone = true;
                why = event.text;
            }
        }
        if (!link.open && !gone && mHost && now - link.startedAt > kLinkTimeout)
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
    else if (!mHost && mAnswered && !isGuestConnected() && now - mStartedAt > kGiveUpAfter + 15.0)
    {
        fail("The host answered, but a direct connection couldn't be made");
    }
    if (!mHost && isGuestConnected() && mRendezvous.getRelayCount() > 0)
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
            link.pLink->send(data, reliable);
            return;
        }
    }
}

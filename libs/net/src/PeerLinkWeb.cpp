#ifdef __EMSCRIPTEN__

#include "net/PeerLink.h"

#include <deque>
#include <unordered_map>

#include <emscripten/emscripten.h>

namespace net
{
    struct PeerLink::Impl
    {
        int id = 0;
        bool open = false;
        std::deque<PeerEvent> events;
    };
}

namespace
{
    // JS refers to links by id, so a callback for a closed link finds nothing instead of freed memory
    std::unordered_map<int, net::PeerLink::Impl*> gLinks;
    int gNextID = 1;

    net::PeerLink::Impl* findLink(int id)
    {
        auto it = gLinks.find(id);
        return it == gLinks.end() ? nullptr : it->second;
    }
}

// Shared set-up for both sides: the connection, how its channels report in, and handing over the description
// once every candidate is gathered (or after a few seconds, with whatever was found)
EM_JS(void, jsPeerStart, (int id), {
    if (!Module.templatePeers)
    {
        Module.templatePeers = {};
    }
    const pc = new RTCPeerConnection({ iceServers: [{ urls: 'stun:stun.l.google.com:19302' }, { urls: 'stun:stun.cloudflare.com:3478' }] });
    const link = { pc: pc, fast: null, sure: null, sent: false, opened: false };
    Module.templatePeers[id] = link;
    const call = (name, types, args) => {
        if (Module.templatePeers[id] === link)
        {
            Module.ccall(name, null, types, args);
        }
    };
    const sendDescription = () => {
        if (!link.sent && pc.localDescription)
        {
            link.sent = true;
            call('net_peer_on_description', ['number', 'string'], [id, pc.localDescription.sdp]);
        }
    };
    pc.onicegatheringstatechange = () => {
        if (pc.iceGatheringState === 'complete')
        {
            sendDescription();
        }
    };
    pc.onicecandidate = (e) => {
        if (!e.candidate)
        {
            sendDescription();
        }
    };
    link.waitForCandidates = () => setTimeout(sendDescription, 4000);
    pc.onconnectionstatechange = () => {
        if (pc.connectionState === 'failed')
        {
            // Which kinds of address each side offered, so a blocked network can be told apart from a strict one
            const kinds = (description) => {
                const found = description ? (description.sdp.match(/ typ [a-z]+/g) || []).map((s) => s.slice(5)) : [];
                return found.length ? [...new Set(found)].join('+') : 'none';
            };
            const detail = ' (this side: ' + kinds(pc.localDescription) + ', theirs: ' + kinds(pc.remoteDescription) + ')';
            console.warn('Lake Fighter peer link failed' + detail);
            pc.getStats().then((stats) => {
                const all = new Map();
                stats.forEach((entry) => all.set(entry.id, entry));
                const describe = (candidate) => candidate ? candidate.candidateType + ' ' + candidate.protocol : '?';
                stats.forEach((entry) => {
                    if (entry.type === 'candidate-pair')
                    {
                        console.warn('  pair ' + describe(all.get(entry.localCandidateId)) + ' -> ' + describe(all.get(entry.remoteCandidateId)) + ': ' +
                                     entry.state + ', checks sent ' + (entry.requestsSent || 0) + ', answered ' + (entry.responsesReceived || 0) +
                                     ', heard ' + (entry.requestsReceived || 0));
                    }
                });
            }).catch(() => {});
            call('net_peer_on_failed', ['number', 'string'], [id, "Couldn't reach the other player" + detail]);
        }
        else if (pc.connectionState === 'closed' || pc.connectionState === 'disconnected')
        {
            call('net_peer_on_closed', ['number'], [id]);
        }
    };
    link.watch = (channel) => {
        channel.binaryType = 'arraybuffer';
        const reliable = channel.label === 'sure' ? 1 : 0;
        if (reliable)
        {
            link.sure = channel;
        }
        else
        {
            link.fast = channel;
        }
        const checkOpen = () => {
            if (!link.opened && link.fast && link.sure && link.fast.readyState === 'open' && link.sure.readyState === 'open')
            {
                link.opened = true;
                call('net_peer_on_open', ['number'], [id]);
            }
        };
        channel.onopen = checkOpen;
        channel.onclose = () => call('net_peer_on_closed', ['number'], [id]);
        channel.onmessage = (e) => {
            const bytes = new Uint8Array(e.data);
            call('net_peer_on_message', ['number', 'array', 'number', 'number'], [id, bytes, bytes.length, reliable]);
        };
        checkOpen();
    };
    pc.ondatachannel = (e) => link.watch(e.channel);
});

EM_JS(void, jsPeerOffer, (int id), {
    const link = Module.templatePeers[id];
    link.watch(link.pc.createDataChannel('fast', { ordered: false, maxRetransmits: 0 }));
    link.watch(link.pc.createDataChannel('sure'));
    link.pc.createOffer()
        .then((offer) => link.pc.setLocalDescription(offer))
        .then(() => link.waitForCandidates())
        .catch((e) => Module.ccall('net_peer_on_failed', null, ['number', 'string'], [id, String(e)]));
});

EM_JS(void, jsPeerAcceptOffer, (int id, const char* offer), {
    const link = Module.templatePeers[id];
    link.pc.setRemoteDescription({ type: 'offer', sdp: UTF8ToString(offer) })
        .then(() => link.pc.createAnswer())
        .then((answer) => link.pc.setLocalDescription(answer))
        .then(() => link.waitForCandidates())
        .catch((e) => Module.ccall('net_peer_on_failed', null, ['number', 'string'], [id, String(e)]));
});

EM_JS(void, jsPeerAcceptAnswer, (int id, const char* answer), {
    const link = Module.templatePeers && Module.templatePeers[id];
    if (!link)
    {
        return;
    }
    link.pc.setRemoteDescription({ type: 'answer', sdp: UTF8ToString(answer) })
        .catch((e) => Module.ccall('net_peer_on_failed', null, ['number', 'string'], [id, String(e)]));
});

EM_JS(int, jsPeerSend, (int id, const unsigned char* data, int size, int reliable), {
    const link = Module.templatePeers && Module.templatePeers[id];
    const channel = link && (reliable ? link.sure : link.fast);
    if (!channel || channel.readyState !== 'open')
    {
        return 0;
    }
    try
    {
        channel.send(HEAPU8.slice(data, data + size));
    }
    catch (e)
    {
        return 0;
    }
    return 1;
});

EM_JS(void, jsPeerClose, (int id), {
    const link = Module.templatePeers && Module.templatePeers[id];
    if (!link)
    {
        return;
    }
    delete Module.templatePeers[id];
    for (const channel of [link.fast, link.sure])
    {
        if (channel)
        {
            channel.onopen = null;
            channel.onclose = null;
            channel.onmessage = null;
            channel.close();
        }
    }
    link.pc.onicegatheringstatechange = null;
    link.pc.onicecandidate = null;
    link.pc.onconnectionstatechange = null;
    link.pc.ondatachannel = null;
    link.pc.close();
});

extern "C"
{
    EMSCRIPTEN_KEEPALIVE void net_peer_on_description(int id, const char* description)
    {
        if (auto* pImpl = findLink(id))
        {
            pImpl->events.push_back(net::PeerEvent{ net::PeerEventType::DESCRIPTION, description, {}, false });
        }
    }

    EMSCRIPTEN_KEEPALIVE void net_peer_on_open(int id)
    {
        if (auto* pImpl = findLink(id))
        {
            pImpl->open = true;
            pImpl->events.push_back(net::PeerEvent{ net::PeerEventType::OPENED, {}, {}, false });
        }
    }

    EMSCRIPTEN_KEEPALIVE void net_peer_on_closed(int id)
    {
        if (auto* pImpl = findLink(id))
        {
            pImpl->open = false;
            pImpl->events.push_back(net::PeerEvent{ net::PeerEventType::CLOSED, {}, {}, false });
        }
    }

    EMSCRIPTEN_KEEPALIVE void net_peer_on_failed(int id, const char* reason)
    {
        if (auto* pImpl = findLink(id))
        {
            pImpl->events.push_back(net::PeerEvent{ net::PeerEventType::FAILED, reason, {}, false });
        }
    }

    EMSCRIPTEN_KEEPALIVE void net_peer_on_message(int id, const std::uint8_t* data, int size, int reliable)
    {
        if (auto* pImpl = findLink(id))
        {
            net::PeerEvent event{ net::PeerEventType::MESSAGE, {}, {}, reliable != 0 };
            event.data.assign(data, data + size);
            pImpl->events.push_back(std::move(event));
        }
    }
}

namespace net
{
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
        mpImpl->id = gNextID++;
        gLinks[mpImpl->id] = mpImpl.get();
        jsPeerStart(mpImpl->id);
        jsPeerOffer(mpImpl->id);
    }

    void PeerLink::acceptOffer(const std::string& offer)
    {
        close();
        mpImpl->id = gNextID++;
        gLinks[mpImpl->id] = mpImpl.get();
        jsPeerStart(mpImpl->id);
        jsPeerAcceptOffer(mpImpl->id, offer.c_str());
    }

    void PeerLink::acceptAnswer(const std::string& answer)
    {
        if (mpImpl->id != 0)
        {
            jsPeerAcceptAnswer(mpImpl->id, answer.c_str());
        }
    }

    bool PeerLink::isOpen() const
    {
        return mpImpl->open;
    }

    bool PeerLink::send(const std::uint8_t* data, std::size_t size, bool reliable)
    {
        return mpImpl->id != 0 && jsPeerSend(mpImpl->id, data, static_cast<int>(size), reliable ? 1 : 0) != 0;
    }

    void PeerLink::close()
    {
        if (mpImpl->id != 0)
        {
            jsPeerClose(mpImpl->id);
            gLinks.erase(mpImpl->id);
            mpImpl->id = 0;
        }
        mpImpl->open = false;
        mpImpl->events.clear();
    }

    bool PeerLink::pollEvent(PeerEvent& outEvent)
    {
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

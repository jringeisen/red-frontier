#include "net/link.h"
#include <algorithm>
#include <enet/enet.h>
#include <map>

namespace rf {
static void ready() { static const bool ok = enet_initialize() == 0; if (!ok) throw std::runtime_error("The network could not be started"); }

namespace {
class EnetLink final : public Link {
public:
    ENetHost* host = nullptr;
    std::map<int, ENetPeer*> peers;
    int nextId = 0;
    ~EnetLink() override {
        if (!host) return;
        for (auto& [id, p] : peers) enet_peer_disconnect_now(p, 0); // tells the others at once
        enet_host_flush(host);
        enet_host_destroy(host);
    }
    bool next(NetEvent& out) override {
        ENetEvent e;
        while (enet_host_service(host, &e, 0) > 0) {
            if (e.type == ENET_EVENT_TYPE_CONNECT) {
                enet_peer_timeout(e.peer, 16, 5000, 12000);
                out = {NetEvent::Joined, idOf(e.peer), {}};
                return true;
            }
            if (e.type == ENET_EVENT_TYPE_DISCONNECT) {
                const int id = e.peer->data ? int(reinterpret_cast<intptr_t>(e.peer->data)) - 1 : 0;
                e.peer->data = nullptr;
                peers.erase(id);
                out = {NetEvent::Left, id, {}};
                return true;
            }
            if (e.type == ENET_EVENT_TYPE_RECEIVE) {
                out = {NetEvent::Data, idOf(e.peer), Bytes(e.packet->data, e.packet->data + e.packet->dataLength)};
                enet_packet_destroy(e.packet);
                return true;
            }
        }
        return false;
    }
    void send(int peer, const Bytes& b) override {
        const auto it = peers.find(peer);
        if (it == peers.end()) return;
        ENetPacket* p = enet_packet_create(b.data(), b.size(), ENET_PACKET_FLAG_RELIABLE);
        if (p && enet_peer_send(it->second, 0, p) < 0) enet_packet_destroy(p);
        enet_host_flush(host);
    }
    void drop(int peer) override { if (const auto it = peers.find(peer); it != peers.end()) enet_peer_disconnect_later(it->second, 0); }
    void kick(int peer) override { // frees the slot now; a silent peer would never agree to a polite disconnect
        if (const auto it = peers.find(peer); it != peers.end()) { enet_peer_reset(it->second); it->second->data = nullptr; peers.erase(it); }
    }
    int idOf(ENetPeer* p) {
        if (!p->data) { const int id = nextId++; p->data = reinterpret_cast<void*>(intptr_t(id) + 1); peers[id] = p; }
        return int(reinterpret_cast<intptr_t>(p->data)) - 1;
    }
};
std::string text(const ENetAddress& a) { char b[64] = {}; return enet_address_get_host_ip(&a, b, sizeof b) == 0 ? b : ""; }
constexpr u32 kMagic = 0x4D465231; // "1RFM"
struct Socket {
    ENetSocket s = ENET_SOCKET_NULL;
    Socket() { ready(); s = enet_socket_create(ENET_SOCKET_TYPE_DATAGRAM); if (s != ENET_SOCKET_NULL) enet_socket_set_option(s, ENET_SOCKOPT_NONBLOCK, 1); }
    ~Socket() { if (s != ENET_SOCKET_NULL) enet_socket_destroy(s); }
    Socket(const Socket&) = delete;
    Socket& operator=(const Socket&) = delete;
    void send(const ENetAddress& to, Bytes& b) const { ENetBuffer v; v.data = b.data(); v.dataLength = b.size(); if (s != ENET_SOCKET_NULL) enet_socket_send(s, &to, &v, 1); }
    bool receive(ENetAddress& from, Bytes& b) const {
        b.resize(512);
        ENetBuffer v; v.data = b.data(); v.dataLength = b.size();
        const int n = s == ENET_SOCKET_NULL ? 0 : enet_socket_receive(s, &from, &v, 1);
        if (n <= 0) return false;
        b.resize(size_t(n));
        return true;
    }
};
} // namespace

std::unique_ptr<Link> hostLink(u16 port, bool here, u16* used) {
    ready();
    auto l = std::make_unique<EnetLink>();
    ENetAddress a{};
    a.host = ENET_HOST_ANY; a.port = port;
    if (here) enet_address_set_host_ip(&a, "127.0.0.1");
    l->host = enet_host_create(&a, 8, 1, 0, 0);
    if (!l->host) throw std::runtime_error("Could not open the game to others. Is another game being hosted on this computer?");
    l->host->maximumPacketSize = 1 << 20;
    if (used) *used = l->host->address.port;
    return l;
}
std::unique_ptr<Link> joinLink(const std::string& address) {
    ready();
    std::string name = address;
    name.erase(std::remove(name.begin(), name.end(), ' '), name.end());
    ENetAddress a{};
    a.port = kPort;
    if (const size_t c = name.rfind(':'); c != std::string::npos) {
        const std::string p = name.substr(c + 1);
        if (p.empty() || p.size() > 5 || p.find_first_not_of("0123456789") != std::string::npos || std::stoi(p) < 1 || std::stoi(p) > 65535) throw std::runtime_error("The number after the colon is not a port");
        a.port = u16(std::stoi(p));
        name.resize(c);
    }
    if (name.empty()) throw std::runtime_error("Type the address the host sees on their screen");
    if (enet_address_set_host(&a, name.c_str()) < 0) throw std::runtime_error("There is no computer called " + name);
    auto l = std::make_unique<EnetLink>();
    l->host = enet_host_create(nullptr, 1, 1, 0, 0);
    if (!l->host) throw std::runtime_error("The network could not be started");
    l->host->maximumPacketSize = 1 << 20;
    ENetPeer* p = enet_host_connect(l->host, &a, 1, 0);
    if (!p) throw std::runtime_error("The network could not be started");
    enet_peer_timeout(p, 16, 4000, 7000);
    (void)l->idOf(p);
    return l;
}
std::string ownAddress() { // the address used towards the outside; nothing is sent for this
    try {
        const Socket s;
        ENetAddress a{};
        enet_address_set_host_ip(&a, "192.0.2.1"); a.port = 9;
        if (s.s == ENET_SOCKET_NULL || enet_socket_connect(s.s, &a) < 0 || enet_socket_get_address(s.s, &a) < 0) return "";
        const std::string t = text(a);
        return t == "0.0.0.0" || t == "127.0.0.1" ? "" : t;
    } catch (const std::runtime_error&) { return ""; }
}

struct Beacon::Impl { Socket s; };
Beacon::Beacon() : i_(std::make_unique<Impl>()) {
    ENetAddress a{};
    a.host = ENET_HOST_ANY; a.port = kFindPort;
    enet_socket_set_option(i_->s.s, ENET_SOCKOPT_REUSEADDR, 1);
    if (enet_socket_bind(i_->s.s, &a) < 0) { enet_socket_destroy(i_->s.s); i_->s.s = ENET_SOCKET_NULL; } // others can still type the address
}
Beacon::~Beacon() = default;
void Beacon::answer(const std::string& name, u16 port, u8 players, bool open) {
    ENetAddress from{};
    Bytes b;
    for (int i = 0; i < 20 && i_->s.receive(from, b); i++) {
        try { Reader r{b}; if (r.get<u32>() != kMagic || r.get<u8>() != 1 || !open) continue; } catch (const std::runtime_error&) { continue; }
        Writer w;
        w.put(kMagic); w.put(u8(2)); w.put(port); w.put(players); std::string n = name; w(n);
        i_->s.send(from, w.out);
    }
}
struct Finder::Impl { Socket s; float next = 0; struct Seen { Found f; float age = 0; }; std::vector<Seen> seen; std::vector<Found> list; };
Finder::Finder() : i_(std::make_unique<Impl>()) { enet_socket_set_option(i_->s.s, ENET_SOCKOPT_BROADCAST, 1); }
Finder::~Finder() = default;
void Finder::look(float dt) {
    if ((i_->next -= dt) <= 0) {
        i_->next = 1;
        Writer w;
        w.put(kMagic); w.put(u8(1));
        ENetAddress all{};
        all.port = kFindPort;
        for (const char* to : {"255.255.255.255", "127.0.0.1"}) { enet_address_set_host_ip(&all, to); i_->s.send(all, w.out); }
    }
    for (auto& g : i_->seen) g.age += dt;
    std::erase_if(i_->seen, [](const auto& g) { return g.age > 3.5f; });
    ENetAddress from{};
    Bytes b;
    for (int i = 0; i < 40 && i_->s.receive(from, b); i++) {
        try {
            Reader r{b};
            if (r.get<u32>() != kMagic || r.get<u8>() != 2) continue;
            const u16 port = r.get<u16>();
            Found f;
            r(f.players); r(f.name);
            f.name = f.name.substr(0, 16);
            for (char& c : f.name) if (c < 32 || c > 126) c = '?';
            f.address = text(from) + (port == kPort ? "" : ":" + std::to_string(port));
            const auto same = std::find_if(i_->seen.begin(), i_->seen.end(), [&](const auto& g) { return g.f.address == f.address || (g.f.name == f.name && (text(from) == "127.0.0.1" || g.f.address.starts_with("127."))); });
            if (same != i_->seen.end()) *same = {f, 0};
            else if (i_->seen.size() < 6) i_->seen.push_back({f, 0});
        } catch (const std::runtime_error&) {}
    }
    i_->list.clear();
    for (const auto& g : i_->seen) i_->list.push_back(g.f);
}
const std::vector<Found>& Finder::games() const { return i_->list; }
} // namespace rf

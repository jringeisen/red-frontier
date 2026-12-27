// Carries packets between computers. The rules of a shared match (session.h) only know this much.
#pragma once
#include "sim/bytes.h"
#include <memory>

namespace rf {
constexpr u16 kPort = 47630, kFindPort = 47631;
struct NetEvent { enum What : u8 { Joined, Left, Data } what = Data; int peer = 0; Bytes data; };
class Link { // packets to one peer arrive complete and in order, or the peer is reported as gone
public:
    virtual ~Link() = default;
    virtual bool next(NetEvent& e) = 0;              // false: nothing more for now
    virtual void send(int peer, const Bytes& b) = 0;
    virtual void drop(int peer) = 0;                 // after what was sent has gone out
    virtual void kick(int peer) { drop(peer); }      // at once, without waiting for the peer to agree (frees its slot even if it is silent)
};
// Real networks. Both throw std::runtime_error with a sentence for the player.
std::unique_ptr<Link> hostLink(u16 port, bool thisComputerOnly = false, u16* used = nullptr); // port 0: any free one
std::unique_ptr<Link> joinLink(const std::string& address);         // "192.168.1.5" or "name:port". The host is peer 0
std::string ownAddress();                                           // on the local network; "" if there is none

// Finding games on the local network
struct Found { std::string name, address; u8 players = 0; };
class Beacon { // answers those who look
public:
    Beacon(); ~Beacon();
    void answer(const std::string& name, u16 port, u8 players, bool open);
private:
    struct Impl; std::unique_ptr<Impl> i_;
};
class Finder {
public:
    Finder(); ~Finder();
    void look(float dt);                             // call every frame
    const std::vector<Found>& games() const;
private:
    struct Impl; std::unique_ptr<Impl> i_;
};
} // namespace rf

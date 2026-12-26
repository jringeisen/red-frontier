// A shared match. Every computer runs the whole simulation; only orders travel. The host
// collects everybody's orders into turns of kTurnTicks steps and sends the same turns to all,
// so all games stay equal. Nobody steps past the last turn they have been given.
#pragma once
#include "net/link.h"
#include "sim/sim.h"
#include <deque>
#include <map>

namespace rf {
constexpr u32 kTurnTicks = 2, kProtocol = 1, kCompareTicks = 100; // games are compared every 5 s
constexpr u32 kMostBehind = 25;                                    // turns before the others wait

struct MatchSetup { u64 seed = 1; u8 computers = 0, level = 1; };  // besides the people

class Session {
public:
    enum class Phase { Joining, Lobby, Loading, Playing, Over }; // Over: `why` says it
    Session(std::unique_ptr<Link> link, bool hosting, std::string name, u64 rules);

    void poll();                                  // often, also while waiting
    Phase phase() const { return phase_; }
    bool hosting() const { return host_; }
    const std::string& why() const { return why_; }
    bool parted() const { return parted_; }       // Over because the games no longer match
    // Before the match
    const std::vector<std::string>& people() const { return people_; } // in the order of their colonies
    u8 me() const { return me_; }
    const MatchSetup& setup() const { return setup_; }
    void change(MatchSetup s);                    // host
    void begin();                                 // host
    void loaded();                                // this computer has set the match up
    // During it
    void order(Command c);
    bool seal();                                  // host, every kTurnTicks steps of its clock: closes a turn. False: somebody is too far behind
    bool take(std::vector<Command>& orders);      // the next turn, if it is here
    size_t waiting() const { return turns_.size(); }
    void done(u32 tick, u64 hash);                // a turn has been played; hash only every kCompareTicks
    std::string slowest() const;                  // whom everybody waits for, or ""

private:
    struct Member { int peer = -1; std::string name; bool here = false, ready = false, gone = false; u32 turn = 0; u32 orders = 0; };
    void hostData(int peer, Reader r);
    void guestData(Reader r);
    void left(int peer);
    void tellLobby();
    void all(const Bytes& b);
    void compare(u32 tick, u64 hash, bool own);
    void stop(std::string why) { if (phase_ != Phase::Over) { phase_ = Phase::Over; why_ = std::move(why); } }
    Member* member(int peer) { for (Member& m : members_) if (m.peer == peer) return &m; return nullptr; }

    std::unique_ptr<Link> link_;
    bool host_, parted_ = false;
    Phase phase_ = Phase::Joining;
    std::string why_, name_, slow_;
    u64 rules_;
    std::vector<std::string> people_;
    u8 me_ = 0;
    MatchSetup setup_;
    std::vector<Member> members_;                 // host: itself first
    std::vector<Command> open_;                   // host: orders for the next turn
    std::deque<std::vector<Command>> turns_;
    u32 sealed_ = 0, played_ = 0;
    std::map<u32, u64> mine_;                     // host: its own hashes
    std::map<u32, std::vector<u64>> theirs_;
};
std::string cleanName(const std::string& s);      // plain letters, at most 14
} // namespace rf

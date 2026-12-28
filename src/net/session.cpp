#include "net/session.h"
#include <algorithm>

namespace rf {
enum class Msg : u8 { Hello = 1, Order, Ready, Done, Refuse, Lobby, Begin, Turn, Slow, Parted };

std::string cleanName(const std::string& s) {
    std::string o;
    for (char c : s) if (c >= 32 && c < 127 && o.size() < 14 && !(o.empty() && c == ' ')) o += c;
    while (!o.empty() && o.back() == ' ') o.pop_back();
    return o.empty() ? "Player" : o;
}
template <class A> static void archive(A& a, MatchSetup& s) { a(s.seed); a(s.computers); a(s.level); }
template <class A> static void names(A& a, std::vector<std::string>& v) { each(a, v, 4, [](A& b, std::string& s) { b(s); if constexpr (A::reading) s = cleanName(s); }); }
static Writer start(Msg m) { Writer w; w.put(m); return w; }

Session::Session(std::unique_ptr<Link> link, bool hosting, std::string name, u64 rules) : link_(std::move(link)), host_(hosting), name_(cleanName(name)), rules_(rules) {
    if (!host_) return;
    members_.push_back({-1, name_, true});
    people_ = {name_};
    phase_ = Phase::Lobby;
}

void Session::poll() {
    NetEvent e;
    while (link_ && link_->next(e)) {
        try {
            if (host_) {
                if (e.what == NetEvent::Joined) { pending_.push_back({e.peer, std::chrono::steady_clock::now()}); continue; } // it has to say hello first
                forget(e.peer); // it spoke or left: no longer a silent visitor
                if (e.what == NetEvent::Left) left(e.peer);
                else hostData(e.peer, Reader{e.data});
            } else if (e.what == NetEvent::Joined) {
                Writer w = start(Msg::Hello);
                w.put(kProtocol); w.put(rules_); w(name_);
                link_->send(0, w.out);
            } else if (e.what == NetEvent::Left) stop(phase_ == Phase::Joining ? "Nobody answers at that address" : "The host has left");
            else guestData(Reader{e.data});
        } catch (const std::runtime_error&) { // nonsense: no longer listened to
            if (host_) { link_->drop(e.peer); left(e.peer); } else stop("The host sent something this game does not understand");
        }
        if (phase_ == Phase::Over && !host_) return;
    }
    if (host_) dropSilent();
}
// A visitor that connects but never says hello would otherwise hold one of the host's few slots forever.
void Session::dropSilent() {
    const auto now = std::chrono::steady_clock::now();
    for (size_t i = 0; i < pending_.size();) {
        if (now - pending_[i].second > kHelloBy) { if (link_) link_->kick(pending_[i].first); pending_.erase(pending_.begin() + i); }
        else i++;
    }
}
void Session::all(const Bytes& b) { for (const Member& m : members_) if (m.peer >= 0 && !m.gone) link_->send(m.peer, b); }

// ---- before the match ------------------------------------------------------------------
void Session::tellLobby() {
    people_.clear();
    for (const Member& m : members_) people_.push_back(m.name);
    setup_.computers = u8(std::min<size_t>(setup_.computers, 4 - people_.size()));
    for (size_t i = 0; i < members_.size(); i++) if (members_[i].peer >= 0) {
        Writer w = start(Msg::Lobby);
        w.put(u8(i)); archive(w, setup_); names(w, people_);
        link_->send(members_[i].peer, w.out);
    }
}
void Session::change(MatchSetup s) { if (host_ && phase_ == Phase::Lobby) { setup_ = s; tellLobby(); } }
void Session::begin() {
    if (!host_ || phase_ != Phase::Lobby) return;
    tellLobby();
    phase_ = Phase::Loading;
    Writer w = start(Msg::Begin);
    all(w.out);
}
void Session::loaded() {
    if (phase_ != Phase::Loading) return;
    if (!host_) { link_->send(0, start(Msg::Ready).out); phase_ = Phase::Playing; return; }
    members_[0].ready = true;
}

// ---- host --------------------------------------------------------------------------------
void Session::hostData(int peer, Reader r) {
    const Msg what = r.get<Msg>();
    if (what == Msg::Hello) {
        if (member(peer)) throw std::runtime_error("twice");
        const u32 protocol = r.get<u32>();
        const u64 rules = r.get<u64>();
        std::string name;
        r(name);
        const char* no = protocol != kProtocol || rules != rules_ ? "The host has another version of the game" : phase_ != Phase::Lobby ? "That match has already begun" : members_.size() >= 4 ? "That game is full" : nullptr;
        if (no) { Writer w = start(Msg::Refuse); std::string t = no; w(t); link_->send(peer, w.out); link_->drop(peer); return; }
        name = cleanName(name);
        const std::string plain = name.substr(0, 12);
        for (int n = 2; std::any_of(members_.begin(), members_.end(), [&](const Member& m) { return m.name == name; }); n++) name = plain + " " + std::to_string(n);
        members_.push_back({peer, name, true});
        tellLobby();
        return;
    }
    Member* m = member(peer);
    if (!m || m->gone) return;
    if (what == Msg::Ready) m->ready = true;
    else if (what == Msg::Done) {
        m->turn = r.get<u32>();
        if (m->turn > sealed_) throw std::runtime_error("ahead of time");
        if (const u32 tick = r.get<u32>()) compare(tick, r.get<u64>(), false);
    } else if (what == Msg::Order) {
        Command c;
        archive(r, c);
        // Who gave the order is known from where it came, whatever it says itself
        c.player = u8(m - members_.data());
        if (c.type < CommandType::Move || (c.type > CommandType::Train && c.type != CommandType::Plant && c.type != CommandType::Road && c.type != CommandType::Cargo && c.type != CommandType::Send) || phase_ != Phase::Playing) return;
        if (++m->orders <= 60) open_.push_back(std::move(c));
    } else throw std::runtime_error("unknown");
}
void Session::left(int peer) {
    Member* m = member(peer);
    if (!m || m->gone) return;
    if (phase_ == Phase::Lobby) { members_.erase(members_.begin() + (m - members_.data())); tellLobby(); return; }
    m->gone = true; // the computer takes over, in the same turn for everybody
    Command c;
    c.type = CommandType::Handover; c.player = u8(m - members_.data()); c.building = 1;
    open_.push_back(c);
}
bool Session::seal() {
    if (!host_) return true;
    if (phase_ == Phase::Loading) {
        for (const Member& m : members_) if (!m.ready && !m.gone) { slow_ = m.name; return false; }
        phase_ = Phase::Playing;
    }
    if (phase_ != Phase::Playing) return false;
    std::string slow;
    for (const Member& m : members_) if (m.peer >= 0 && !m.gone && sealed_ - m.turn > kMostBehind) slow = m.name;
    if (slow != slow_) { slow_ = slow; Writer w = start(Msg::Slow); w(slow); all(w.out); }
    if (!slow.empty()) return false;
    Writer w = start(Msg::Turn);
    w.put(++sealed_);
    each(w, open_, 1000, [](Writer& a, Command& c) { rf::archive(a, c); });
    all(w.out);
    turns_.push_back(std::move(open_));
    open_.clear();
    for (Member& m : members_) m.orders = 0;
    return true;
}
void Session::compare(u32 tick, u64 hash, bool own) {
    if (own) mine_[tick] = hash; else if (theirs_[tick].size() < 8) theirs_[tick].push_back(hash);
    while (mine_.size() > 40) mine_.erase(mine_.begin());
    while (theirs_.size() > 40) theirs_.erase(theirs_.begin());
    const auto a = mine_.find(tick);
    const auto b = theirs_.find(tick);
    if (a == mine_.end() || b == theirs_.end()) return;
    for (u64 h : b->second) if (h != a->second) { all(start(Msg::Parted).out); parted_ = true; stop("The games no longer match"); return; }
    theirs_.erase(b);
}

// ---- everybody ------------------------------------------------------------------------------
void Session::guestData(Reader r) {
    switch (r.get<Msg>()) {
    case Msg::Refuse: { std::string t; r(t); stop(t.substr(0, 80)); break; }
    case Msg::Lobby:
        if (phase_ != Phase::Joining && phase_ != Phase::Lobby) throw std::runtime_error("late");
        r(me_); archive(r, setup_); names(r, people_);
        if (me_ >= people_.size() || people_.size() + setup_.computers > 4) throw std::runtime_error("bad lobby");
        phase_ = Phase::Lobby;
        break;
    case Msg::Begin: if (phase_ != Phase::Lobby) throw std::runtime_error("late"); phase_ = Phase::Loading; break;
    case Msg::Turn: {
        if (phase_ != Phase::Playing || r.get<u32>() != ++sealed_) throw std::runtime_error("a turn is missing");
        if (turns_.size() >= kMaxBuffered) throw std::runtime_error("the host is sending turns faster than the game can play them");
        std::vector<Command> t;
        each(r, t, 1000, [](Reader& a, Command& c) { rf::archive(a, c); });
        turns_.push_back(std::move(t));
        break;
    }
    case Msg::Slow: r(slow_); slow_ = slow_.empty() ? "" : cleanName(slow_); break;
    case Msg::Parted: parted_ = true; stop("The games no longer match"); break;
    default: throw std::runtime_error("unknown");
    }
}
void Session::order(Command c) {
    c.player = me_;
    if (phase_ != Phase::Playing) return;
    if (host_) { open_.push_back(std::move(c)); return; }
    Writer w = start(Msg::Order);
    archive(w, c);
    link_->send(0, w.out);
}
bool Session::take(std::vector<Command>& orders) {
    if (turns_.empty()) return false;
    orders = std::move(turns_.front());
    turns_.pop_front();
    return true;
}
void Session::done(u32 tick, u64 hash) {
    played_++;
    const bool look = tick % kCompareTicks == 0;
    if (host_) { members_[0].turn = played_; if (look) compare(tick, hash, true); return; }
    Writer w = start(Msg::Done);
    w.put(played_); w.put(look ? tick : 0u); if (look) w.put(hash);
    link_->send(0, w.out);
}
std::string Session::slowest() const { return slow_; }
} // namespace rf

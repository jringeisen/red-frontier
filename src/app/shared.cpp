// A match shared with other computers: keeping the clock, and going on alone when it ends.
#include "app/game.h"
#include <algorithm>

namespace rf {
constexpr float kTurnTime = float(kTurnTicks) / kTicksPerSecond;

void Game::host(u16 port, bool here) {
    try {
        net_ = std::make_unique<Session>(hostLink(port, here, &port_), true, settings.name, sim_.data().digest(true));
        net_->change({setup_.seed, 0, u8(setup_.level), 0, 0, u8(setup_.region)});
        if (!here) { beacon_ = std::make_unique<Beacon>(); ownAddress_ = ownAddress(); }
        finder_.reset();
        note_.clear();
        if (screen_ != Screen::Lobby) open(Screen::Lobby);
    } catch (const std::runtime_error& e) { net_.reset(); note_ = e.what(); }
}
void Game::join(const std::string& address) {
    if (net_) return;
    note_.clear();
    try { net_ = std::make_unique<Session>(joinLink(address), false, settings.name, sim_.data().digest(true)); }
    catch (const std::runtime_error& e) { note_ = e.what(); }
}
void Game::updateNet(float dt) {
    if (finder_) finder_->look(dt);
    if (!net_) return;
    net_->poll();
    if (beacon_) beacon_->answer(settings.name, port_, u8(net_->people().size()), net_->phase() == Session::Phase::Lobby && net_->people().size() < net_->room());
    switch (net_->phase()) {
    case Session::Phase::Joining: break;
    case Session::Phase::Lobby: if (screen_ != Screen::Lobby) { finder_.reset(); open(Screen::Lobby); } break;
    case Session::Phase::Loading:
        if (!playing_) {
            const MatchSetup m = net_->setup();
            if (m.kept) { if (!resumeShared()) return; break; }
            cfg_.gift = {}; cfg_.seed = setup_.seed = m.seed; cfg_.humans = i32(net_->people().size()); cfg_.team = true;
            // The difficulty comes from the host over the network: keep it in range, or a bad host could read past the list.
            cfg_.level = setup_.level = std::clamp<i32>(m.level, 0, std::max(0, i32(sim_.data().match.levels.size()) - 1));
            cfg_.rivals = setup_.rivals = cfg_.humans + m.computers - 1;
            cfg_.region = m.region < sim_.data().regions.size() ? m.region : u8(0); // from the network, too
            me_ = net_->me();
            names_ = {};
            for (size_t i = 0; i < net_->people().size() && i < 4; i++) names_[i] = net_->people()[i];
            restart(Sim(GameData(sim_.data()), cfg_));
            if (me_ >= sim_.players()) { toMain(); note_ = "That map has no room for everybody"; return; }
            playing_ = true; ticksLeft_ = 0; sealIn_ = stalled_ = 0;
            regionAdvice();
            net_->loaded();
        }
        break;
    case Session::Phase::Playing: break;
    case Session::Phase::Over: {
        const std::string why = net_->why();
        if (playing_) { playAlone(why); return; }
        net_.reset(); beacon_.reset();
        if (screen_ == Screen::Lobby) back();
        note_ = why;
        return;
    }
    }
    if (net_->hosting() && playing_) { // the host's clock is everybody's clock
        sealIn_ += dt;
        while (sealIn_ >= kTurnTime) { if (!net_->seal()) { sealIn_ = kTurnTime * 0.9f; break; } sealIn_ -= kTurnTime; }
    }
    stalled_ += dt;
}
// A saved game goes on. All computers do exactly the same here, so all games stay equal.
bool Game::resumeShared() {
    const MatchSetup m = net_->setup();
    try {
        Sim s = Sim::load(GameData(sim_.data()), net_->kept());
        if (!s.team() || s.players() != m.kept || s.seed() != m.seed || s.tick() != m.tick) throw std::runtime_error("bad data");
        cfg_.gift = {}; cfg_.seed = setup_.seed = s.seed(); cfg_.humans = i32(net_->people().size()); cfg_.team = true;
        cfg_.level = setup_.level = std::clamp<i32>(m.level, 0, std::max(0, i32(sim_.data().match.levels.size()) - 1));
        cfg_.rivals = setup_.rivals = i32(s.players()) - 1; cfg_.region = s.region();
        me_ = net_->me();
        names_ = {};
        for (size_t i = 0; i < net_->homes().size(); i++) names_[i] = net_->homes()[i];
        for (size_t i = 0; i < net_->people().size(); i++) names_[net_->seats()[i]] = net_->people()[i];
        const bool same = net_->hosting() && !openedView_.empty() && openedView_[0] == me_; // the camera as it was
        try { restart(std::move(s), same ? &openedView_ : nullptr); } catch (const std::runtime_error&) { restart(Sim::load(GameData(sim_.data()), net_->kept())); }
    } catch (const std::runtime_error&) { toMain(); note_ = "The saved game cannot be read"; return false; }
    for (u8 p = 0; p < sim_.players(); p++) {
        const auto& seats = net_->seats();
        const bool here = std::find(seats.begin(), seats.end(), p) != seats.end();
        if (here != sim_.computer(p)) continue; // as it should be
        Command c; c.type = CommandType::Handover; c.tick = sim_.tick(); c.player = p; c.building = u8(setup_.level); c.object = here;
        sim_.queue(c);
    }
    if (sim_.tick() % kTurnTicks) { sim_.step(); tickViews(); } // turns begin at even steps
    playing_ = true; ticksLeft_ = 0; sealIn_ = stalled_ = 0;
    net_->loaded();
    toast("Welcome back");
    return true;
}
// A little faster while turns pile up, so a hiccup is made good unnoticed
float Game::netPace() const {
    const size_t steps = net_->waiting() * kTurnTicks + ticksLeft_;
    return net_->hosting() || steps <= 5 ? 1.f : steps <= 20 ? 1.15f : 5.f;
}
bool Game::turnHere() {
    if (ticksLeft_) return true;
    std::vector<Command> orders;
    if (!net_->take(orders)) return false;
    for (Command& c : orders) {
        if (c.type == CommandType::Handover && c.player != me_ && c.player < sim_.players()) say(colonyName(c.player) + " has left. The computer runs that colony now", true);
        if ((c.type == CommandType::Plant || c.type == CommandType::Road) && c.player == me_) sown(c);
        c.tick = sim_.tick();
        sim_.queue(std::move(c));
    }
    ticksLeft_ = kTurnTicks;
    stalled_ = 0;
    return true;
}
void Game::turnPlayed() {
    if (--ticksLeft_) return;
    net_->done(sim_.tick(), sim_.tick() % kCompareTicks ? 0 : sim_.hash());
}
void Game::playAlone(const std::string& why) {
    for (u8 p = 0; p < sim_.players(); p++) if (p != me_ && !sim_.computer(p)) { Command c; c.type = CommandType::Handover; c.tick = sim_.tick(); c.player = p; c.building = u8(setup_.level); sim_.queue(c); }
    net_.reset(); beacon_.reset(); ticksLeft_ = 0;
    say(why + ". You play on alone; computers run the other colonies", true);
}
void Game::drawWaiting(UiCanvas& ui) {
    if (!net_ || !playing_ || stalled_ < 0.8f) return;
    const float s = uiScale();
    const std::string who = net_->slowest(), t = who.empty() || who == settings.name ? "Waiting for the others" : "Waiting for " + who;
    const float w = ui.textWidth(18 * s, t) + 40 * s;
    ui.panel((size_.x - w) / 2, size_.y * 0.3f, w, 42 * s, s, 0.94f);
    ui.text((size_.x - w) / 2 + 20 * s, size_.y * 0.3f + 10 * s, 18 * s, rgba(0xffc861), t);
}
} // namespace rf

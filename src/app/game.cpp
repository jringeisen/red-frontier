#include "app/game.h"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <glm/gtc/constants.hpp>
#include <glm/gtx/quaternion.hpp>

namespace rf {
static const glm::vec4 kPick(0.25f, 1.25f, 0.80f, 0.95f);

static GameData tuned(const std::string& dir, const std::function<void(GameData&)>& f) { GameData d = GameData::load(dir); if (f) f(d); return d; }
Game::Game(const std::string& dataDir, u64 seed, i32 rovers, Mode mode, const std::function<void(GameData&)>& tune, Setup setup)
    : sim_(tuned(dataDir, tune), {seed, rovers, mode != Mode::DrivingOnly, mode == Mode::Sandbox, mode == Mode::Match, setup.rivals, setup.level, setup.watch, {}, 1, false, u8(setup.region)}),
      cfg_{seed, rovers, mode != Mode::DrivingOnly, mode == Mode::Sandbox, mode == Mode::Match, setup.rivals, setup.level, setup.watch, {}, 1, false, u8(setup.region)}, setup_(setup) {
    setup_.seed = seed;
    landingRules_ = LandingRules::load(dataDir); voyageRules_ = VoyageRules::load(dataDir);
    if (mode == Mode::Match && (setup.ask || setup.menu)) { screen_ = setup.menu ? Screen::Main : Screen::Start; playing_ = false; if (!setup.menu) behind_ = {Screen::Main}; }
    ground_.build(sim_.terrain(), seed);
    views_.resize(sim_.units().size());
    tickViews();
    for (size_t i = 0; i < views_.size(); i++) { views_[i].prev = views_[i].cur; views_[i].prevH = views_[i].curH; }
    updateViews(10);
    cam_.lookAt(toMetres(sim_.terrain().start()), 62, 0.55f);
}

void Game::issue(Command c) {
    if (c.type == CommandType::Plant || c.type == CommandType::Road) {} // heard once a stroke
    else if (c.type == CommandType::Place) hear(Sound::Place, 0.7f);
    else if (c.type == CommandType::Demolish) hear(Sound::Unload, 0.7f);
    else if (!c.units.empty()) hear(Sound::Order, 0.5f);
    commandsSent++;
    if (net_) { net_->order(std::move(c)); return; } // comes back in a turn, for everybody at once
    c.player = me_; c.tick = sim_.tick(); sim_.queue(std::move(c));
}

std::vector<Pickable> Game::pickables() const {
    std::vector<Pickable> v;
    for (size_t i = 0; i < views_.size(); i++) {
        const Unit& u = sim_.units()[i];
        if (views_[i].seen) v.push_back({u.id, u.owner, u.type, views_[i].pos + glm::vec3(0, 1.3f, 0), float(sim_.typeOf(u).radius) / kMetre});
    }
    return v;
}
glm::vec3 Game::unitPoint(UnitId id) const {
    const Unit* u = sim_.find(id);
    return u ? views_[size_t(u - sim_.units().data())].pos + glm::vec3(0, 1.3f, 0) : glm::vec3(0);
}

// ---- input ----------------------------------------------------------------
void Game::handle(const SDL_Event& e) {
    if (screen_ != Screen::None && handleScreen(e)) return;
    switch (e.type) {
    case SDL_EVENT_QUIT: quit = true; break;
    case SDL_EVENT_WINDOW_FOCUS_LOST: focus_ = false; keys_.clear(); mods_ = SDL_KMOD_NONE; leftDown_ = dragging_ = middleDown_ = mapDrag_ = stroke_ = false; break;
    case SDL_EVENT_WINDOW_FOCUS_GAINED: focus_ = true; break;
    case SDL_EVENT_WINDOW_MOUSE_LEAVE: mouseIn_ = false; break;
    case SDL_EVENT_WINDOW_MOUSE_ENTER: mouseIn_ = true; break;
    case SDL_EVENT_MOUSE_MOTION: {
        const glm::vec2 p = glm::vec2(e.motion.x, e.motion.y) * density_;
        if (middleDown_) cam_.rotate((p.x - mouse_.x) / size_.x * 4.f);
        mouse_ = p;
        mouseIn_ = true;
        if (mapDrag_) lookOnMap(mouse_);
        if (leftDown_ && glm::length(mouse_ - press_) > 6 * density_) dragging_ = true;
        break;
    }
    case SDL_EVENT_MOUSE_BUTTON_DOWN: {
        mouse_ = glm::vec2(e.button.x, e.button.y) * density_;
        if (e.button.button == SDL_BUTTON_LEFT) {
            if (const int hit = buttonAt(mouse_)) { press(hit); break; }
        }
        if (e.button.button == SDL_BUTTON_RIGHT && !placing_ && !planting_) { // on a picture: what it is
            const int hit = buttonAt(mouse_);
            if (hit > 0 && hit < int(sim_.data().buildings.size())) { press(InfoBuilding + hit); break; }
            if (hit > PlantKind0 && hit < PlantKind0 + int(kPlantKinds)) { press(InfoAir + hit - PlantKind0); break; }
        }
        if (const Rect m = mapRect(); m.w > 0 && !(progress_ && !mapWide()) && mouse_.x >= m.x && mouse_.y >= m.y && mouse_.x < m.x + m.w && mouse_.y < m.y + m.h) {
            if (e.button.button == SDL_BUTTON_LEFT) { mapDrag_ = true; lookOnMap(mouse_); }
            if (e.button.button == SDL_BUTTON_RIGHT && !sel_.ids().empty()) {
                Command c;
                c.units = sel_.ids();
                c.target = toSim(glm::clamp((mouse_ - glm::vec2(m.x, m.y)) / m.w * 1024.f, glm::vec2(1), glm::vec2(Ground::kQuads - 1)));
                issue(c);
                markers_.push_back({sitePoint(c.target), 0});
            }
            break;
        }
        if (e.button.button != SDL_BUTTON_MIDDLE && overPanel(mouse_)) break;
        if (planting_ && e.button.button != SDL_BUTTON_MIDDLE) { if (e.button.button == SDL_BUTTON_LEFT) beginField(); else if (stroke_) stroke_ = false; else planting_ = 0; break; }
        if (placing_) {
            if (e.button.button == SDL_BUTTON_LEFT) { placeHere(mod(SDL_KMOD_SHIFT)); break; }
            if (e.button.button == SDL_BUTTON_RIGHT) { placing_ = 0; break; }
        }
        if (e.button.button == SDL_BUTTON_LEFT) { leftDown_ = true; dragging_ = false; press_ = mouse_; }
        if (e.button.button == SDL_BUTTON_RIGHT) rightClick(mouse_);
        if (e.button.button == SDL_BUTTON_MIDDLE) middleDown_ = true;
        break;
    }
    case SDL_EVENT_MOUSE_BUTTON_UP:
        mouse_ = glm::vec2(e.button.x, e.button.y) * density_;
        if (e.button.button == SDL_BUTTON_LEFT) { mapDrag_ = false; endField(); }
        if (e.button.button == SDL_BUTTON_LEFT && leftDown_) { leftRelease(mouse_); leftDown_ = dragging_ = false; }
        if (e.button.button == SDL_BUTTON_MIDDLE) middleDown_ = false;
        break;
    case SDL_EVENT_MOUSE_WHEEL: cam_.zoom(std::clamp(e.wheel.y, -4.f, 4.f), mouse_, ground_); break;
    case SDL_EVENT_KEY_UP: keys_.erase(e.key.scancode); mods_ = e.key.mod; break;
    case SDL_EVENT_KEY_DOWN: {
        mods_ = e.key.mod;
        const SDL_Scancode k = e.key.scancode;
        const bool cmd = mod(SDL_KMOD_CTRL) || mod(SDL_KMOD_GUI);
        if (!cmd) keys_.insert(k);
        if (e.key.repeat) break;
        if (k >= SDL_SCANCODE_1 && k <= SDL_SCANCODE_0) {
            const auto n = static_cast<size_t>((k - SDL_SCANCODE_1 + 1) % 10);
            if (!cmd && !mod(SDL_KMOD_ALT) && keys2_) { chooseBuilding(n ? n : 10); break; }
            // Option also works: macOS can reserve Ctrl+number for switching desktops
            if (cmd || mod(SDL_KMOD_ALT)) {
                sel_.saveGroup(n);
                toast("Group " + std::to_string(n) + " set: " + std::to_string(sel_.ids().size()) + (sel_.ids().size() == 1 ? " unit" : " units"));
            } else if (sel_.recallGroup(n)) {
                building_ = deposit_ = 0;
                if (lastGroup_ == n && time_ - lastGroupTime_ < 0.45f) { // twice: go there
                    glm::vec3 c(0);
                    for (UnitId id : sel_.ids()) c += unitPoint(id);
                    c /= float(sel_.ids().size());
                    cam_.jumpTo({c.x, c.z});
                }
                lastGroup_ = n; lastGroupTime_ = time_;
            }
            break;
        }
        if (cmd && k == SDL_SCANCODE_A) { std::vector<UnitId> all; for (const Unit& u : sim_.units()) if (u.owner == me_) all.push_back(u.id); sel_.set(std::move(all)); }
        if (cmd && k == SDL_SCANCODE_Q) quit = true;
        if (cmd) break;
        if (k == SDL_SCANCODE_ESCAPE) {
            if (placing_ || planting_ || keys2_) placing_ = planting_ = 0, keys2_ = stroke_ = false;
            else if (info_) info_ = 0;
            else if (dawn_ && !card_.title.empty()) card_ = {};
            else if (dawn_) closeDawn();
            else if (progress_) progress_ = false;
            else if (escMenu && sel_.ids().empty() && !building_ && !deposit_) press(OpenMenu);
            else { sel_.clear(); building_ = deposit_ = 0; }
        }
        if (k == SDL_SCANCODE_F10) press(OpenMenu);
        if (k == SDL_SCANCODE_F5) press(QuickSave);
        if (sim_.hasColony()) {
            if (k == SDL_SCANCODE_B) { keys2_ = !keys2_; planting_ = 0; if (!keys2_) placing_ = 0; }
            if (k == SDL_SCANCODE_V) nextPlant();
            if (k == SDL_SCANCODE_L) startPlanting(kLayRoad);
            if (k == SDL_SCANCODE_R && placing_) turn_ = (turn_ + 1) & 3;
            if ((k == SDL_SCANCODE_DELETE || k == SDL_SCANCODE_BACKSPACE) && building_) press(TakeDown);
            if (k == SDL_SCANCODE_I) press(IdleRovers);
            if (k == SDL_SCANCODE_T) press(Progress);
            if (keys2_) for (size_t i = 10; i < std::size(kMenuKeys); i++) if (k == kMenuKeys[i].key) { keys_.erase(k); chooseBuilding(i + 1); }
        }
        if (k == SDL_SCANCODE_X && !sel_.ids().empty()) { Command c; c.type = CommandType::Stop; c.units = sel_.ids(); issue(c); }
        if (k == SDL_SCANCODE_F1 || k == SDL_SCANCODE_H) showHelp = !showHelp;
        if (k == SDL_SCANCODE_M) press(Volume);
        if (k == SDL_SCANCODE_N && sim_.isMatch()) press(MapSize);
        if (k == SDL_SCANCODE_F3 || k == SDL_SCANCODE_P) showStats = !showStats;
        if (k == SDL_SCANCODE_F11 || k == SDL_SCANCODE_F) toggleFullscreen = true;
        if (k == SDL_SCANCODE_SPACE && !sel_.ids().empty()) {
            glm::vec3 c(0);
            for (UnitId id : sel_.ids()) c += unitPoint(id);
            c /= float(sel_.ids().size());
            cam_.jumpTo({c.x, c.z});
        }
        break;
    }
    default: break;
    }
}

void Game::leftRelease(glm::vec2 px) {
    const auto units = pickables();
    const bool add = mod(SDL_KMOD_SHIFT);
    if (dragging_) {
        auto v = pickBox(cam_, units, press_, px, me_);
        if (add) sel_.add(v); else sel_.set(std::move(v));
        building_ = deposit_ = 0;
        return;
    }
    const UnitId id = pickUnit(cam_, units, px, 15 * density_);
    const Unit* u = sim_.find(id);
    building_ = deposit_ = 0;
    if (!u || u->owner != me_) {
        if (!add) { sel_.clear(); building_ = buildingUnder(px); if (!building_) deposit_ = depositUnder(px); }
        lastClickUnit_ = 0;
        return;
    }
    if (id == lastClickUnit_ && time_ - lastClickTime_ < 0.35f) { // double-click: all of this kind on screen
        std::vector<UnitId> same;
        for (UnitId o : pickBox(cam_, units, {0, 0}, size_, me_)) if (sim_.find(o)->type == u->type) same.push_back(o);
        sel_.set(std::move(same));
    } else if (add) sel_.toggle(id);
    else sel_.set({id});
    lastClickUnit_ = id; lastClickTime_ = time_;
}

void Game::rightClick(glm::vec2 px) {
    if (sel_.ids().empty()) return;
    glm::vec3 hit;
    if (!cam_.pickGround(px, ground_, hit)) return;
    Command c;
    c.units = sel_.ids();
    bool loaded = false;
    for (UnitId id : sel_.ids()) loaded = loaded || sim_.find(id)->work.cargo > 0;
    bool brings = false; // drones serve their own colony only
    for (UnitId id : sel_.ids()) brings = brings || (sim_.find(id)->work.cargo > 0 && !sim_.flies(*sim_.find(id)));
    if (const Building* b = sim_.findBuilding(buildingUnder(px)); b && (b->owner == me_ || sim_.team()) && (!b->done || ((b->owner == me_ ? loaded : brings) && sim_.typeOf(*b).dropOff))) {
        if (!b->done && !sim_.skill(me_, PFlyers) && dronesIn(sel_.ids()) == int(sel_.ids().size())) { toast("Drones cannot build: send rovers"); hear(Sound::Refuse, 0.6f); return; }
        c.type = CommandType::Build; c.object = b->id;
        issue(c);
        markers_.push_back({sitePoint(b->pos), 0});
        return;
    }
    if (const Deposit* d = sim_.findDeposit(depositUnder(px))) {
        c.type = CommandType::Gather; c.object = d->id;
        issue(c);
        markers_.push_back({sitePoint(d->pos), 0});
        return;
    }
    const glm::vec2 p = glm::clamp(glm::vec2(hit.x, hit.z), glm::vec2(1), glm::vec2(Ground::kQuads - 1));
    c.target = toSim(p);
    issue(c);
    markers_.push_back({{p.x, ground_.height(p.x, p.y), p.y}, 0});
}

// ---- per frame --------------------------------------------------------------
void Game::tickViews() {
    while (views_.size() < sim_.units().size()) { // fresh from the garage
        const Unit& u = sim_.units()[views_.size()];
        View v;
        v.cur = toMetres(u.pos); v.curH = glm::vec2(u.heading.x, u.heading.y) / float(kDirOne);
        v.pos = {v.cur.x, ground_.height(v.cur.x, v.cur.y), v.cur.y};
        v.rot = glm::angleAxis(-std::atan2(v.curH.y, v.curH.x), glm::vec3(0, 1, 0));
        views_.push_back(v);
    }
    for (size_t i = 0; i < views_.size(); i++) {
        const Unit& u = sim_.units()[i];
        views_[i].prev = views_[i].cur; views_[i].prevH = views_[i].curH;
        views_[i].cur = toMetres(u.pos);
        views_[i].curH = glm::vec2(u.heading.x, u.heading.y) / float(kDirOne);
        views_[i].seen = u.owner == me_ || sim_.visible(me_, u.pos);
        if (sim_.flies(u)) tickDrone(i);
        else if (sim_.hasColony()) tickCrew(i);
    }
    if (sim_.hasColony()) { refreshShown(); seePlants(); }
    if (sim_.hasColony() && sim_.data().climate.on() && city_.look(sim_.air(), sim_.tick())) {
        say("The air can be breathed! Oxygen is free, and the base becomes a city. A new age can begin (T)");
        int plants = 0;
        for (const Building& b : sim_.buildings()) plants += b.owner == me_ && b.done && done(sim_.typeOf(b));
        if (plants) say(plants > 1 ? "The atmosphere plants shut down: their crews are free for other work" : "The atmosphere plant shuts down: its crew is free for other work");
    }
    if (sim_.hasColony()) { tickResidents(); tickBoats(); tickPlanes(); }
}

void Game::update(float dt) {
    updateNet(std::min(dt, 0.5f));
    const float real = std::min(dt, 0.5f);
    dt = std::min(dt, 0.1f);
    time_ += dt; toastAge_ += dt;
    glm::vec2 pan(0);
    const auto key = [&](SDL_Scancode a, SDL_Scancode b) { return keys_.count(a) || keys_.count(b) ? 1.f : 0.f; };
    pan.x = key(SDL_SCANCODE_D, SDL_SCANCODE_RIGHT) - key(SDL_SCANCODE_A, SDL_SCANCODE_LEFT);
    pan.y = key(SDL_SCANCODE_W, SDL_SCANCODE_UP) - key(SDL_SCANCODE_S, SDL_SCANCODE_DOWN);
    if (screen_ != Screen::None) pan = {};
    else if (edgePan && focus_ && mouseIn_ && !middleDown_) {
        const float m = 7 * density_;
        if (mouse_.x < m) pan.x -= 1;
        if (mouse_.x > size_.x - m) pan.x += 1;
        if (mouse_.y < m) pan.y += 1;
        if (mouse_.y > size_.y - m) pan.y -= 1;
    }
    cam_.pan(pan, dt);
    cam_.rotate((key(SDL_SCANCODE_E, SDL_SCANCODE_PERIOD) - key(SDL_SCANCODE_Q, SDL_SCANCODE_COMMA)) * dt * 1.7f);
    const float z = key(SDL_SCANCODE_EQUALS, SDL_SCANCODE_KP_PLUS) - key(SDL_SCANCODE_MINUS, SDL_SCANCODE_KP_MINUS);
    if (z != 0) cam_.zoom(z * dt * 9, size_ * 0.5f, ground_);
    if (voyage_) updateVoyage(dt);
    else if (flight_) updateLanding(dt);
    else {
        if (arriving_ > 0) { arriving_ -= dt; cam_.zoom(-dt * 1.0f, size_ * 0.5f, ground_); }
        cam_.update(dt, ground_, size_);
    }

    if (screen_ == Screen::Main) cam_.rotate(dt * 0.025f);
    if (net_) acc_ += real * netPace(); // others go on, whatever is on this screen
    else if (!frozen()) acc_ += dt;     // the game waits while a question is on screen
    if (playing_ && !frozen() && (sinceSave_ += dt) > 300) saveGame(SaveKind::Automatic);
    constexpr float step = 1.f / kTicksPerSecond;
    while (acc_ >= step && !frozen()) {
        if (net_ && !turnHere()) { acc_ = step * 0.999f; break; }
        const auto a = std::chrono::steady_clock::now();
        sim_.step();
        simMs = std::chrono::duration<float, std::milli>(std::chrono::steady_clock::now() - a).count();
        if (net_) turnPlayed();
        tickViews();
        readEvents();
        acc_ -= step;
    }
    updateViews(dt);
    updateDust(dt);
    updateMeteors(dt);
    updateSupply(dt);
    for (auto& m : markers_) m.age += dt;
    std::erase_if(markers_, [](const Marker& m) { return m.age > 0.9f; });
    sel_.prune(sim_);
    updateBase(dt);
    updateFit(dt);
    updateSky(dt);
    updateFog(dt);
    updateSound(dt);
}

void Game::updateViews(float dt) {
    const float a = acc_ * kTicksPerSecond;
    for (size_t i = 0; i < views_.size(); i++) {
        View& v = views_[i];
        if (sim_.flies(sim_.units()[i])) { updateDrone(i, dt); continue; }
        updateTruck(i, dt);
        const glm::vec2 p = glm::mix(v.prev, v.cur, a), old(v.pos.x, v.pos.z);
        glm::vec2 h = glm::mix(v.prevH, v.curH, a);
        h = glm::length(h) > 1e-3f ? glm::normalize(h) : v.curH;
        const glm::vec2 r(-h.y, h.x);
        // Stand on the four corner wheels
        const auto H = [&](float f, float s) { const glm::vec2 q = p + h * f + r * s; return glm::vec3(q.x, bed(q), q.y); };
        const glm::vec3 fl = H(1.75f, -1.3f), fr = H(1.75f, 1.3f), bl = H(-1.75f, -1.3f), br = H(-1.75f, 1.3f);
        const glm::vec3 fwd = glm::normalize(fl + fr - bl - br), side = glm::normalize(fr + br - fl - bl), up = glm::normalize(glm::cross(side, fwd));
        const glm::quat q = glm::quat_cast(glm::mat3(fwd, up, glm::cross(fwd, up)));
        const float k = 1 - std::exp(-dt * 12);
        v.rot = glm::slerp(v.rot, q, k);
        const float y = std::max((fl.y + fr.y + bl.y + br.y) / 4, bed(p) - 0.15f);
        v.pos = {p.x, dt > 1 ? y : v.pos.y + (y - v.pos.y) * (1 - std::exp(-dt * 25)), p.y};
        const float moved = dt > 1 ? 0 : glm::dot(p - old, h);
        v.wheel = std::fmod(v.wheel + moved / (v.truck ? 0.55f : 0.62f), glm::two_pi<float>());
        // Wheel tracks: a strip that follows the ground
        if (!v.seen || onStreet(p) || (drawnOn_ && drawnOn_->carved(p.x, p.y) > 0.05f)) { v.trackOn = false; continue; }
        if (!v.trackOn || glm::length(p - v.trackAt) > 1.6f) {
            const auto G = [&](float s) { const glm::vec2 c = p - h * 1.4f + r * s; return glm::vec3(c.x, ground_.height(c.x, c.y) + 0.02f, c.y); };
            const glm::vec3 L = G(-1.6f), R = G(1.6f);
            // No strip across a turn on the spot: it would twist into a dark bar
            const bool straight = v.trackOn && glm::dot(glm::normalize(R - L), glm::normalize(v.trackR - v.trackL)) > 0.85f;
            if (straight && glm::length(p - v.trackAt) < 5) {
                const float v1 = v.trackV + glm::length(p - v.trackAt);
                const glm::vec4 c(0.075f, 0.032f, 0.018f, 0.5f);
                for (const DecalVertex& d : {DecalVertex{v.trackL, {0, v.trackV, 1, time_}, c}, {v.trackR, {1, v.trackV, 1, time_}, c}, {L, {0, v1, 1, time_}, c}, {R, {1, v1, 1, time_}, c}}) newTracks_.push_back(d);
                v.trackV = std::fmod(v1, 64.f);
            }
            v.trackAt = p; v.trackL = L; v.trackR = R; v.trackOn = true;
        }
    }
}

void Game::updateDust(float dt) {
    constexpr size_t kMax = 14000;
    // Thin the dust as more vehicles share the view, so a big crowd stays readable.
    int driving = 0;
    for (const View& v : views_) driving += v.seen && glm::length(v.cur - v.prev) * kTicksPerSecond > 1.5f && cam_.visible(v.pos, 5);
    const float thin = std::clamp(std::sqrt(24.f / float(std::max(driving, 1))), 0.22f, 1.f);
    const float dry = 1 - 0.85f * std::min(1.f, float(sim_.rain()) / 300); // wet ground does not dust
    for (size_t i = 0; i < views_.size(); i++) {
        View& v = views_[i];
        const float speed = glm::length(v.cur - v.prev) * kTicksPerSecond;
        if (sim_.flies(sim_.units()[i])) { // its rotors blow dust about when it is low
            const float low = v.pos.y - ground_.height(v.pos.x, v.pos.z);
            if (v.seen && low > 0.1f && low < 4 && cam_.visible(v.pos, 10) && rnd() < dt * 9) { const float t = rnd() * 6.28f; const glm::vec3 d(std::cos(t), 0, std::sin(t)); puff({v.pos.x + d.x * 1.5f, v.pos.y - low + 0.3f, v.pos.z + d.z * 1.5f}, d * 3.5f + glm::vec3(0, 0.4f, 0), 1.6f + rnd(), 0.5f, 0.28f, v.pos.y - low); }
            continue;
        }
        if (!v.seen || speed < 1.5f || puffs_.size() >= kMax || !cam_.visible(v.pos, 25)) { v.dustDebt = 0; continue; }
        const float far = glm::length(v.pos - cam_.eye);
        v.dustDebt += dt * speed * (far < 120 ? 2.6f : far < 260 ? 1.4f : 0.7f) * std::max(thin, 0.45f);
        while (v.dustDebt > 1) {
            v.dustDebt -= 1;
            const glm::vec3 f = v.rot * glm::vec3(1, 0, 0), s = v.rot * glm::vec3(0, 0, 1);
            Puff p;
            p.pos = v.pos + f * (-2.0f + rnd() * 1.2f) + s * ((rnd() < 0.5f ? -1.3f : 1.3f) + (rnd() - 0.5f) * 0.5f) + glm::vec3(0, 0.25f, 0);
            p.vel = -f * speed * (0.04f + 0.10f * rnd()) + glm::vec3(1.1f + (rnd() - .5f), 0.5f + rnd() * 1.0f, 0.5f + (rnd() - .5f)); // light wind
            p.life = 2.0f + rnd() * 2.6f; p.age = 0; p.size = 0.45f + rnd() * 0.4f; p.rot = rnd() * 6.28f; p.spin = (rnd() - .5f) * 0.7f;
            p.seed = rnd(); p.alpha = std::min(1.f, speed / 9) * (0.30f + 0.18f * rnd()) * (far < 120 ? 1.f : 1.5f) * thin * dry * (1 - 0.75f * leafy({p.pos.x, p.pos.z}));
            p.ground = v.pos.y;
            puffs_.push_back(p);
        }
    }
    // A storm carries whole clouds through the view
    if (stormShown_ > 0.05f && puffs_.size() < kMax) {
        stormDebt_ += dt * 26 * stormShown_;
        for (; stormDebt_ > 1; stormDebt_ -= 1) {
            const float reach = std::min(cam_.dist, 260.f) * 0.95f + 15;
            const glm::vec2 q = glm::vec2(cam_.focus) + glm::vec2(rnd() * 2 - 1.5f, rnd() * 2 - 1.2f) * reach;
            Puff p;
            const float y = ground_.height(std::clamp(q.x, 1.f, 1022.f), std::clamp(q.y, 1.f, 1022.f));
            p.size = reach * (0.05f + 0.07f * rnd());
            p.pos = {q.x, y + p.size * 0.35f, q.y}; p.vel = glm::vec3(19, 0.3f, 8.5f) * (0.8f + rnd() * 0.7f);
            p.life = 2.2f + rnd() * 2.2f; p.age = 0; p.rot = rnd() * 6.28f; p.spin = (rnd() - .5f) * 0.9f;
            p.seed = rnd(); p.alpha = 0.30f * stormShown_; p.ground = y;
            puffs_.push_back(p);
        }
    }
    // Every blow of a pick kicks up a little dust too
    if (sim_.hasColony()) for (size_t i = 0; i < views_.size(); i++) for (const View::Person& c : views_[i].crew) {
        const View& v = views_[i];
        if (!v.seen || c.what != CrewPose::Working || puffs_.size() >= kMax || !cam_.visible(v.pos, 20) || rnd() > dt * 3.5f) continue;
        glm::vec3 at; glm::vec2 face;
        crewSpot(v, c, at, face);
        Puff p;
        p.pos = at + glm::vec3(face.x, 0, face.y) * 0.9f + glm::vec3(rnd() - .5f, 0.2f, rnd() - .5f);
        p.vel = glm::vec3(1.0f + rnd() * .6f, 0.7f + rnd() * 0.8f, 0.4f + rnd() * .4f);
        p.life = 1.6f + rnd() * 1.6f; p.age = 0; p.size = 0.35f + rnd() * 0.3f; p.rot = rnd() * 6.28f; p.spin = (rnd() - .5f) * 0.7f;
        p.seed = rnd(); p.alpha = 0.26f; p.ground = v.pos.y;
        puffs_.push_back(p);
    }
    for (Puff& p : puffs_) {
        p.age += dt;
        if (glm::length(p.vel) < 12) p.vel *= std::exp(-dt * 0.9f); // storm clouds keep going
        p.pos += p.vel * dt;
        p.size += dt * (1.15f - 0.6f * p.age / p.life);
        p.rot += p.spin * dt;
    }
    std::erase_if(puffs_, [](const Puff& p) { return p.age >= p.life; });
}

void Game::puff(glm::vec3 pos, glm::vec3 vel, float life, float size, float alpha, float ground) {
    if (puffs_.size() < 14000) puffs_.push_back({pos, vel, 0, life, size, rnd() * 6.28f, (rnd() - .5f) * 0.8f, ground, rnd(), alpha});
}

void Game::ring(std::vector<DecalVertex>& out, glm::vec3 c, float radius, float width, glm::vec4 color, bool flat) const {
    constexpr int n = 36;
    glm::vec3 pi(0), po(0);
    for (int i = 0; i <= n; i++) {
        const float a = float(i) / n * glm::two_pi<float>(), s = std::sin(a), k = std::cos(a);
        const auto P = [&](float r) { const float x = c.x + k * r, z = c.z + s * r; return glm::vec3(x, flat ? c.y : ground_.height(x, z) + 0.05f, z); };
        const glm::vec3 in = P(radius - width / 2), o = P(radius + width / 2);
        if (i) for (const DecalVertex& v : {DecalVertex{pi, {0, 0, 0, 0}, color}, {po, {0, 1, 0, 0}, color}, {in, {0, 0, 0, 0}, color}, {po, {0, 1, 0, 0}, color}, {o, {0, 1, 0, 0}, color}, {in, {0, 0, 0, 0}, color}}) out.push_back(v);
        pi = in; po = o;
    }
}

void Game::start(Renderer& r) { initBase(r); fogDirty_ = mapDirty_ = fogSnap_ = true; updateFog(0); cam_.update(0.001f, ground_, size_); render(r, false); }

void Game::render(Renderer& r, bool present) {
    r.setLow(settings.low);
    r.units.clear(); r.decals.clear(); r.dust.clear(); r.models.clear(); r.people.clear(); r.lamps.clear();
    { // each region has its own ground and sky
        const auto& all = sim_.data().regions;
        const auto colour = [&](const std::array<i32, 3>& c) { return glm::vec3(c[0], c[1], c[2]) / 100.f; };
        const RegionType usual{}, &here = sim_.region() < all.size() ? all[sim_.region()] : usual;
        r.soil = colour(here.ground); r.skyTint = colour(here.sky);
    }
    r.air = air_; r.back = {}; r.streets = city_.buried(double(sim_.tick()) + double(acc_ * kTicksPerSecond));
    if (r.groundMade() != ground_.made) { r.setGround(ground_); livingFor_ = 0; }
    if (r.drawnFor != this) { fogDirty_ = mapDirty_ = true; townFor_ = livingFor_ = 0; r.setTown(std::vector<uint8_t>(size_t(Renderer::kTownSide) * Renderer::kTownSide * 4, 0)); r.drawnFor = this; }
    if (clearTracks_) { r.clearTracks(); clearTracks_ = false; }
    if (voyage_ || flight_) { if (!allSeen_) { allSeen_ = true; r.setFog(std::vector<uint8_t>(size_t(Renderer::kFogSide) * Renderer::kFogSide * 2, 255)); } }
    if (!voyage_ && !flight_ && allSeen_) { allSeen_ = false; fogDirty_ = true; }
    if (fogDirty_ && !allSeen_) { r.setFog(fogPixels_); fogDirty_ = false; }
    if (mapDirty_ && !mapPixels_.empty()) { r.setMap(mapPixels_); mapDirty_ = false; }
    drawLiving(r);
    if (voyage_ && !overCity()) { drawMeteors(r); drawVoyage(r); }
    else if (flight_) { drawBase(r); drawFlight(r); drawMeteors(r); }
    else if (sim_.hasColony()) { drawTown(r); drawBase(r); drawPlanting(r); drawCrews(r); drawResidents(r); drawBoats(r); drawPlanes(r); drawLaunch(r); drawSupply(r); drawDrones(r); drawSites(r); drawMeteors(r); if (voyage_) drawVoyage(r); }
    if (air_.lamps > 0 && !away()) drawLamps(r);
    if (!away()) for (size_t i = 0; i < views_.size(); i++) {
        const View& v = views_[i];
        if (!v.seen) continue;
        if (!sim_.flies(sim_.units()[i])) r.units.push_back({v.pos, {v.rot.x, v.rot.y, v.rot.z, v.rot.w}, kTeam[sim_.units()[i].owner % 4], v.wheel, v.truck, v.tip * kTipped});
        if (sel_.has(sim_.units()[i].id) && cam_.visible(v.pos, 4))
            ring(r.decals, v.pos, 3.05f, std::max(0.26f, 2.6f * density_ / cam_.pixelsPerMetre(v.pos)), kPick, sim_.flies(sim_.units()[i]) && !v.landed);
    }
    if (leftDown_ && dragging_) for (UnitId id : pickBox(cam_, pickables(), press_, mouse_, me_))
        if (!sel_.has(id)) { const glm::vec3 p = unitPoint(id) - glm::vec3(0, 1.3f, 0); ring(r.decals, p, 3.05f, std::max(0.18f, 1.8f * density_ / cam_.pixelsPerMetre(p)), {0.9f, 1.1f, 1.0f, 0.55f}, sim_.flies(*sim_.find(id))); }
    for (const Marker& m : markers_) {
        const float t = m.age / 0.9f, w = std::max(0.3f, 3 * density_ / cam_.pixelsPerMetre(m.pos)), px = std::max(1.f, 0.02f * glm::length(m.pos - cam_.eye));
        ring(r.decals, m.pos, (3.4f * (1 - t) + 0.5f) * px, w, glm::vec4(glm::vec3(kPick), 1 - t));
        ring(r.decals, m.pos, 0.45f * px, w, glm::vec4(glm::vec3(kPick), 1 - t));
    }
    if (!leaving() || overCity() || launching()) for (const Puff& p : puffs_) {
        if (leaving() && !overCity() && p.pos.y < 700) continue; // the city goes on below
        const float t = p.age / p.life, a = p.alpha * std::min(1.f, t * 7) * (1 - t) * (1 - t * 0.4f);
        r.dust.push_back({glm::vec4(p.pos, p.size), {p.rot, a, p.ground, p.seed}});
    }
    for (size_t i = 0; i + 3 < newTracks_.size(); i += 4) r.addTrack(&newTracks_[i]);
    newTracks_.clear();
    const RenderStats last = r.stats();
    r.ui.begin();
    buildUi(r.ui, last);
    r.draw(cam_, ground_, uint32_t(size_.x), uint32_t(size_.y), time_, present);
}

void Game::buildUi(UiCanvas& ui, const RenderStats& st) {
    const float s = uiScale(), pad = 16 * s;
    const uint32_t edge = rgba(0xe08a50, 0.55f), text = rgba(0xf6ece4), dim = rgba(0xdacabf), accent = rgba(0x7dffd0);
    panels_.clear(); buttons_.clear(); trayTop_ = size_.y;
    if (voyage_) { drawVoyageUi(ui); return; }
    if (flight_) { drawLanding(ui); return; }
    if (!playing_) { drawScreen(ui); return; } // nothing else yet
    const float top = sim_.hasColony() ? barHeight() : 0; // height of the supplies bar
    if (sim_.hasColony()) buildBaseUi(ui);
    if (sim_.isMatch() && !((progress_ || dawnShown()) && !mapWide())) { drawMap(ui); if (mapWide() || (!showHelp && !info_)) drawScores(ui); }
    if (leftDown_ && dragging_) {
        const glm::vec2 a = glm::min(press_, mouse_), b = glm::max(press_, mouse_);
        ui.rect(a.x, a.y, b.x - a.x, b.y - a.y, rgba(0x7dffd0, 0.10f));
        ui.frame(a.x, a.y, b.x - a.x, b.y - a.y, std::max(1.f, 1.5f * s), rgba(0x7dffd0, 0.95f));
    }
    // Selected units
    // In a small window the ages panel needs this corner too
    const bool covered = (dawnShown() && dawnBottom_ > size_.y - pad - cardRoom()) || (progress_ && progressRect_.x < pad + 300 * s && progressRect_.y + progressRect_.h > size_.y - pad - 118 * s);
    const float card = covered ? 1 : sim_.hasColony() ? drawSiteCard(ui) : 0;
    const auto& ids = sel_.ids();
    std::string title, sub; // nothing selected: nothing to say, and more to see
    if (!ids.empty()) {
        int moving = 0; float speed = 0;
        for (UnitId id : ids) { const Unit* u = sim_.find(id); moving += u->state == UnitState::Moving; speed += float(u->speed) * kTicksPerSecond / kMetre * 3.6f; }
        const std::string name = sim_.typeOf(*sim_.find(ids[0])).name;
        const int drones = dronesIn(ids), rovers = int(ids.size()) - drones;
        title = ids.size() == 1 ? name + " " + std::to_string(ids[0]) : !drones || !rovers ? std::to_string(ids.size()) + " " + name + "s"
            : std::to_string(rovers) + (rovers > 1 ? " rovers, " : " rover, ") + std::to_string(drones) + (drones > 1 ? " drones" : " drone");
        const std::string drive = drones ? "Flying" : "Driving", driving = !drones ? " driving" : rovers ? " moving" : " flying", rest0 = drones && rovers ? " waiting" : drones ? " landed" : " parked";
        const int parked = int(ids.size()) - moving;
        if (drones && !rovers && sim_.find(ids[0])->grounded) sub = "Down until the storm is over";
        else if (ids.size() == 1 && sim_.find(ids[0])->work.job != Job::None) sub = workText(*sim_.find(ids[0]));
        else if (ids.size() == 1) sub = moving ? drive + ", " + std::to_string(int(speed + .5f)) + " km/h" : drones ? "Waiting for orders" : "Parked";
        else sub = !moving ? "All" + rest0 : !parked ? "All" + driving : std::to_string(moving) + driving + " · " + std::to_string(parked) + rest0;
        int gather = 0, build = 0, haul = 0;
        for (UnitId id : ids) { gather += sim_.find(id)->work.job == Job::Gather; build += sim_.find(id)->work.job == Job::Build; haul += sim_.find(id)->work.job == Job::Haul; }
        if (ids.size() > 1 && gather + build + haul) {
            sub = gather ? std::to_string(gather) + " gathering" : "";
            if (build) sub += (gather ? " · " : "") + std::to_string(build) + " building";
            if (haul) sub += (gather + build ? " · " : "") + std::to_string(haul) + " helping";
            if (const int rest = int(ids.size()) - gather - build - haul) sub += " · " + std::to_string(rest) + " without work";
        }
    }
    title = word(title); sub = word(sub);
    const float w = std::max(200 * s, std::max(ui.textWidth(17 * s, title), ui.textWidth(13.5f * s, sub)) + 50 * s), h = 52 * s;
    if (card == 0 && !ids.empty()) {
        ui.panel(pad, size_.y - pad - h, w, h, s, 0.90f, accent, true);
        panels_.push_back({pad, size_.y - pad - h, w, h});
        ui.text(pad + 13 * s, size_.y - pad - h + 7 * s, 17 * s, text, title);
        ui.text(pad + 13 * s, size_.y - pad - h + 29 * s, 13.5f * s, dim, sub);
    }

    if (!ids.empty() && card == 0) infoDot(ui, pad + w - 15 * s, size_.y - pad - h + 16 * s, dronesIn(ids) == int(ids.size()) ? InfoDrone : InfoRover);

    if (showHelp && !progress_ && !info_) {
        std::vector<std::pair<const char*, const char*>> rows = {
            {"Click / drag box", city_.open() ? "Select trucks" : "Select rovers"}, {"Right-click", "Drive, gather or build there"}, {"B, then a number", "Choose a building"}, {"V", "Plant moss, bushes, trees"}, {"L", "Lay roads, in a city"}, {"T", "Ages and research"}, {"R / Shift+click", "Turn it / place several"}, {"Delete / I", city_.open() ? "Take down / idle trucks" : "Take down / idle rovers"}, {"W A S D, arrows, edges", "Move the camera"},
            {"Scroll or + / -", "Zoom"}, {"Q / E", "Turn the camera"}, {"Ctrl or Option + 1-9", "Save a group"},
            {"1-9 (twice to jump)", "Pick a group"}, {"Double-click / Ctrl+A", "All on screen / all"}, {"Space / X", "Center on / stop"},
            {"F / P / H", "Full screen / speed / help"}, {"Small i, or a supply", "What it is and does"}, {"Right-click a picture", "What the building is"}, {"M, or the speaker", "Sound: full, low, off"}, {"F10 / F5", "Menu / save the game"}};
        if (sim_.isMatch()) rows.insert(rows.begin() + 2, {"Click the small map", "Look there. Right-click: drive there"}), rows.push_back({"N, or its corner", "Small map: small, large, folded"});
        const float line = std::clamp((size_.y - pad - top - 50 * s - 160 * s) / float(rows.size()), 15 * s, 20 * s); // closer together in a low window
        const float pw = 366 * s, ph = float(rows.size()) * line + 50 * s, y = pad + top, x = rightEdge(y + ph) - pw;
        ui.panel(x, y, pw, ph, s, 0.97f, edge); // it may lie over the build menu, whose buttons then rest
        panels_.push_back({x, y, pw, ph}); buttons_.push_back({{x, y, pw, ph}, 0});
        ui.text(x + pad, y + 13 * s, 16 * s, text, "Controls");
        float yy = y + 40 * s;
        for (const auto& [k, d] : rows) { ui.text(x + pad, yy, 13.5f * s, accent, k); ui.text(x + 196 * s, yy, 13.5f * s, dim, d); yy += line; }
    }
    if (showStats) {
        char b[3][96];
        std::snprintf(b[0], 96, "%.0f frames/s · %.1f ms", double(gpuFps), double(frameMs));
        std::snprintf(b[1], 96, "Simulation step %.2f ms · step %u", double(simMs), sim_.tick());
        std::snprintf(b[2], 96, "%u of %zu rovers in view · %.2f M triangles", st.unitsDrawn, size_t(roversShown()), double(st.triangles) / 1e6);
        ui.panel(pad, pad + top, 390 * s, 84 * s, s, 0.90f);
        for (int i = 0; i < 3; i++) ui.text(pad * 2, top + pad + (10 + float(i) * 22) * s, 15 * s, i ? dim : text, b[i]);
    }
    if (toastAge_ < 2) {
        const float a = std::min(1.f, (2 - toastAge_) * 2), tw = ui.textWidth(16 * s, toast_) + 2 * pad, high = std::min(trayTop_, size_.y - 100 * s) - 46 * s;
        ui.panel((size_.x - tw) / 2, high, tw, 32 * s, s, 0.90f * a);
        ui.text((size_.x - tw) / 2 + pad, high + 6.5f * s, 16 * s, rgba(0xf6ece4, a), toast_);
    }
    drawInfo(ui);
    drawWaiting(ui);
    if (screen_ != Screen::None) drawScreen(ui);
    if (arriving_ > 2) ui.rect(0, 0, size_.x, size_.y, rgba(0x080504, std::min(1.f, (arriving_ - 2) / 0.6f)));
}
} // namespace rf

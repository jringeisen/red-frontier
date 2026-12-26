// The landing that opens a solo match: what is seen, heard and said while the ship comes down.
// The match waits meanwhile; it only learns whether the landing earned a reward.
#include "app/game.h"
#include <algorithm>
#include <cmath>
#include <glm/gtc/constants.hpp>

namespace rf {
static const uint32_t kPanel = rgba(0x120d0b, 0.82f), kSolid = rgba(0x120d0b, 0.94f), kText = rgba(0xf6ece4), kDim = rgba(0xcdb9ab), kAccent = rgba(0x7dffd0), kWarn = rgba(0xffc861), kBad = rgba(0xff8a70);
constexpr float kSettle = 2.4f, kFade = 0.6f, kPanelAfter = 1.3f;


const Landing* Game::flying() const { return flight_ ? &flight_->ship : nullptr; }
float Game::flightHeight() const { return flight_ ? flight_->ship.above([&](float x) { return flight_->way.ground(ground_, x); }) : 0; }
void Game::flyNow(int part) { landingOn = true; begin(); if (part > 2) startLanding(); else startVoyage(part); }
void Game::startBeginning() { if (settings.beginning == 2) startVoyage(0); else if (settings.beginning == 1) startLanding(); }

void Game::startLanding() {
    if (sim_.buildings().empty()) return;
    const Approach way(ground_, toMetres(sim_.buildings()[0].pos), landingRules_);
    Flight f{Landing(landingRules_, way.from), way};
    flight_ = std::make_unique<Flight>(f);
    screen_ = Screen::Landing; behind_.clear(); keys_.clear();
    puffs_.clear(); bits_.clear(); burst_.age = 99; cam_.shake = {};
    filmFlight(0);
}
void Game::finishLanding(bool clean) {
    settings.beginning = 0; keepSettings();      // from now on only when asked for
    cfg_.gift = clean ? landingRules_.reward : Amounts{};
    restart(Sim(GameData(sim_.data()), cfg_));     // the same match, with what was saved
    cfg_.gift = {};                                // for this match only
    playing_ = true;
    arriving_ = 2.6f;
    cam_.lookAt(toMetres(sim_.terrain().start()), 42, Approach::kYaw);
    const glm::vec3 p = sitePoint(sim_.buildings()[0].pos);
    for (int i = 0; i < 60; i++) { const float a = rnd() * glm::two_pi<float>(); puff(p + glm::vec3(std::cos(a), 0.05f, std::sin(a)) * (4 + 7 * rnd()), {std::cos(a), 0.4f + rnd(), std::sin(a)}, 2 + 3 * rnd(), 1.5f + 1.5f * rnd(), 0.35f, p.y); }
}
void Game::pressLanding(int a) {
    if (a >= FromEarth && a <= FromMars) { settings.beginning = FromMars - a; keepSettings(); return; }
    if (!flight_) return;
    if (a == LandingSkip) finishLanding(false);
    if (a == LandingRetry) startLanding();
    if (a == LandingGo) flight_->paused = false;
}

void Game::updateLanding(float dt) {
    Flight& f = *flight_;
    Landing& l = f.ship;
    const auto ground = [&](float x) { return f.way.ground(ground_, x); };
    if (!focus_ && !autoFly && l.end == Landing::End::Flying) f.paused = true; // another window is in front
    const bool wait = f.paused;
    if (!wait) f.fadeIn = std::max(0.f, f.fadeIn - dt / 0.8f);
    if (!wait && l.end == Landing::End::Flying) {
        const auto key = [&](SDL_Scancode a, SDL_Scancode b) { return keys_.count(a) || keys_.count(b); };
        Stick s;
        s.lean = float(key(SDL_SCANCODE_D, SDL_SCANCODE_RIGHT)) - float(key(SDL_SCANCODE_A, SDL_SCANCODE_LEFT));
        s.burn = key(SDL_SCANCODE_SPACE, SDL_SCANCODE_W) || key(SDL_SCANCODE_UP, SDL_SCANCODE_UP);
        if (autoFly) s = autopilot(l, l.above(ground));
        l.update(dt, s, ground);
        if (l.fuel < 8 && !f.lowFuel) { f.lowFuel = true; hear(Sound::Warning, 0.6f); }
        // Dust blown away by the engine
        const float h = l.above(ground), y = f.way.ground0 + ground(l.pos.x);
        const glm::vec3 below = f.way.world({l.pos.x + std::sin(-l.lean) * h, ground(l.pos.x)});
        if (h < 45) f.dust += dt * 150 * l.engine * (1 - h / 45);
        for (; f.dust > 1; f.dust -= 1) {
            const float a = rnd() * glm::two_pi<float>(), v = 6 + 9 * rnd();
            const glm::vec3 d(std::cos(a), 0, std::sin(a));
            puff(below + d * (1 + 3 * rnd()) + glm::vec3(0, 0.4f, 0), d * v + glm::vec3(0, 0.5f + 1.2f * rnd(), 0), 1.6f + 1.8f * rnd(), 0.9f + 1.2f * rnd(), 0.32f, y);
        }
        if (l.end != Landing::End::Flying) {
            const glm::vec3 p = f.way.world(l.pos);
            if (l.end == Landing::End::Crash) {
                if (l.why != Landing::Why::Lost) {
                    hear(Sound::Impact, 0.9f);
                    burst_ = {p, 0};
                    for (int i = 0; i < 30; i++) { const float a = rnd() * glm::two_pi<float>(), v = 4 + 9 * rnd(); bits_.push_back({p + glm::vec3(0, 1, 0), {std::cos(a) * v, 6 + 10 * rnd(), std::sin(a) * v}, {0, std::sin(a), 0, std::cos(a)}, 0, 0.7f + 1.4f * rnd()}); }
                }
            } else { hear(Sound::Place, 0.9f); hear(l.end == Landing::End::Clean ? Sound::Age : Sound::Built, 0.7f); }
            if (l.why != Landing::Why::Lost) for (int i = 0; i < 90; i++) { const float a = rnd() * glm::two_pi<float>(); const glm::vec3 d(std::cos(a), 0, std::sin(a)); puff(p + d * (2 + 3 * rnd()) + glm::vec3(0, 0.4f, 0), d * (4 + 7 * rnd()) + glm::vec3(0, 0.6f + 2 * rnd(), 0), 2.4f + 2.6f * rnd(), 1.2f + 1.6f * rnd(), 0.45f, p.y); }
        }
    } else if (!wait) f.after += dt;
    if ((l.end == Landing::End::Clean || l.end == Landing::End::Rough) && f.after > kSettle + kFade) { finishLanding(l.end == Landing::End::Clean); return; }
    filmFlight(dt);
}
void Game::filmFlight(float dt) {
    Flight& f = *flight_;
    const Landing& l = f.ship;
    const float h = flightHeight(), want = Approach::distance(l.pos, h);
    f.dist = f.dist <= 0 ? want : f.dist + (want - f.dist) * (1 - std::exp(-dt * 2.5f));
    const Approach::View v = f.way.view(l.pos, h, f.dist);
    const glm::vec3 shake = cam_.shake + glm::vec3(std::sin(time_ * 47), std::sin(time_ * 61), 0) * (0.05f * l.engine);
    cam_.film(v.eye + shake, v.target + shake, ground_, size_);
}

void Game::drawFlight(Renderer& r) {
    static const int ship = r.model("ship"), flame = r.model("flame");
    if (ship < 0 || flame < 0) fatal("Models of the landing missing");
    const Flight& f = *flight_;
    const Landing& l = f.ship;
    const glm::vec3 p = f.way.world(l.pos), site = f.way.world({0, 0});
    const float beat = 0.6f + 0.4f * std::sin(time_ * 5);
    ring(r.decals, site, landingRules_.radius, std::max(0.4f, 3.5f * density_ / cam_.pixelsPerMetre(site)), {0.25f, 1.25f, 0.8f, 0.55f + 0.4f * beat});
    ring(r.decals, site, 3, std::max(0.3f, 2.5f * density_ / cam_.pixelsPerMetre(site)), {0.25f, 1.25f, 0.8f, 0.8f});
    if (l.end == Landing::End::Crash) return;
    if (l.end == Landing::End::Flying) { const glm::vec3 under = f.way.world({l.pos.x, f.way.ground(ground_, l.pos.x)}); ring(r.decals, under, 1.6f, std::max(0.25f, 2.f * density_ / cam_.pixelsPerMetre(under)), {1.3f, 1.1f, 0.7f, 0.8f}); }
    const glm::quat q = glm::angleAxis(l.lean, glm::vec3(f.way.right.y, 0, -f.way.right.x));
    const glm::vec4 rot(q.x, q.y, q.z, q.w);
    r.models.push_back({ship, p, rot, kTeam[me_ % 4], 1, 1e5f, true});
    if (l.engine > 0.03f) r.models.push_back({flame, p + q * glm::vec3(0, 0.75f, 0), rot, glm::vec3(1), (0.35f + 0.85f * l.engine) * (0.92f + 0.10f * std::sin(time_ * 90) + 0.06f * std::sin(time_ * 131)), 1e5f, true, true});
}

void Game::drawLanding(UiCanvas& ui) {
    const Flight& f = *flight_;
    const Landing& l = f.ship;
    const LandingRules& k = landingRules_;
    const float s = std::min(uiScale(), std::min(size_.x / 640, size_.y / 400)), pad = 16 * s;
    const float h = std::max(0.f, flightHeight()), fall = -l.vel.y, drift = l.vel.x;
    const bool flying = l.end == Landing::End::Flying;
    panels_.push_back({0, 0, size_.x, size_.y});
    const auto num = [](float v) { return std::to_string(int(std::lround(v))); };
    const auto one = [](float v) { char b[16]; std::snprintf(b, sizeof b, "%.1f", double(v)); return std::string(b); };
    // Where to go: a label on the circle, or an arrow at the edge of the screen
    glm::vec2 q;
    const glm::vec3 site = f.way.world({0, 0});
    if (flying) {
        const bool ahead = cam_.project(site, q);
        const glm::vec2 lo(40 * s, 100 * s), hi = size_ - glm::vec2(40 * s, 172 * s);
        const std::string t = "Land here";
        const float tw = ui.textWidth(14 * s, t) + 18 * s;
        if (ahead && q.x > lo.x && q.y > lo.y && q.x < hi.x && q.y < hi.y) {
            if (h > 25) { ui.rect(q.x - tw / 2, q.y - 44 * s, tw, 24 * s, kPanel); ui.text(q.x - tw / 2 + 9 * s, q.y - 41 * s, 14 * s, kAccent, t); ui.line({q.x, q.y - 20 * s}, {q.x, q.y - 6 * s}, 2 * s, kAccent); }
        } else {
            glm::vec2 c(0), d(0);
            if (cam_.project(f.way.world(l.pos), c)) d = q - c;
            d = glm::length(d) > 1 ? glm::normalize(d) : glm::vec2(0, 1);
            const glm::vec2 e = glm::clamp(q, lo, hi), n(-d.y, d.x), tip = e + d * 16.f * s;
            for (float m : {-1.f, 1.f}) ui.line(tip, e - d * 6.f * s + n * m * 14.f * s, 4 * s, kAccent);
            const float tx = std::clamp(e.x - tw / 2, 6 * s, size_.x - tw - 6 * s);
            ui.rect(tx, e.y - 46 * s, tw, 24 * s, kPanel); ui.text(tx + 9 * s, e.y - 43 * s, 14 * s, kAccent, t);
        }
    }
    if (f.fadeIn > 0) ui.rect(0, 0, size_.x, size_.y, rgba(0x000000, f.fadeIn));
    // Instruments
    const float w = 500 * s, ph = 74 * s, x = (size_.x - w) / 2, y = size_.y - pad - ph;
    ui.rect(x, y, w, ph, kPanel); ui.rect(x, y, w, 2 * s, rgba(0xe08a50, 0.55f));
    const float safe = l.safeFall(h);
    const bool fast = fall > safe * 1.05f;
    const bool near = h < 40;
    const float limit = near ? k.clean.drift : 12;
    const struct { const char* name; std::string value; uint32_t color; } cells[3] = {
        {"Height", num(h) + " m", kText},
        {"Falling", one(std::max(0.f, fall)) + " m/s", fast ? fall > safe * 1.35f ? kBad : kWarn : kAccent},
        {"Sideways", one(std::abs(drift)) + " m/s", std::abs(drift) > limit ? kWarn : kAccent}};
    for (int i = 0; i < 3; i++) { const float cx = x + pad + float(i) * 122 * s; ui.text(cx, y + 12 * s, 13 * s, kDim, cells[i].name); ui.text(cx, y + 31 * s, 22 * s, cells[i].color, cells[i].value); }
    const float fx = x + pad + 366 * s, fw = 102 * s, left = l.fuel / std::max(1.f, k.fuel);
    ui.text(fx, y + 12 * s, 13 * s, kDim, "Fuel");
    ui.rect(fx, y + 37 * s, fw, 12 * s, rgba(0xffffff, 0.14f)); ui.rect(fx, y + 37 * s, fw * left, 12 * s, l.fuel < 8 ? kBad : kAccent);
    // One thing to do now
    if (flying && !f.paused) {
        const float want = std::clamp(-l.pos.x * 0.13f, -11.f, 11.f), off = want - drift;
        std::string t; uint32_t c = kText;
        if (l.fuel <= 0) t = "The fuel has run out", c = kBad;
        else if (fast) t = "Too fast! Hold Space to brake", c = fall > safe * 1.35f ? kBad : kWarn;
        else if (l.time < 5) t = "Hold Space to fire the engine. A and D lean the ship";
        else if (std::abs(off) > (near ? 1.6f : 3.f)) t = off > 0 ? "Lean right with D, and fire with Space" : "Lean left with A, and fire with Space";
        else if (near) t = "Gently now: touch down slower than " + num(k.clean.fall) + " m/s";
        else t = "Good. Let it fall, and brake when the number turns yellow", c = kAccent;
        const float tw = ui.textWidth(18 * s, t) + 2 * pad;
        ui.rect((size_.x - tw) / 2, y - 48 * s, tw, 38 * s, kPanel);
        ui.text((size_.x - tw) / 2 + pad, y - 40 * s, 18 * s, c, t);
    }
    if (flying && !f.paused) {
        const std::string t = "Menu (Esc)";
        ui.rect(size_.x - pad - 130 * s, pad, 130 * s, 34 * s, kPanel);
        menuButton(ui, {size_.x - pad - 130 * s, pad, 130 * s, 34 * s}, t, LandingPause, false, 14.5f * s);
        const std::string head = "Land the ship in the circle";
        ui.rect(pad, pad, ui.textWidth(17 * s, head) + 2 * pad, 38 * s, kPanel); ui.rect(pad, pad, 3 * s, 38 * s, kAccent);
        ui.text(pad * 2, pad + 8 * s, 17 * s, kText, head);
    }
    if (l.end == Landing::End::Clean || l.end == Landing::End::Rough) {
        const bool clean = l.end == Landing::End::Clean;
        std::string t = clean ? "Clean landing!" : "Down in one piece", u;
        static const char* const names[kResources] = {" ice", " regolith", " metals"};
        if (clean) { for (size_t i = 0; i < kResources; i++) if (k.reward[i]) u += (u.empty() ? "" : ", ") + std::to_string(k.reward[i]) + names[i]; u = u.empty() ? "Nothing was damaged" : "Nothing was damaged: " + u + " extra"; }
        else u = l.why == Landing::Why::Fall ? "A little slower next time earns extra supplies" : l.why == Landing::Why::Drift ? "Less speed sideways next time earns extra supplies" : "Straighter next time earns extra supplies";
        const float tw = std::max(ui.textWidth(30 * s, t), ui.textWidth(16 * s, u)) + 3 * pad, tx = (size_.x - tw) / 2, ty = y - 100 * s; // under the ship
        ui.rect(tx, ty, tw, 84 * s, kSolid); ui.rect(tx, ty, tw, 3 * s, clean ? kAccent : rgba(0xe08a50));
        ui.text(tx + (tw - ui.textWidth(30 * s, t)) / 2, ty + 12 * s, 30 * s, clean ? kAccent : kText, t);
        ui.text(tx + (tw - ui.textWidth(16 * s, u)) / 2, ty + 53 * s, 16 * s, kDim, u);
        if (f.after > kSettle) ui.rect(0, 0, size_.x, size_.y, rgba(0x080504, std::min(1.f, (f.after - kSettle) / kFade)));
        return;
    }
    if (!f.paused && (flying || f.after < kPanelAfter)) return;
    // Waiting, or crashed
    ui.rect(0, 0, size_.x, size_.y, rgba(0x080504, 0.45f));
    buttons_.clear();
    const float bw = 420 * s, bh = 258 * s, bx = (size_.x - bw) / 2, by = (size_.y - bh) / 2, in = 24 * s;
    ui.rect(bx, by, bw, bh, kSolid); ui.rect(bx, by, bw, 3 * s, flying ? rgba(0xe08a50) : rgba(0xff6a55));
    std::string why = "The match has not begun yet";
    if (!flying) switch (l.why) {
        case Landing::Why::Missed: why = "It came down outside the circle"; break;
        case Landing::Why::Fall: why = "It fell at " + num(fall) + " m/s. The legs hold up to " + num(k.rough.fall); break;
        case Landing::Why::Drift: why = "It slid sideways at " + num(std::abs(drift)) + " m/s and tipped over"; break;
        case Landing::Why::Lean: why = "It leaned too far and tipped over"; break;
        default: why = "It flew too far from the landing site"; break;
    }
    ui.text(bx + in, by + 18 * s, 28 * s, kText, flying ? "Paused" : "That went wrong");
    ui.text(bx + in, by + 56 * s, 15 * s, kDim, why);
    const struct { const char* t; int a; } rows[3] = {{flying ? "Go on" : "Try again", flying ? LandingGo : LandingRetry}, {"Skip the landing", LandingSkip}, {"Main menu", ToMain}};
    for (int i = 0; i < 3; i++) menuButton(ui, {bx + in, by + (90 + float(i) * 50) * s, bw - 2 * in, 42 * s}, rows[i].t, rows[i].a, i == 0, 17 * s);
}
bool Game::landingKey(SDL_Scancode k) { // true: used
    Flight& f = *flight_;
    const bool flying = f.ship.end == Landing::End::Flying, crashed = f.ship.end == Landing::End::Crash && f.after >= kPanelAfter;
    if (k == SDL_SCANCODE_ESCAPE) { if (flying) f.paused = !f.paused, hear(Sound::Click, 0.5f); return true; }
    if (k == SDL_SCANCODE_RETURN && (f.paused || crashed)) { press(f.paused ? int(LandingGo) : int(LandingRetry)); return true; }
    return false;
}
bool Game::flightPaused() const { return (flight_ && flight_->paused) || (voyage_ && voyage_->paused); }
void Game::pauseLanding() { if (flight_ && flight_->ship.end == Landing::End::Flying) flight_->paused = true; }
} // namespace rf

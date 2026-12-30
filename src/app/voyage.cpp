// Before the landing: the story of why, the launch from Earth and the way across. At the end: the launch from Mars and what follows it.
// A solo match waits all the while. How the rocket flies is in client/voyage.h; this file shows it.
#include "app/game.h"
#include "client/mixer.h"
#include "client/launchsite.h"
#include "client/story.h"
#include <algorithm>
#include <cmath>
#include <glm/gtc/constants.hpp>

namespace rf {
static const uint32_t kText = rgba(0xf6ece4), kDim = rgba(0xdacabf), kAccent = rgba(0x7dffd0), kWarn = rgba(0xffc861), kBad = rgba(0xff8a70);
constexpr float kPage = Mixer::kScene, kSwing = 4.5f, kAfter = 2.6f, kFade = 0.7f, kPanelAfter = 1.4f, kFrozen = 2000, kCloud = 650;
struct Page { Backdrop::Kind where; const char* text; };
static const Page kPages[] = {
    {Backdrop::Space, "Earth, the year 2091. Eleven billion people share one planet."},
    {Backdrop::City, "The great cities could not feed their people. One by one they fell silent."},
    {Backdrop::Dry, "Wells ran dry and mines ran empty. Almost everything was used up."},
    {Backdrop::Pad, "With what was left, people from every country built one rocket."},
    {Backdrop::Pad, "Four of them go first. If they can make a home on Mars, others will follow."}};
// After the launch from Mars, the same pictures the other way round. The first text is filled in
enum Farewell { GreenMars, OverCity, BetterEarth, Ahead, Titan };
static const char* const kFarewell[] = {"", "They came because Earth had nothing left to give. They leave a living world behind.", "What was learned here is making Earth green again.",
    "Ahead lies Titan, a moon of Saturn with ice, seas and thick air.", "Four of them go first. If they can make a home there, others will follow."};
static_assert(std::size(kPages) == std::size(kFarewell));
constexpr int kLast = int(std::size(kPages)) - 1;
static float stageOf(bool out) { return out ? kRocketCut[3] : 36.f; } // where the second stage begins
static float ease(float x) { x = std::clamp(x, 0.f, 1.f); return x * x * (3 - 2 * x); }
static glm::vec4 packed(const glm::quat& q) { return {q.x, q.y, q.z, q.w}; }

void Game::startVoyage(int part, bool out) {
    const Building* site = out ? sim_.launchSite(me_) : nullptr;
    if (sim_.buildings().empty() || (out && !site)) return; // nowhere to land
    flight_.reset();
    voyage_ = std::make_unique<Voyage>(Voyage{VoyagePart(part), 0, Launch(voyageRules_.launch, u64(rnd() * 1e6f) + 1), Trip(voyageRules_.trip)});
    if (out) {
        Voyage& v = *voyage_;
        const float turned = float(site->turn & 3) * glm::half_pi<float>();
        const glm::vec2 c = toMetres(site->pos);
        v.out = v.low = true; v.owner = site->owner;
        v.pad = glm::vec3(c.x, baseHeight(*site) + kRocketDeck, c.y) + glm::vec3(std::cos(turned), 0, -std::sin(turned)) * kRocketX;
        v.face = bestView(v.pad, turned);
        if (v.part == VoyagePart::Story) v.low = false;
        sel_ = Selection{}; markers_.clear(); building_ = deposit_ = 0; placing_ = planting_ = 0; info_ = 0; keys2_ = progress_ = leftDown_ = dragging_ = mapDrag_ = stroke_ = false; typing_ = 0;
    }
    screen_ = Screen::Landing; behind_.clear(); keys_.clear();
    puffs_.clear(); bits_.clear(); burst_.age = 99; cam_.shake = {};
    filmVoyage(0);
}
void Game::leaveNow(int part) {
    if (sim_.canLaunch(me_) == Sim::Launch::Ok) { Command c; c.type = CommandType::Ship; c.building = 2; c.player = me_; c.tick = sim_.tick(); sim_.queue(c); sim_.step(); }
    if (sim_.shipGone(me_)) startVoyage(part, true);
}
void Game::nextPart() {
    if (!voyage_) return;
    if (voyage_->out) { if (voyage_->part == VoyagePart::Launch) startVoyage(int(VoyagePart::Story), true); else endVoyage(); return; }
    const int next = int(voyage_->part) + 1;
    if (next <= int(VoyagePart::Trip)) { startVoyage(next); return; }
    voyage_.reset();
    settings.beginning = 1; keepSettings(); // from Earth only once; the landing is still to come
    startLanding();
    if (flight_) flight_->fadeIn = 1;
}
void Game::endVoyage() {
    const glm::vec3 pad = voyage_->pad;
    voyage_.reset();
    if (screen_ == Screen::Landing) screen_ = Screen::None;
    behind_.clear(); keys_.clear(); puffs_.clear(); burst_.age = 99;
    cam_.lookAt({pad.x, pad.z}, 110, 0.55f);
    if (storyOn()) card_ = {"On the way to Titan", "Four people came to Mars. Now four have gone on.", "Mars is yours: build on as long as you like.", 0}, goalList_ = false;
}
void Game::nextPage() {
    Voyage& v = *voyage_;
    if (v.page >= kLast) { nextPart(); return; }
    v.page++; v.age = 0;
    if (v.out) {
        v.low = v.page == OverCity; puffs_.clear();
        if (v.low) for (int i = 0; i < 520; i++) { // the trail of the ship, already spread by the wind
            const float h = 760 * std::pow(rnd(), 1.4f), a = rnd() * glm::two_pi<float>(), w = 1.5f + h * 0.012f;
            puff(v.pad + glm::vec3(std::cos(a) * w + h * h * 0.00022f, h, std::sin(a) * w), {0.5f + h * 0.004f, 0.3f, 0}, 30, 4 + 0.018f * h, 0.34f, -1e5f);
            puffs_.back().seed += kVapour; puffs_.back().age = 5;
        }
    }
    filmVoyage(0);
}
void Game::pressVoyage(int a) {
    if (!voyage_) return;
    if (a == LandingPause) voyage_->paused = true;
    if (a == LandingGo) voyage_->paused = false;
    if (a == LandingSkip) { if (voyage_->out) endVoyage(); else finishLanding(false); return; }
    if (a == LandingRetry) { startVoyage(int(voyage_->part), voyage_->out); return; }
    if (a == VoyagePage && voyage_->part == VoyagePart::Story) { hear(Sound::Click, 0.4f); nextPage(); return; }
    if (a == VoyageSkip) nextPart();
}
bool Game::voyageKey(SDL_Scancode k) { // true: used
    Voyage& v = *voyage_;
    const bool lost = v.launch.end == Launch::End::Lost;
    if (k == SDL_SCANCODE_ESCAPE) { if (!lost) v.paused = !v.paused, hear(Sound::Click, 0.5f); return true; }
    if (v.paused) { if (k == SDL_SCANCODE_RETURN) { press(LandingGo); return true; } return false; }
    if (lost) { if (k == SDL_SCANCODE_RETURN && v.after > kPanelAfter) press(LandingRetry); return k == SDL_SCANCODE_RETURN; }
    if (v.part == VoyagePart::Story && (k == SDL_SCANCODE_SPACE || k == SDL_SCANCODE_RETURN || k == SDL_SCANCODE_RIGHT)) { hear(Sound::Click, 0.4f); nextPage(); return true; }
    return false;
}

void Game::updateVoyage(float dt) {
    Voyage& v = *voyage_;
    if (!focus_ && !autoFly && v.launch.end != Launch::End::Lost) v.paused = true; // another window is in front
    if (v.paused) { filmVoyage(0); return; }
    v.age += dt;
    const auto key = [&](SDL_Scancode a, SDL_Scancode b) { return keys_.count(a) || keys_.count(b); };
    Stick s;
    s.lean = float(key(SDL_SCANCODE_D, SDL_SCANCODE_RIGHT)) - float(key(SDL_SCANCODE_A, SDL_SCANCODE_LEFT));
    s.burn = key(SDL_SCANCODE_SPACE, SDL_SCANCODE_W) || key(SDL_SCANCODE_UP, SDL_SCANCODE_UP);
    if (v.part == VoyagePart::Story) {
        if (v.age > kPage) { nextPage(); if (!voyage_ || v.part != VoyagePart::Story) return; }
    } else if (v.part == VoyagePart::Launch) {
        Launch& l = v.launch;
        const Launch::Part was = l.part;
        const int count = int(std::ceil(l.count));
        const float before = l.pos.y;
        if (autoFly) s = launchPilot(l);
        if (l.end == Launch::End::Flying) {
            l.update(dt, s);
            if (l.part != was && l.part == Launch::Part::Countdown) hear(Sound::Click, 0.8f);
            if (l.part == Launch::Part::Countdown && int(std::ceil(l.count)) != count) hear(Sound::Click, 0.8f);
            if (l.part != was && l.part == Launch::Part::Drop) hear(Sound::Warning, 0.5f);
            if (l.part != was && l.part == Launch::Part::Second) { hear(Sound::Place, 0.9f); v.dropped = 0; v.dropAxis = l.lean; }
            if (l.end == Launch::End::Space) hear(Sound::Age, 0.8f);
            if (l.end == Launch::End::Lost && v.out) hear(Sound::Warning, 0.9f); // it comes back to the pad by itself
            else if (l.end == Launch::End::Lost) {
                const glm::vec3 p = rocketAt() + leaning(l.lean) * (l.part == Launch::Part::Second ? 48.f : 28.f);
                hear(Sound::Impact, 0.9f); burst_ = {p, 0};
                for (int i = 0; i < 40; i++) { const float a = rnd() * glm::two_pi<float>(), u = 8 + 20 * rnd(); bits_.push_back({p, {std::cos(a) * u, 10 + 22 * rnd(), std::sin(a) * u}, {0, std::sin(a), 0, std::cos(a)}, 0, 1.4f + 2.6f * rnd()}); }
                for (int i = 0; i < 90; i++) { const float a = rnd() * glm::two_pi<float>(), b = rnd() * 2 - 1; puff(p + glm::vec3(std::cos(a), b, std::sin(a)) * (6 * rnd()), glm::vec3(std::cos(a), b, std::sin(a)) * (4 + 12 * rnd()), 2.5f + 3 * rnd(), 5 + 6 * rnd(), 0.6f, -1e5f); }
            }
        } else v.after += dt;
        v.dropped += dt;
        // Smoke: along the ground at first, then a trail that stays behind
        if (v.low && l.pos.y > kCloud) { v.low = false; puffs_.clear(); } // hidden by a cloud
        const glm::vec3 at = rocketAt(), axis = leaning(l.lean);
        const float size = v.out ? 0.62f : 1.f, foot = v.low ? v.pad.y - 3 : 0.f;
        const float thin = std::exp(-l.pos.y / 14000);
        if (l.engine > 0.05f && thin > 0.03f && l.end == Launch::End::Flying) {
            v.smokeDebt += dt * 260 * l.engine * std::max(0.35f, thin);
            const glm::vec3 out = at + axis * (l.part == Launch::Part::Second ? stageOf(v.out) : 0.f);
            const float fall = l.pos.y > kFrozen ? l.speed : 0.f;
            for (; v.smokeDebt > 1; v.smokeDebt -= 1) {
                const float a = rnd() * glm::two_pi<float>();
                const glm::vec3 d(std::cos(a), 0, std::sin(a));
                const size_t had = puffs_.size();
                if (out.y - foot < 70 * size && rnd() < 0.75f) puff(glm::vec3(out.x, foot + 1.5f, out.z) + d * (6 + 6 * rnd()) * size, (d * (26 + 24 * rnd()) + glm::vec3(0, 2 + 6 * rnd(), 0)) * size, 5 + 6 * rnd(), (3 + 4 * rnd()) * size, 0.55f, foot - 3);
                else puff(out - axis * (12 + 18 * rnd()) * size + d * (2.f * rnd()), -axis * std::min(320.f, 20 + fall * 0.4f) + d * (3 + 5 * rnd()), fall > 0 ? 1.2f + rnd() : 4 + 5 * rnd(), (2.2f + 2 * rnd()) * size, 0.5f * std::sqrt(thin), -1e5f);
                if (v.low && puffs_.size() > had) puffs_.back().seed += kVapour;
            }
        }
        if (l.pos.y > kFrozen) { // the picture stays with the rocket from here on
            if (before <= kFrozen) v.crossed = l.pos.x;
            for (Puff& p : puffs_) if (p.vel.y > -20) p.vel.y -= l.speed * 0.4f;
        }
        if (l.end == Launch::End::Space && v.after > kAfter + kFade) { nextPart(); return; }
    } else {
        Trip& t = v.trip;
        if (v.age > kSwing) {
            t.update(dt, autoFly ? tripPilot(t) : s.lean);
            if (t.there()) { if (v.after == 0) hear(Sound::Research, 0.8f); v.after += dt; }
        }
        if (v.after > 1.6f + kFade) { nextPart(); return; }
    }
    filmVoyage(dt);
}

// Where the foot of the rocket is drawn. High up the picture travels along, or the numbers would grow too large.
glm::vec3 Game::rocketAt() const {
    const Launch& l = voyage_->launch;
    if (overCity()) return voyage_->pad + leaning(glm::half_pi<float>()) * l.pos.x + glm::vec3(0, l.pos.y, 0);
    return {l.pos.y > kFrozen ? voyage_->crossed : l.pos.x, 3 + std::min(l.pos.y, kFrozen), 0};
}
glm::vec3 Game::leaning(float a) const {
    const float f = overCity() ? voyage_->face : 0.f;
    return {std::sin(a) * std::cos(f), std::cos(a), -std::sin(a) * std::sin(f)};
}
float Game::bestView(glm::vec3 pad, float turned) const {
    float best = 0, most = -1e9f;
    for (int i = 0; i < 24; i++) {
        const float f = float(i) / 24 * glm::two_pi<float>(), yaw = f + 0.30f; // as in filmVoyage
        const glm::vec2 out(std::sin(yaw), std::cos(yaw));
        float worth = 0;
        for (int k = 1; k <= 9; k++) { // whatever stands between the camera and the rocket
            const glm::vec2 p = glm::vec2(pad.x, pad.z) + out * (float(k) * 9);
            if (p.x < 8 || p.y < 8 || p.x > 1016 || p.y > 1016) { worth -= 20; continue; }
            worth -= std::max(0.f, ground_.height(p.x, p.y) - (pad.y - 2)) * 1.5f;
            if (k > 2) for (const Building& b : shown_) { const glm::vec2 d = glm::abs(toMetres(b.pos) - p) - rf::halfOf(sim_.typeOf(b), b.turn); if (std::max(d.x, d.y) < 3) worth -= k > 6 ? 9.f : 4.f; }
        }
        const glm::vec2 tower(-std::cos(turned), std::sin(turned)), bright(std::sin(turned), std::cos(turned)); // the other side of the ship is black
        worth += 12 * glm::dot(out, bright) - 90 * std::max(0.f, glm::dot(out, tower) - 0.45f);
        worth += 7 * glm::dot(out, glm::normalize(glm::vec2(-0.80f, -0.42f))); // rather with the sun than against it
        if (worth > most) most = worth, best = f;
    }
    return best;
}
void Game::filmVoyage(float dt) {
    Voyage& v = *voyage_;
    glm::vec3 eye(0), at(0, 0, -1);
    const float t = v.age, k = t / kPage;
    const auto around = [&](glm::vec3 p) { return glm::angleAxis(v.low ? v.face : 0.f, glm::vec3(0, 1, 0)) * p; };
    if (v.part == VoyagePart::Story && v.out) {
        eye = {0, 0, 0}; at = {0, 0, -10};
        if (v.low) { eye = v.pad + around(glm::angleAxis(0.16f * k, glm::vec3(0, 1, 0)) * glm::vec3(34, 34 + 8 * k, 150)); at = v.pad + glm::vec3(0, 40 + 14 * k, 0); }
    } else if (v.part == VoyagePart::Story) switch (v.page) {
        case 0: eye = {0, 0, 0}; at = {0, 0, -10}; break;
        case 1: eye = {2.6f - 1.4f * k, 9.5f - 3.5f * k, 66 - 17 * k}; at = {-1.5f, 8.5f + 1.5f * k, -40}; break; // floating down the avenue
        case 2: eye = {9 - 7 * k, 2.6f, 27 - 3 * k}; at = {-6, 4.6f, -20}; break;
        case 3: eye = {94 - 14 * k, 8 + 6 * k, 134 - 9 * k}; at = {-2, 24, 0}; break;
        default: eye = {4.2f - 1.2f * k, 2.0f, 76 - 1.35f * t}; at = {-0.6f, 6.0f + 5 * k, 30}; break;
    } else if (v.part == VoyagePart::Launch) {
        const Launch& l = v.launch;
        const bool two = l.part == Launch::Part::Second;
        const float wantAlong = v.out ? two ? 31.f : 21.f : two ? 47.f : 30.f, wantDist = (two ? 84.f : 100 + 26 * ease(l.time / 6)) * (v.out ? 0.72f : 1.f);
        const float e = dt > 0 ? 1 - std::exp(-dt * 2) : v.dist > 0 ? 0.f : 1.f;
        v.along += (wantAlong - v.along) * e; v.dist += (wantDist - v.dist) * e;
        const float high = ease(l.pos.y / 40000), yaw = 0.30f, up = glm::mix(v.out ? 0.02f : -0.10f, 0.20f, std::max(high, 0.35f * ease(l.pos.y / 600)));
        at = rocketAt() + leaning(l.lean) * v.along - glm::vec3(0, 5, 0);
        eye = at + around({std::sin(yaw) * std::cos(up), std::sin(up), std::cos(yaw) * std::cos(up)}) * v.dist;
        if (!v.low) eye.y = std::max(eye.y, 5.f);
        const float rumble = l.engine * 0.28f * std::exp(-l.pos.y / 9000) + 0.05f * l.engine;
        const glm::vec3 shake = cam_.shake * 3.f + glm::vec3(std::sin(time_ * 47), std::sin(time_ * 61), 0) * rumble;
        eye += shake; at += shake;
    } else {
        const float a = glm::pi<float>() * (1 - ease(t / kSwing));
        const auto turn = [&](glm::vec3 p) { return glm::vec3(p.x * std::cos(a) + p.z * std::sin(a), p.y, -p.x * std::sin(a) + p.z * std::cos(a)); };
        eye = turn({0, 17, 78}); at = turn({0, 6, 0});
    }
    if (v.low) cam_.film(eye, at, ground_, size_); else cam_.film(eye, at, size_);
}

void Game::drawVoyage(Renderer& r) {
    const auto model = [&](const char* n) { const int m = r.model(n); if (m < 0) fatal(std::string("Missing model ") + n); return m; };
    static const int one = model("stage_one"), two = model("stage_two"), wings = model("wings"), tower = model("tower"), flame = model("flame"), pump = model("derrick"), tree = model("dead_tree"), engines = model("titan_engines"), sails = model("titan_wings"), ship = model("wreck"), car = model("car"), van = model("van"), bus = model("bus"), post = model("lamp_post"), block[6] = {model("ruin_a"), model("ruin_b"), model("ruin_c"), model("ruin_d"), model("ruin_f"), model("ruin_e")},
        wild[3] = {model("wild_birch"), model("wild_willow"), model("wild_pine")}, tuft = model("wild_grass"), shrub = model("wild_juniper");
    const Voyage& v = *voyage_;
    const float t = v.age;
    const glm::vec4 still(0, 0, 0, 1);
    const auto turned = [](float a) { return packed(glm::angleAxis(a, glm::vec3(0, 1, 0))); };
    const auto put = [&](int m, glm::vec3 p, glm::vec4 q, float scale = 1, bool lit = true) { r.models.push_back({m, p, q, kTeam[0], scale, 1e5f, lit, true}); };
    Atmosphere air; Backdrop& b = r.back;
    air.glow = 0; air.storm = 0; air.lamps = 0; air.stars = 0; air.exposure = 1;
    const auto day = [&](glm::vec3 dir, glm::vec3 sun, float ambient, glm::vec3 low, glm::vec3 high, float haze) { air.sunDir = glm::normalize(dir); air.sun = sun; air.ambient = glm::vec3(ambient); air.low = low; air.high = high; air.haze = haze; };
    b.height = cam_.eye.y / 1000;
    const glm::vec3 paint = kTeam[(v.out ? v.owner : me_) % 4];
    const auto piece = [&](int m, glm::vec3 p, glm::vec4 q, bool lit = true) { r.models.push_back({m, p, q, paint, 1, 1e5f, lit, true}); };
    const auto traveller = [&](glm::vec3 p, const glm::quat& q, float burn) { // the ship to Titan with its wings open, p: its middle
        const glm::vec3 foot = p - q * glm::vec3(0, 30, 0);
        for (int i = 3; i < kRocketParts; i++) piece(rocketModel_[size_t(i)], foot, packed(q));
        piece(engines, foot, packed(q)); piece(sails, foot, packed(q));
        if (burn > 0) put(flame, foot + q * glm::vec3(0, 19.6f, 0), packed(q), burn * (0.95f + 0.05f * std::sin(time_ * 80)));
    };
    if (v.out && v.part == VoyagePart::Story) {
        if (v.low) return; // the city as it is, under the trail
        b.kind = Backdrop::Space;
        day({-0.80f, 0.30f, 0.22f}, glm::vec3(1, 0.97f, 0.92f) * 4.6f, 0.12f, {0, 0, 0}, {0, 0, 0}, 0);
        const float k = t / kPage;
        if (v.page == GreenMars) { b.spin = 0.4f + t * 0.012f; b.ball[0] = {{0.75f, 0.12f, -3.5f + 0.045f * t}, 2}; }
        else if (v.page == BetterEarth) { b.spin = 0.4f + t * 0.012f; b.ball[0] = {{-0.70f, 0.10f, -3.3f + 0.03f * t}, 5 + 0.98f * ease(k * 1.25f - 0.1f)}; }
        else if (v.page == Ahead) {
            b.ball[0] = {{1.55f, 0.50f, -5.4f + 0.06f * t}, 3}; b.ball[1] = {glm::vec3(-0.30f, 0.06f, -1) * (17.f - 0.25f * t), 4};
            traveller({-13 - 0.5f * t, -9 + 0.15f * t, -62 - 1.2f * t}, glm::angleAxis(0.35f, glm::vec3(0, 1, 0)) * glm::angleAxis(-1.25f, glm::vec3(1, 0, 0)), 1.5f);
        } else {
            b.ball[0] = {{-3.6f, 2.0f, -12.5f}, 3}; b.ball[1] = {glm::vec3(0.35f, 0.02f, -1) * (4.3f - 0.09f * t), 4};
            traveller({4 + 0.75f * t, -7 + 0.55f * t, -52 - 7.5f * t}, glm::angleAxis(-0.24f, glm::vec3(0, 1, 0)) * glm::angleAxis(-1.42f, glm::vec3(1, 0, 0)), 1.5f);
        }
    } else if (v.part == VoyagePart::Story && v.page == 0) {
        b.kind = Backdrop::Space; b.spin = 0.4f + t * 0.012f;
        b.ball[0] = {{0.75f, 0.12f, -3.5f + 0.045f * t}, 0};
        day({-0.80f, 0.30f, 0.22f}, glm::vec3(1, 0.97f, 0.92f) * 4.6f, 0.1f, {0, 0, 0}, {0, 0, 0}, 0);
    } else if (v.part == VoyagePart::Story && v.page == 1) {
        b.kind = Backdrop::City; b.smog = 0.34f;                      // nobody has been here for years: a still, hazy morning
        day({-0.52f, 0.40f, -0.42f}, glm::vec3(1, 0.86f, 0.66f) * 4.9f, 0.80f, {0.60f, 0.60f, 0.53f}, {0.36f, 0.42f, 0.46f}, 0.0036f);
        static const glm::vec3 walls[] = {{0.34f, 0.31f, 0.26f}, {0.27f, 0.265f, 0.25f}, {0.38f, 0.32f, 0.24f}, {0.25f, 0.26f, 0.255f}, {0.33f, 0.25f, 0.20f}, {0.30f, 0.32f, 0.29f}};
        static const glm::vec3 paints[] = {{0.30f, 0.29f, 0.27f}, {0.10f, 0.09f, 0.085f}, {0.24f, 0.10f, 0.06f}, {0.09f, 0.13f, 0.16f}, {0.27f, 0.21f, 0.09f}, {0.20f, 0.13f, 0.09f}};
        const auto dice = [](int x, int z, u32 salt) { u32 h = (u32(x) * 73856093u) ^ (u32(z) * 19349663u) ^ (salt * 83492791u); h ^= h >> 13; h *= 0x5bd1e995u; h ^= h >> 15; return float(h % 4096) / 4096.f; };
        const auto grow = [&](int m, glm::vec3 p, float turn, float size) { if (cam_.visible(p + glm::vec3(0, 2, 0), 6 * size)) r.models.push_back({m, p, turned(turn), glm::vec3(1), size, 1e5f, false, true, false, false, false, 420}); };
        for (int z = 1; z >= -13; z--) for (int x = -7; x <= 6; x++) {
            const glm::vec3 p((float(x) + 0.5f) * 40 + (x < 0 ? -6.f : 6.f), 0, (float(z) + 0.5f) * 40); // the avenue in the middle is wider
            if (!cam_.visible(p + glm::vec3(0, 20, 0), 45)) continue;
            const float q = dice(x, z, 1);
            if (q > 0.93f && z < -1) continue;                        // here nothing stands any more
            const bool street = x == -1 || x == 0;
            static const int first[2][3] = {{3, 0, 2}, {1, 2, 0}};    // chosen by hand where the eye looks
            const int which = street && z > -2 ? first[x + 1][1 - z] : z < -3 && dice(x, z, 2) < 0.10f ? 5 : int(q / 0.931f * 5) % 5; // few are tall, and those are far away
            r.models.push_back({block[which], p, turned(float(int(dice(x, z, 3) * 4)) * glm::half_pi<float>()), walls[size_t(dice(x, z, 4) * float(std::size(walls)))], 0.94f + 0.08f * dice(x, z, 5), 1e5f, false, true, false, false, false, 900});
        }
        for (int k = 0; k < 44; k++) for (int lane = 0; lane < 4; lane++) { // cars stand where they were left
            const float z = 44 - float(k) * 7.6f, x = (float(lane) - 1.5f) * 3.6f;
            if (dice(k, lane, 10) > 0.40f || (z > 26 && lane < 3 && lane > 0)) continue;
            const float askew = (dice(k, lane, 11) - 0.5f) * (dice(k, lane, 12) < 0.25f ? 2.4f : 0.35f);
            const glm::vec3 p(x + 1.2f * (dice(k, lane, 13) - 0.5f), 0, z + 3 * dice(k, lane, 14));
            r.models.push_back({dice(k, lane, 15) < 0.25f ? van : car, p, turned((lane > 1 ? 0 : glm::pi<float>()) + askew), paints[size_t(dice(k, lane, 16) * float(std::size(paints)))], 1.06f, 1e5f, false, true});
            for (int i = 0; i < 5; i++) { const float a = 6.28f * dice(k * 5 + i, lane, 17); grow(tuft, p + glm::vec3(1.25f * std::sin(a), 0, 2.3f * std::cos(a)), a, 0.7f + 0.8f * dice(k * 5 + i, lane, 18)); }
        }
        r.models.push_back({bus, {-5.4f, 0, 12}, turned(0.42f), {0.30f, 0.16f, 0.05f}, 1, 1e5f, false, true});
        for (int k = 0; k < 14; k++) for (int side : {-1, 1}) if (dice(k, side, 20) < 0.75f)
            r.models.push_back({post, {float(side) * 9.6f, 0, 48 - 24.f * float(k)}, packed(glm::angleAxis((dice(k, side, 21) - 0.5f) * 0.35f, glm::vec3(0, 0, 1)) * glm::angleAxis((side > 0 ? glm::pi<float>() : 0.f) + (dice(k, side, 22) - 0.5f), glm::vec3(0, 1, 0))), kTeam[0], 1, 1e5f, false, true});
        for (int k = 0; k < 46; k++) for (int row = 0; row < 4; row++) { // trees on the pavements, and some that broke through the road
            const bool road = row == 1 || row == 2; const float z = 50 - 7.5f * float(k) - 5 * dice(k, row, 30), far = 1 + std::max(0.f, -z) * 0.004f;
            if (dice(k, row, 31) > (road ? 0.24f : 0.66f) || (road && z > 22)) continue;
            const float x = (row < 2 ? -1.f : 1.f) * (road ? 1.5f + 4.5f * dice(k, row, 32) : 8.6f + 3.2f * dice(k, row, 32)), kind = dice(k, row, 33);
            grow(wild[kind < 0.62f ? 0 : kind < 0.80f ? 1 : 2], {x, 0, z}, 6.28f * dice(k, row, 34), (kind >= 0.62f && kind < 0.80f ? 2.4f : 1.25f) * (0.8f + 0.75f * dice(k, row, 35)) * far);
        }
        for (int k = 0; k < 1500; k++) { // weeds: thick along the walls, thinner on the road
            const float z = 60 - 175 * std::pow(dice(k, 1, 40), 1.25f), e = dice(k, 2, 40), x = (dice(k, 3, 40) < 0.5f ? -1.f : 1.f) * (e < 0.68f ? 7.2f + 5.4f * dice(k, 4, 40) : 7.2f * dice(k, 4, 40));
            grow(e > 0.62f && e < 0.70f ? shrub : tuft, {x, 0, z}, 6.28f * dice(k, 5, 40), 0.55f + 0.95f * dice(k, 6, 40) * dice(k, 7, 40) + (e < 0.68f ? 0.35f : 0.f));
        }
    } else if (v.part == VoyagePart::Story && v.page == 2) {
        b.kind = Backdrop::Dry; b.smog = 0.24f;
        day({-0.90f, 0.33f, 0.16f}, glm::vec3(1, 0.76f, 0.50f) * 5.2f, 0.70f, {0.72f, 0.56f, 0.38f}, {0.33f, 0.36f, 0.38f}, 0.0019f);
        static const glm::vec4 pumps[] = {{-15, -16, 0.35f, 1.1f}, {52, -96, 2.6f, 1.1f}, {-46, -74, 0.7f, 1.1f}, {64, -120, 3.6f, 1.1f}, {-20, -128, 1.4f, 1.1f}, {-90, -150, 0.2f, 1.1f}}, trees[] = {{-11.6f, 12.2f, 0.6f, 0.95f}, {-46, -22, 2, 1.1f}, {38, -30, 4, 1.2f}, {-62, -44, 3, 1.2f}, {74, -62, 5, 1.3f}, {-6, -96, 1, 1.3f}};
        for (const auto& p : pumps) put(pump, {p.x, 0, p.y}, turned(p.z), p.w);
        for (const auto& p : trees) put(tree, {p.x, 0, p.y}, turned(p.z), p.w);
        put(ship, {13.5f, 0, -58}, turned(2.72f));
        static const glm::vec3 coats[] = {{0.20f, 0.15f, 0.11f}, {0.12f, 0.14f, 0.17f}, {0.25f, 0.09f, 0.07f}, {0.27f, 0.24f, 0.19f}, {0.09f, 0.09f, 0.10f}};
        for (int i = 0; i < 26; i++) { // they leave, in one long line
            const float f = float(i), size = i % 6 == 2 ? 0.68f : 0.94f + 0.02f * float(i * 5 % 7), pace = 0.95f + 0.05f * std::sin(f * 3.7f), z = -4 - 2.3f * f - pace * t, x = -5.5f + 0.045f * z + 0.9f * std::sin(f * 2.4f) + 0.5f * std::sin(f * 5.1f);
            r.people.push_back({{x, 0, z}, turned(glm::half_pi<float>()), coats[size_t(i * 7) % std::size(coats)], 10 + std::fmod(kStep * pace * t / size + f * 1.9f, glm::two_pi<float>()), 1 + i % 2, size});
        }
    } else if (v.part == VoyagePart::Trip) {
        b.kind = Backdrop::Space; b.spin = 0.9f + t * 0.01f;
        const Trip& w = v.trip;
        const float near = 1 / glm::mix(1 / 70.f, 1 / 4.0f, w.way * w.way * (0.4f + 0.6f * w.way)), side = -w.off * 0.30f;
        b.ball[0] = {glm::vec3(std::sin(side), 0.10f, -std::cos(side)) * near, 1};
        b.ball[1] = {glm::vec3(-0.30f, 0.02f, 0.95f) * (2.9f + 0.55f * t + 60 * w.way), 0};
        day({0.62f, 0.42f, 0.62f}, glm::vec3(1, 0.96f, 0.9f) * 4.8f, 0.16f, {0, 0, 0}, {0, 0, 0}, 0);
        const glm::quat nose = glm::angleAxis(-w.push * 0.10f, glm::vec3(0, 1, 0)) * glm::angleAxis(-w.push * 0.16f, glm::vec3(0, 0, 1)) * glm::angleAxis(-glm::half_pi<float>(), glm::vec3(1, 0, 0));
        const glm::vec3 p(0, 0, 12);
        put(two, p, packed(nose)); put(wings, p, packed(nose));
        if (std::abs(w.push) > 0.05f && !w.there()) { // small jets near the nose
            const float d = w.push > 0 ? -1.f : 1.f; // out on the other side
            const glm::quat q = nose * glm::angleAxis(d * glm::half_pi<float>(), glm::vec3(0, 0, 1));
            put(flame, p + nose * glm::vec3(d * 4.6f, 15, 0), packed(q), std::abs(w.push) * (0.9f + 0.1f * std::sin(time_ * 80)));
        }
    } else { // at the launch pad, or on the way up
        const Launch& l = v.launch;
        const bool flying = v.part == VoyagePart::Launch, dusk = !flying && v.page == 3;
        b.kind = v.out ? Backdrop::Home : Backdrop::Pad; b.smog = v.out ? 0.03f : dusk ? 0.045f : 0.10f;
        const float h = l.pos.y > kFrozen ? l.pos.y - kFrozen : 0;
        b.height += h / 1000; b.base = l.pos.y > 600 ? rocketAt().y : 0;
        b.shift = {l.pos.y > kFrozen ? l.pos.x - v.crossed : 0.f, 0};
        const float thin = std::exp(-b.height / 9);
        if (dusk) day({-0.62f, 0.060f, -0.75f}, glm::vec3(1, 0.44f, 0.20f) * 2.4f, 0.55f, glm::vec3(0.34f, 0.24f, 0.22f), {0.085f, 0.145f, 0.30f}, 0.0004f);
        else day({-0.62f, 0.40f, 0.62f}, glm::vec3(1, 0.86f, 0.70f) * 4.6f, glm::mix(0.28f, 0.85f, thin), glm::vec3(0.55f, 0.62f, 0.72f) * thin, glm::vec3(0.20f, 0.33f, 0.58f) * thin, 0.0003f * thin);
        const glm::quat face = glm::angleAxis(v.low ? v.face : 0.f, glm::vec3(0, 1, 0)), lean = glm::angleAxis(-l.lean, face * glm::vec3(0, 0, 1));
        const glm::vec3 at = rocketAt(), axis = leaning(l.lean);
        const float stage = stageOf(v.out);
        glm::vec4 hull = packed(lean); // as it stood on the site
        if (const Building* site = v.low ? sim_.launchSite(me_) : nullptr) hull = packed(lean * glm::angleAxis(float(site->turn & 3) * glm::half_pi<float>(), glm::vec3(0, 1, 0)));
        if (l.pos.y < kFrozen && !v.out) put(tower, {0, 0, 0}, still);
        if ((dusk || l.engine > 0) && !v.low) air.lamps = 1;
        if (dusk) for (float x : {-20.f, 20.f}) for (float z : {-18.f, 18.f}) r.lamps.push_back({{x, z, 34, 0}, {glm::vec3(3.2f, 2.9f, 2.4f), 0}});
        const bool second = l.part == Launch::Part::Second, there = v.out || l.end != Launch::End::Lost;
        if (v.out) {
            for (int i = second ? 3 : 0; i < kRocketParts; i++) piece(rocketModel_[size_t(i)], at, hull);
            if (second) piece(engines, at, hull, false);
            else piece(frostModel_, at, hull, false);
        } else if (there) {
            if (!second) put(one, at, packed(lean));
            put(two, at + axis * stage, packed(lean));
        }
        if (second && v.dropped < 9) { // the empty stage falls behind, tumbling
            const float d = v.dropped;
            const glm::quat q = glm::angleAxis(-v.dropAxis + d * d * 0.05f, face * glm::vec3(0, 0, 1));
            const glm::vec3 a0 = leaning(v.dropAxis), p = at - a0 * (9 * d + 16 * d * d) - glm::vec3(0, 3 * d * d, 0);
            if (v.out) for (int i = 0; i < 3; i++) piece(rocketModel_[size_t(i)], p, packed(q), false);
            else put(one, p, packed(q), 1, false);
        }
        if (l.engine > 0.03f && there) {
            const float beat = 0.92f + 0.10f * std::sin(time_ * 90) + 0.06f * std::sin(time_ * 131), wide = 1 + 0.7f * (1 - thin);
            if (second) put(flame, at + axis * (v.out ? 19.6f : stage + 0.6f), packed(lean), (v.out ? 2.0f : 3.4f) * l.engine * beat * wide);
            else if (v.out) { put(flame, at + axis * 0.5f, packed(lean), 3.9f * l.engine * beat * wide); for (int i = 0; i < 6; i++) { const float a = float(i) * glm::two_pi<float>() / 6; put(flame, at + lean * glm::vec3(std::cos(a) * 1.62f, 0.3f, std::sin(a) * 1.62f), packed(lean), 1.9f * l.engine * beat); } }
            else { put(flame, at + axis * 1.f, packed(lean), 6.6f * l.engine * beat * wide); for (int i = 0; i < 6; i++) { const float a = float(i) * glm::two_pi<float>() / 6; put(flame, at + lean * glm::vec3(std::cos(a) * 2.8f, 0.6f, std::sin(a) * 2.8f), packed(lean), 3.3f * l.engine * beat); } }
            const float low = std::exp(-l.pos.y / 120);
            b.fire = 0.45f * l.engine * std::exp(-l.pos.y / 260);
            if (!v.low) r.lamps.push_back({{at.x, 0, 60, 0}, {glm::vec3(9, 4.6f, 1.6f) * l.engine * low, 0}});
        }
        if (dusk) { // they came from everywhere to see it, and stand behind the fence
            for (float side : {0.1f, 0.45f, 0.8f, 1.15f, 1.5f}) r.lamps.push_back({{std::sin(side) * 70, std::cos(side) * 70, 24, 0}, {glm::vec3(1.5f, 0.85f, 0.42f), 0}});
            static const glm::vec3 coats[] = {{0.20f, 0.15f, 0.11f}, {0.10f, 0.13f, 0.19f}, {0.28f, 0.07f, 0.06f}, {0.30f, 0.27f, 0.22f}, {0.07f, 0.07f, 0.08f}, {0.08f, 0.15f, 0.12f}, {0.42f, 0.30f, 0.06f}};
            for (int i = 0; i < 620; i++) {
                const auto luck = [&](int k) { return std::fmod(std::abs(std::sin(float(i * 13 + k * 71) * 12.9898f)) * 4375.85f, 1.f); };
                const float a = -0.05f + 1.75f * (float(i) + luck(1)) / 620, d = 62 + 17 * luck(2) * luck(2), x = std::sin(a) * d, z = std::cos(a) * d;
                r.people.push_back({{x, 0, z}, turned(a + glm::half_pi<float>() + 0.5f * (luck(3) - 0.5f)), coats[size_t(i * 5) % std::size(coats)], std::fmod(t * (0.5f + 0.5f * luck(5)) + 6 * luck(6), glm::two_pi<float>()), 1 + i % 2, i % 9 == 4 ? 0.66f : 0.94f + 0.12f * luck(4)});
            }
        }
        if (!flying && !v.out) for (int i = 0; i < 46; i++) { // cold gas escapes and drifts away with the wind
            const float life = 5.5f, f = std::fmod(t + 20 + float(i) * life / 46 * 7.0f, life) / life, seed = std::fmod(float(i) * 0.618f, 1.f);
            const float height = i % 3 == 0 ? 37.5f : i % 3 == 1 ? 6.0f : 3.2f, side = i % 3 == 0 ? 4.6f : 3.0f + 3 * seed;
            const glm::vec3 p(side + (i % 3 ? 15 : 11) * f + 1.6f * std::sin(float(i) * 3.1f) * f, height - (i % 3 == 0 ? 3.5f * f : -2.2f * f * seed), 2.5f * std::sin(float(i) * 1.7f) + 5 * f);
            r.dust.push_back({{p, 0.7f + (i % 3 ? 5.0f : 3.2f) * f}, {seed * 6.28f + 0.4f * f, 0.34f * std::sin(glm::pi<float>() * std::min(1.f, f * 1.05f)) * (1 - 0.4f * f), 0, seed}});
        }
        if (!flying && v.page == 4) for (int i = 0; i < 4; i++) { // the first four, on their way
            const float x = (i & 1 ? 1.25f : -1.25f) + 0.25f * std::sin(float(i) * 2.1f), z = 66 - float(i / 2) * 3.4f - float(i & 1) * 0.8f - 1.35f * t;
            r.people.push_back({{x, 0.05f, z}, turned(glm::half_pi<float>()), kTeam[i], 10 + std::fmod(kStep * 1.35f * t + float(i) * 1.7f, glm::two_pi<float>())});
        }
    }
    if (burst_.age < 1.6f) b.fire = std::max(b.fire, 1.8f * (1 - burst_.age / 1.6f));
    if (v.low) b = {}; else r.air = air;
}

void Game::drawVoyageUi(UiCanvas& ui) {
    const Voyage& v = *voyage_;
    const float s = std::min(uiScale(), std::min(size_.x / 640, size_.y / 400)), pad = 16 * s;
    panels_.push_back({0, 0, size_.x, size_.y});
    const auto num = [](float x) { return std::to_string(int(std::lround(x))); };
    const auto one = [](float x) { char b[16]; std::snprintf(b, sizeof b, "%.1f", double(x)); return std::string(b); };
    const auto centred = [&](float y, float size, uint32_t c, const std::string& t) { ui.text((size_.x - ui.textWidth(size, t)) / 2, y, size, c, t); };
    const auto cover = [&](float a) { if (a > 0) ui.rect(0, 0, size_.x, size_.y, rgba(0x000000, std::min(1.f, a))); };
    const Launch& l = v.launch; const Trip& t = v.trip;
    const bool lost = l.end == Launch::End::Lost;
    const auto pageText = [&]() -> std::string {
        if (!v.out) return kPages[v.page].text;
        if (v.page) return kFarewell[v.page];
        return "Mars, the year " + std::to_string(yearOf(sim_)) + ". " + std::to_string(sim_.peopleOf(me_)) + (sim_.breathable() ? " people live here under an open sky." : " people call it home.");
    };
    const char* const skips[] = {v.out ? "Back to the city" : "Skip the story", "Skip the launch", "Skip the trip"};
    if (v.part == VoyagePart::Story) {
        const float bar = 2 * pad + 34 * s, size = 23 * s, room = std::min(size_.x - 4 * pad, 700 * s);
        cover(std::max(1 - v.age / 0.7f, (v.age - kPage + 0.5f) / 0.5f));
        ui.rect(0, 0, size_.x, bar, rgba(0x000000));
        std::vector<std::string> lines{""}; // as wide as fits
        const std::string text = pageText();
        for (const char* p = text.c_str(); *p;) {
            std::string word; while (*p && *p != ' ') word += *p++;
            while (*p == ' ') p++;
            if (!lines.back().empty() && ui.textWidth(size, lines.back() + " " + word) > room) lines.emplace_back();
            lines.back() += (lines.back().empty() ? "" : " ") + word;
        }
        const float foot = 74 * s + 32 * s * float(lines.size());
        for (int i = 0; i < 40; i++) { // a soft shade instead of a strip: more of the picture stays in sight
            const float top = size_.y - foot * 1.25f, step = foot * 1.25f / 40, u = std::min(1.f, float(i + 1) / 16);
            ui.rect(0, top + float(i) * step, size_.x, step, rgba(0x000000, 0.74f * u * u * (3 - 2 * u)));
        }
        const float a = std::clamp((v.age - 0.3f) / 0.7f, 0.f, 1.f);
        for (size_t i = 0; i < lines.size(); i++) centred(size_.y - foot + (18 + 32 * float(i)) * s, size, rgba(0xf6ece4, a), lines[i]);
        for (int i = 0; i <= kLast; i++) ui.rect(size_.x / 2 + (float(i) - float(kLast) / 2) * 22 * s - 8 * s, size_.y - 38 * s, 16 * s, 3 * s, i <= v.page ? kAccent : rgba(0xffffff, 0.25f));
        centred(size_.y - 26 * s, 13 * s, kDim, "Space or click: next");
    } else {
        // Instruments, at the same place as in the landing
        const float w = 500 * s, ph = 74 * s, x = (size_.x - w) / 2, y = size_.y - pad - ph;
        std::string hint, sub; uint32_t c = kText;
        const auto cell = [&](int i, const char* name, const std::string& value, uint32_t col) { const float cx = x + pad + float(i) * 122 * s; ui.text(cx, y + 12 * s, 13 * s, kDim, name); ui.text(cx, y + 31 * s, 22 * s, col, value); };
        const auto course = [&](float at, float edge, uint32_t col) { // where we are between the edges
            const float cx = x + pad + 244 * s, cw = 100 * s, m = cx + cw / 2;
            ui.text(cx, y + 12 * s, 13 * s, kDim, "Course");
            ui.rect(cx, y + 41 * s, cw, 4 * s, rgba(0xffffff, 0.18f)); ui.rect(m - cw / 2 * edge, y + 41 * s, cw * edge, 4 * s, rgba(0x7dffd0, 0.55f));
            ui.rect(m + std::clamp(at, -1.f, 1.f) * cw / 2 - 3 * s, y + 34 * s, 6 * s, 18 * s, col);
        };
        const float fx = x + pad + 366 * s, fw = 102 * s;
        const auto gauge = [&](const char* name, float left, uint32_t col) { ui.text(fx, y + 12 * s, 13 * s, kDim, name); ui.rect(fx, y + 37 * s, fw, 12 * s, rgba(0xffffff, 0.14f)); ui.rect(fx, y + 37 * s, fw * std::clamp(left, 0.f, 1.f), 12 * s, col); };
        if (v.out && l.end == Launch::End::Flying) if (const float d = std::abs(l.pos.y - kCloud) / std::max(60.f, l.speed); d < 0.9f) // through a cloud
            ui.rect(0, 0, size_.x, size_.y, rgba(0xdfe5ea, std::clamp(1.7f - d * 2.1f, 0.f, 1.f)));
        if (v.part == VoyagePart::Launch) {
            const bool up = l.part != Launch::Part::Ready && l.part != Launch::Part::Countdown, flying = l.end == Launch::End::Flying;
            glm::vec2 q;
            const glm::vec3 body = rocketAt() + leaning(l.lean) * v.along;
            if (up && flying && !v.paused && cam_.project(body, q)) { // the path ahead, from now to a few seconds on; never drawn thinner than the rocket
                const float half = std::clamp(31 * l.rules().wide, 54.f, 74.f) * s, len = 30 * s;
                glm::vec2 p = q, was[2]{};
                const auto dir = [&](float a) { return glm::vec2(std::sin(a), -std::cos(a)); };
                float a = l.path(l.time);
                p -= glm::vec2(std::cos(a), std::sin(a)) * (l.off * half);
                p -= dir(a) * (len * 2);
                const uint32_t edge = std::abs(l.off) > 0.6f ? kWarn : rgba(0x7dffd0, 0.75f);
                for (int i = -2; i < 9; i++) {
                    a = l.path(l.time + std::max(0, i) * 1.1f);
                    const glm::vec2 n(std::cos(a), std::sin(a)), e[2] = {p - n * half, p + n * half};
                    const float fade = std::clamp(1 - float(i) / 9, 0.f, 1.f);
                    if (i > -2) for (int k = 0; k < 2; k++) ui.line(was[k], e[k], 3 * s, (edge & 0xffffff) | (uint32_t(fade * 210) << 24));
                    if (i > 1) for (float m : {-1.f, 1.f}) ui.line(p + dir(a) * (9 * s), p + n * (m * 11 * s) - dir(a) * (2 * s), 3 * s, (edge & 0xffffff) | (uint32_t(fade * 160) << 24)); // arrows along the middle
                    was[0] = e[0]; was[1] = e[1]; p += dir(a) * len;
                }
            }
            ui.panel(x, y, w, ph, s, 0.90f, rgba(0xe08a50, 0.55f));
            cell(0, "Height", l.pos.y < 1000 ? num(l.pos.y) + " m" : one(l.pos.y / 1000) + " km", kText);
            cell(1, "Speed", l.speed < 1000 ? num(l.speed) + " m/s" : one(l.speed / 1000) + " km/s", kText);
            course(l.off, 0.6f, std::abs(l.off) > 0.6f ? kWarn : kAccent);
            gauge(l.part == Launch::Part::Second ? "Stage 2 fuel" : "Stage 1 fuel", l.fuel, l.fuel < 0.15f ? kWarn : kAccent);
            if (l.part == Launch::Part::Ready) hint = "Press Space to start the engines", c = kAccent;
            else if (l.part == Launch::Part::Countdown) ui.panel(size_.x * 0.70f, size_.y * 0.24f, 96 * s, 104 * s, s, 0.90f), ui.text(size_.x * 0.70f + 48 * s - ui.textWidth(74 * s, num(std::max(1.f, std::ceil(l.count)))) / 2, size_.y * 0.24f + 8 * s, 74 * s, kText, num(std::max(1.f, std::ceil(l.count)))), hint = "Get ready: A and D turn the rocket";
            else if (l.end == Launch::End::Space) hint = "You are in space", c = kAccent;
            else if (l.part == Launch::Part::Drop) hint = "The first stage is empty. Press Space to drop it", c = kWarn;
            else if (l.off > 0.35f) hint = "Too far right: turn left with A", c = l.off > 0.6f ? kBad : kWarn;
            else if (l.off < -0.35f) hint = "Too far left: turn right with D", c = l.off < -0.6f ? kBad : kWarn;
            else if (l.time < 7) hint = "Follow the green path as it bends. A and D turn the rocket";
            else if (l.part == Launch::Part::Second && v.dropped < 4) hint = "Second stage burning. Stay on the path", c = kAccent;
            else { const float d = l.path(l.time + 0.8f) - l.lean; hint = d > 0.10f ? "Turn right with D" : d < -0.10f ? "Turn left with A" : "Good. Stay on the green path"; if (std::abs(d) <= 0.10f) c = kAccent; }
        } else {
            const bool ours = v.age > kSwing;
            glm::vec2 q;
            const glm::vec3 ahead = cam_.eye + glm::vec3(0, 0.10f, -1) * 1000.f;
            if (ours && !t.there() && !v.paused && cam_.project(ahead, q)) {
                const float rad = std::tan(t.rules().ring * 0.30f) / std::tan(Camera::kFov / 2) * size_.y / 2;
                const uint32_t col = t.onCourse() ? kAccent : kWarn;
                for (int i = 0; i < 48; i++) { const float a = float(i) / 48 * glm::two_pi<float>(), b = a + glm::two_pi<float>() / 48; if (i % 12 != 11) ui.line(q + glm::vec2(std::cos(a), std::sin(a)) * rad, q + glm::vec2(std::cos(b), std::sin(b)) * rad, 3 * s, col); }
                const float side = -t.off * 0.30f; glm::vec2 m;
                if (cam_.project(cam_.eye + glm::vec3(std::sin(side), 0.10f, -std::cos(side)) * 1000.f, m)) for (int i = 0; i < 4; i++) { const float a = float(i) * glm::half_pi<float>(); const glm::vec2 d(std::cos(a), std::sin(a)); ui.line(m + d * (5 * s), m + d * (13 * s), 2.5f * s, kText); }
            }
            ui.panel(x, y, w, ph, s, 0.90f, rgba(0xe08a50, 0.55f));
            cell(0, "Day", num(std::floor(t.days())), kText);
            cell(1, "Planned", num(t.rules().days) + " days", kText);
            course(t.off, t.rules().ring, t.onCourse() ? kAccent : kWarn);
            gauge("Way to Mars", t.way, kAccent);
            if (!ours) hint = "Goodbye, Earth";
            else if (t.there()) { const int late = int(std::lround(t.days() - t.rules().days)); hint = late > 1 ? "Mars! " + std::to_string(late) + " days later than planned" : "Mars! Right on time"; c = kAccent; }
            else if (!t.onCourse()) hint = t.off > 0 ? "Off course: steer left with A" : "Off course: steer right with D", c = kWarn;
            else hint = "Keep Mars in the ring with A and D";
        }
        if (!hint.empty() && !v.paused && !lost) {
            const float tw = ui.textWidth(18 * s, hint) + 2 * pad;
            ui.panel((size_.x - tw) / 2, y - 48 * s, tw, 38 * s, s, 0.90f); ui.text((size_.x - tw) / 2 + pad, y - 40 * s, 18 * s, c, hint);
        }
        const std::string head = v.part == VoyagePart::Launch ? v.out ? "Fly the ship into space" : "Fly the rocket into space" : "Steer the ship to Mars";
        ui.panel(pad, pad, ui.textWidth(17 * s, head) + 2 * pad, 38 * s, s, 0.90f, kAccent, true); ui.text(pad * 2, pad + 8 * s, 17 * s, kText, head);
        cover(1 - v.age / 0.7f);
        cover(v.part == VoyagePart::Launch ? (l.end == Launch::End::Space ? (v.after - kAfter) / kFade : 0.f) : (v.after - 1.6f) / kFade);
    }
    if (!v.paused && !lost) {
        if (v.part == VoyagePart::Story) buttons_.push_back({{0, 0, size_.x, size_.y}, VoyagePage}); // a click anywhere; the later buttons win
        const float y = pad;
        for (int i = 0; i < 2; i++) { const glm::vec4 b{size_.x - pad - (i ? 130.f : 276.f) * s, y, (i ? 130.f : 138.f) * s, 34 * s}; ui.panel(b.x, b.y, b.z, b.w, s, 0.90f); menuButton(ui, {b.x, b.y, b.z, b.w}, i ? "Menu (Esc)" : skips[int(v.part)], i ? int(LandingPause) : int(VoyageSkip), false, 14.5f * s); }
    }
    if (!v.paused && (!lost || v.after < kPanelAfter)) return;
    ui.rect(0, 0, size_.x, size_.y, rgba(0x080504, 0.45f));
    buttons_.clear();
    const float bw = 420 * s, bh = 308 * s, bx = (size_.x - bw) / 2, by = (size_.y - bh) / 2, in = 24 * s;
    ui.panel(bx, by, bw, bh, s, 0.97f, lost ? rgba(0xff6a55) : rgba(0xe08a50));
    ui.text(bx + in, by + 18 * s, 28 * s, kText, lost ? v.out ? "Off the path" : "That went wrong" : "Paused");
    ui.text(bx + in, by + 56 * s, 15 * s, kDim, lost ? v.out ? "The ship lands on its pad again by itself. All are well" : "The rocket strayed too far from its path. Nobody was hurt" : !v.out ? "The match has not begun yet" : net_ ? "The others play on meanwhile" : "Your city waits for you");
    const struct { const char* t; int a; } rows[4] = {{lost ? "Try again" : "Go on", lost ? LandingRetry : LandingGo}, {skips[int(v.part)], VoyageSkip}, {v.out ? "Back to the city" : "Skip everything, start on Mars", LandingSkip}, {"Main menu", ToMain}};
    for (int i = 0, n = 0; i < 4; i++) if (!v.out || v.part == VoyagePart::Launch || i != 1) menuButton(ui, {bx + in, by + (90 + float(n++) * 50) * s, bw - 2 * in, 42 * s}, rows[i].t, rows[i].a, i == 0, 17 * s);
}
} // namespace rf

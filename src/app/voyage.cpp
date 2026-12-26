// Before the landing: the story of why, the launch from Earth and the way across.
// The match waits all the while. How the rocket flies is in client/voyage.h; this file shows it.
#include "app/game.h"
#include <algorithm>
#include <cmath>
#include <glm/gtc/constants.hpp>

namespace rf {
static const uint32_t kPanel = rgba(0x120d0b, 0.82f), kSolid = rgba(0x120d0b, 0.94f), kText = rgba(0xf6ece4), kDim = rgba(0xcdb9ab), kAccent = rgba(0x7dffd0), kWarn = rgba(0xffc861), kBad = rgba(0xff8a70);
constexpr float kPage = 8.5f, kSwing = 4.5f, kAfter = 2.6f, kFade = 0.7f, kPanelAfter = 1.4f, kStage = 36, kFrozen = 2000;
struct Page { Backdrop::Kind where; const char* text; };
static const Page kPages[] = {
    {Backdrop::Space, "Earth, the year 2091. Eleven billion people share one planet."},
    {Backdrop::City, "The cities grew until there was no room left to grow."},
    {Backdrop::Dry, "Wells ran dry and mines ran empty. Almost everything was used up."},
    {Backdrop::Pad, "With what was left, people from every country built one rocket."},
    {Backdrop::Pad, "Four of them go first. If they can make a home on Mars, others will follow."}};
constexpr int kLast = int(std::size(kPages)) - 1;
static float ease(float x) { x = std::clamp(x, 0.f, 1.f); return x * x * (3 - 2 * x); }
static glm::vec4 packed(const glm::quat& q) { return {q.x, q.y, q.z, q.w}; }

void Game::startVoyage(int part) {
    if (sim_.buildings().empty()) return; // nowhere to land
    flight_.reset();
    voyage_ = std::make_unique<Voyage>(Voyage{VoyagePart(part), 0, Launch(voyageRules_.launch, u64(rnd() * 1e6f) + 1), Trip(voyageRules_.trip)});
    screen_ = Screen::Landing; behind_.clear(); keys_.clear();
    puffs_.clear(); bits_.clear(); burst_.age = 99; cam_.shake = {};
    filmVoyage(0);
}
void Game::nextPart() {
    if (!voyage_) return;
    const int next = int(voyage_->part) + 1;
    if (next <= int(VoyagePart::Trip)) { startVoyage(next); return; }
    voyage_.reset();
    settings.beginning = 1; keepSettings(); // from Earth only once; the landing is still to come
    startLanding();
    if (flight_) flight_->fadeIn = 1;
}
void Game::nextPage() {
    Voyage& v = *voyage_;
    hear(Sound::Click, 0.4f);
    if (v.page >= kLast) nextPart();
    else { v.page++; v.age = 0; filmVoyage(0); }
}
void Game::pressVoyage(int a) {
    if (!voyage_) return;
    if (a == LandingPause) voyage_->paused = true;
    if (a == LandingGo) voyage_->paused = false;
    if (a == LandingSkip) finishLanding(false);
    if (a == LandingRetry) startVoyage(int(voyage_->part));
    if (a == VoyagePage && voyage_->part == VoyagePart::Story) nextPage();
    if (a == VoyageSkip) nextPart();
}
bool Game::voyageKey(SDL_Scancode k) { // true: used
    Voyage& v = *voyage_;
    const bool lost = v.launch.end == Launch::End::Lost;
    if (k == SDL_SCANCODE_ESCAPE) { if (!lost) v.paused = !v.paused, hear(Sound::Click, 0.5f); return true; }
    if (v.paused) { if (k == SDL_SCANCODE_RETURN) { press(LandingGo); return true; } return false; }
    if (lost) { if (k == SDL_SCANCODE_RETURN && v.after > kPanelAfter) press(LandingRetry); return k == SDL_SCANCODE_RETURN; }
    if (v.part == VoyagePart::Story && (k == SDL_SCANCODE_SPACE || k == SDL_SCANCODE_RETURN || k == SDL_SCANCODE_RIGHT)) { nextPage(); return true; }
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
        if (v.age > kPage) { if (v.page >= kLast) { nextPart(); return; } v.page++; v.age = 0; }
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
            if (l.end == Launch::End::Lost) {
                const glm::vec3 p = rocketAt() + glm::vec3(std::sin(l.lean), std::cos(l.lean), 0) * (l.part == Launch::Part::Second ? 48.f : 28.f);
                hear(Sound::Impact, 0.9f); burst_ = {p, 0};
                for (int i = 0; i < 40; i++) { const float a = rnd() * glm::two_pi<float>(), u = 8 + 20 * rnd(); bits_.push_back({p, {std::cos(a) * u, 10 + 22 * rnd(), std::sin(a) * u}, {0, std::sin(a), 0, std::cos(a)}, 0, 1.4f + 2.6f * rnd()}); }
                for (int i = 0; i < 90; i++) { const float a = rnd() * glm::two_pi<float>(), b = rnd() * 2 - 1; puff(p + glm::vec3(std::cos(a), b, std::sin(a)) * (6 * rnd()), glm::vec3(std::cos(a), b, std::sin(a)) * (4 + 12 * rnd()), 2.5f + 3 * rnd(), 5 + 6 * rnd(), 0.6f, -1e5f); }
            }
        } else v.after += dt;
        v.dropped += dt;
        // Smoke: along the ground at first, then a trail that stays behind
        const glm::vec3 at = rocketAt(), axis(std::sin(l.lean), std::cos(l.lean), 0);
        const float thin = std::exp(-l.pos.y / 14000);
        if (l.engine > 0.05f && thin > 0.03f && l.end == Launch::End::Flying) {
            v.smokeDebt += dt * 260 * l.engine * std::max(0.35f, thin);
            const glm::vec3 out = at + axis * (l.part == Launch::Part::Second ? kStage : 0.f);
            const float fall = l.pos.y > kFrozen ? l.speed : 0.f;
            for (; v.smokeDebt > 1; v.smokeDebt -= 1) {
                const float a = rnd() * glm::two_pi<float>();
                const glm::vec3 d(std::cos(a), 0, std::sin(a));
                if (out.y < 70 && rnd() < 0.75f) puff(glm::vec3(out.x, 1.5f, 0) + d * (6 + 6 * rnd()), d * (26 + 24 * rnd()) + glm::vec3(0, 2 + 6 * rnd(), 0), 5 + 6 * rnd(), 3 + 4 * rnd(), 0.55f, -3);
                else puff(out - axis * (12 + 18 * rnd()) + d * (2.f * rnd()), -axis * std::min(320.f, 20 + fall * 0.4f) + d * (3 + 5 * rnd()), fall > 0 ? 1.2f + rnd() : 4 + 5 * rnd(), 2.2f + 2 * rnd(), 0.5f * std::sqrt(thin), -1e5f);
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
    return {l.pos.y > kFrozen ? voyage_->crossed : l.pos.x, 3 + std::min(l.pos.y, kFrozen), 0};
}
void Game::filmVoyage(float dt) {
    Voyage& v = *voyage_;
    glm::vec3 eye(0), at(0, 0, -1);
    const float t = v.age, k = t / kPage;
    if (v.part == VoyagePart::Story) switch (v.page) {
        case 0: eye = {0, 0, 0}; at = {0, 0, -10}; break;
        case 1: eye = {0.5f, 88 + 5 * k, 74 - 30 * k}; at = eye + glm::vec3(0.02f, -0.30f, -1) * 100.f; break;
        case 2: eye = {9 - 7 * k, 2.6f, 27 - 3 * k}; at = {-6, 4.6f, -20}; break;
        case 3: eye = {88 - 14 * k, 9 + 7 * k, 122 - 8 * k}; at = {-2, 31, 0}; break;
        default: eye = {4.2f - 1.2f * k, 2.0f, 76 - 1.35f * t}; at = {-0.6f, 6.0f + 5 * k, 30}; break;
    } else if (v.part == VoyagePart::Launch) {
        const Launch& l = v.launch;
        const bool two = l.part == Launch::Part::Second;
        const float wantAlong = two ? 47.f : 30.f, wantDist = two ? 84.f : 100 + 26 * ease(l.time / 6);
        const float e = dt > 0 ? 1 - std::exp(-dt * 2) : v.dist > 0 ? 0.f : 1.f;
        v.along += (wantAlong - v.along) * e; v.dist += (wantDist - v.dist) * e;
        const float high = ease(l.pos.y / 40000), yaw = 0.30f, up = glm::mix(-0.10f, 0.20f, std::max(high, 0.35f * ease(l.pos.y / 600)));
        at = rocketAt() + glm::vec3(std::sin(l.lean), std::cos(l.lean), 0) * v.along - glm::vec3(0, 5, 0);
        eye = at + glm::vec3(std::sin(yaw) * std::cos(up), std::sin(up), std::cos(yaw) * std::cos(up)) * v.dist;
        eye.y = std::max(eye.y, 5.f);
        const float rumble = l.engine * 0.28f * std::exp(-l.pos.y / 9000) + 0.05f * l.engine;
        const glm::vec3 shake = cam_.shake * 3.f + glm::vec3(std::sin(time_ * 47), std::sin(time_ * 61), 0) * rumble;
        eye += shake; at += shake;
    } else {
        const float a = glm::pi<float>() * (1 - ease(t / kSwing));
        const auto turn = [&](glm::vec3 p) { return glm::vec3(p.x * std::cos(a) + p.z * std::sin(a), p.y, -p.x * std::sin(a) + p.z * std::cos(a)); };
        eye = turn({0, 17, 78}); at = turn({0, 6, 0});
    }
    cam_.film(eye, at, size_);
}

void Game::drawVoyage(Renderer& r) {
    const auto model = [&](const char* n) { const int m = r.model(n); if (m < 0) fatal(std::string("Missing model ") + n); return m; };
    static const int one = model("stage_one"), two = model("stage_two"), wings = model("wings"), tower = model("tower"), flame = model("flame"), pump = model("derrick"), tree = model("dead_tree"), block[3] = {model("block_a"), model("block_b"), model("block_c")};
    const Voyage& v = *voyage_;
    const float t = v.age;
    const glm::vec4 still(0, 0, 0, 1);
    const auto turned = [](float a) { return packed(glm::angleAxis(a, glm::vec3(0, 1, 0))); };
    const auto put = [&](int m, glm::vec3 p, glm::vec4 q, float scale = 1, bool lit = true) { r.models.push_back({m, p, q, kTeam[0], scale, 1e5f, lit, true}); };
    Atmosphere air; Backdrop& b = r.back;
    air.glow = 0; air.storm = 0; air.lamps = 0; air.stars = 0; air.exposure = 1;
    const auto day = [&](glm::vec3 dir, glm::vec3 sun, float ambient, glm::vec3 low, glm::vec3 high, float haze) { air.sunDir = glm::normalize(dir); air.sun = sun; air.ambient = glm::vec3(ambient); air.low = low; air.high = high; air.haze = haze; };
    b.height = cam_.eye.y / 1000;
    if (v.part == VoyagePart::Story && v.page == 0) {
        b.kind = Backdrop::Space; b.spin = 0.4f + t * 0.012f;
        b.ball[0] = {{0.75f, 0.12f, -3.5f + 0.045f * t}, 0};
        day({-0.80f, 0.30f, 0.22f}, glm::vec3(1, 0.97f, 0.92f) * 4.6f, 0.1f, {0, 0, 0}, {0, 0, 0}, 0);
    } else if (v.part == VoyagePart::Story && v.page == 1) {
        b.kind = Backdrop::City; b.smog = 0.42f;
        day({0.42f, 0.17f, -0.90f}, glm::vec3(1, 0.55f, 0.27f) * 3.4f, 0.55f, {0.60f, 0.36f, 0.22f}, {0.26f, 0.23f, 0.25f}, 0.0030f);
        for (int z = 3; z >= -20; z--) for (int x = -11; x <= 10; x++) {
            const u32 h = u32(x * 73856093) ^ u32(z * 19349663) ^ 0x5bd1e995u, q = (h * 2654435761u) >> 7;
            const glm::vec3 p((float(x) + 0.5f) * 40, 0, (float(z) + 0.5f) * 40);
            if (cam_.visible(p + glm::vec3(0, 45, 0), 75)) put(block[q % 3], p, turned(float((q >> 4) % 4) * glm::half_pi<float>()), 0.82f + 0.03f * float((q >> 7) % 12));
        }
    } else if (v.part == VoyagePart::Story && v.page == 2) {
        b.kind = Backdrop::Dry; b.smog = 0.30f;
        day({-0.55f, 0.36f, -0.55f}, glm::vec3(1, 0.78f, 0.52f) * 4.6f, 0.75f, {0.72f, 0.56f, 0.38f}, {0.35f, 0.36f, 0.36f}, 0.0016f);
        static const glm::vec4 pumps[] = {{-13, -14, 0.5f, 1.1f}, {17, -38, 2.6f, 1.1f}, {-34, -62, 0.9f, 1.1f}, {44, -95, 3.6f, 1.1f}, {-8, -118, 1.4f, 1.1f}, {-70, -140, 0.2f, 1.1f}}, trees[] = {{8.5f, 5, 0, 1.0f}, {-24, -8, 2, 1.2f}, {24, -14, 4, 1.1f}, {2, -52, 1, 1.3f}, {-52, -40, 3, 1.2f}, {60, -60, 5, 1.4f}, {33, -120, 2, 1.4f}};
        for (const auto& p : pumps) put(pump, {p.x, 0, p.y}, turned(p.z), p.w);
        for (const auto& p : trees) put(tree, {p.x, 0, p.y}, turned(p.z), p.w);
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
        b.kind = Backdrop::Pad; b.smog = 0.13f;
        const float h = l.pos.y > kFrozen ? l.pos.y - kFrozen : 0;
        b.height += h / 1000; b.base = l.pos.y > 600 ? rocketAt().y : 0;
        b.shift = {l.pos.y > kFrozen ? l.pos.x - v.crossed : 0.f, 0};
        const float thin = std::exp(-b.height / 9);
        if (dusk) day({-0.62f, 0.085f, -0.75f}, glm::vec3(1, 0.42f, 0.20f) * 2.2f, 0.34f, glm::vec3(0.34f, 0.24f, 0.22f), {0.09f, 0.11f, 0.18f}, 0.0004f);
        else day({-0.62f, 0.40f, 0.62f}, glm::vec3(1, 0.86f, 0.70f) * 4.6f, glm::mix(0.28f, 0.85f, thin), glm::vec3(0.55f, 0.62f, 0.72f) * thin, glm::vec3(0.20f, 0.33f, 0.58f) * thin, 0.0003f * thin);
        const glm::quat lean = glm::angleAxis(-l.lean, glm::vec3(0, 0, 1));
        const glm::vec3 at = rocketAt(), axis = lean * glm::vec3(0, 1, 0);
        if (l.pos.y < kFrozen) put(tower, {0, 0, 0}, still);
        if (dusk || l.engine > 0) air.lamps = 1;
        if (dusk) for (float x : {-20.f, 20.f}) for (float z : {-18.f, 18.f}) r.lamps.push_back({{x, z, 34, 0}, {glm::vec3(3.2f, 2.9f, 2.4f), 0}});
        const bool second = l.part == Launch::Part::Second, there = l.end != Launch::End::Lost;
        if (there) {
            if (!second) put(one, at, packed(lean));
            put(two, at + axis * kStage, packed(lean));
        }
        if (second && v.dropped < 9) { // the empty stage falls behind, tumbling
            const float d = v.dropped;
            const glm::quat q = glm::angleAxis(-v.dropAxis + d * d * 0.05f, glm::vec3(0, 0, 1));
            const glm::vec3 a0(std::sin(v.dropAxis), std::cos(v.dropAxis), 0);
            put(one, at - a0 * (9 * d + 16 * d * d) - glm::vec3(0, 3 * d * d, 0), packed(q), 1, false);
        }
        if (l.engine > 0.03f && there) {
            const float beat = 0.92f + 0.10f * std::sin(time_ * 90) + 0.06f * std::sin(time_ * 131), wide = 1 + 0.7f * (1 - thin);
            if (second) put(flame, at + axis * (kStage + 0.6f), packed(lean), 3.4f * l.engine * beat * wide);
            else { put(flame, at + axis * 1.f, packed(lean), 6.6f * l.engine * beat * wide); for (int i = 0; i < 6; i++) { const float a = float(i) * glm::two_pi<float>() / 6; put(flame, at + lean * glm::vec3(std::cos(a) * 2.8f, 0.6f, std::sin(a) * 2.8f), packed(lean), 3.3f * l.engine * beat); } }
            const float low = std::exp(-l.pos.y / 120);
            b.fire = 0.45f * l.engine * std::exp(-l.pos.y / 260);
            r.lamps.push_back({{at.x, 0, 60, 0}, {glm::vec3(9, 4.6f, 1.6f) * l.engine * low, 0}});
        }
        if (!flying && v.page == 4) for (int i = 0; i < 4; i++) { // the first four, on their way
            const float x = (i & 1 ? 1.25f : -1.25f) + 0.25f * std::sin(float(i) * 2.1f), z = 66 - float(i / 2) * 3.4f - float(i & 1) * 0.8f - 1.35f * t;
            r.people.push_back({{x, 0.05f, z}, turned(glm::half_pi<float>()), kTeam[i], 10 + std::fmod(t * 5.2f + float(i) * 1.7f, glm::two_pi<float>())});
        }
    }
    if (burst_.age < 1.6f) b.fire = std::max(b.fire, 1.8f * (1 - burst_.age / 1.6f));
    r.air = air;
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
    static const char* const skips[] = {"Skip the story", "Skip the launch", "Skip the trip"};
    if (v.part == VoyagePart::Story) {
        const float bar = 2 * pad + 34 * s, size = 23 * s, room = std::min(size_.x - 4 * pad, 700 * s);
        cover(std::max(1 - v.age / 0.7f, (v.age - kPage + 0.5f) / 0.5f));
        ui.rect(0, 0, size_.x, bar, rgba(0x000000));
        std::vector<std::string> lines{""}; // as wide as fits
        for (const char* p = kPages[v.page].text; *p;) {
            std::string word; while (*p && *p != ' ') word += *p++;
            while (*p == ' ') p++;
            if (!lines.back().empty() && ui.textWidth(size, lines.back() + " " + word) > room) lines.emplace_back();
            lines.back() += (lines.back().empty() ? "" : " ") + word;
        }
        const float foot = 74 * s + 32 * s * float(lines.size());
        ui.rect(0, size_.y - foot, size_.x, foot, rgba(0x000000, 0.80f));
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
        if (v.part == VoyagePart::Launch) {
            const bool up = l.part != Launch::Part::Ready && l.part != Launch::Part::Countdown, flying = l.end == Launch::End::Flying;
            glm::vec2 q;
            const glm::vec3 body = rocketAt() + glm::vec3(std::sin(l.lean), std::cos(l.lean), 0) * v.along;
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
            ui.rect(x, y, w, ph, kPanel); ui.rect(x, y, w, 2 * s, rgba(0xe08a50, 0.55f));
            cell(0, "Height", l.pos.y < 1000 ? num(l.pos.y) + " m" : one(l.pos.y / 1000) + " km", kText);
            cell(1, "Speed", l.speed < 1000 ? num(l.speed) + " m/s" : one(l.speed / 1000) + " km/s", kText);
            course(l.off, 0.6f, std::abs(l.off) > 0.6f ? kWarn : kAccent);
            gauge(l.part == Launch::Part::Second ? "Stage 2 fuel" : "Stage 1 fuel", l.fuel, l.fuel < 0.15f ? kWarn : kAccent);
            if (l.part == Launch::Part::Ready) hint = "Press Space to start the engines", c = kAccent;
            else if (l.part == Launch::Part::Countdown) ui.rect(size_.x * 0.70f, size_.y * 0.24f, 96 * s, 104 * s, kPanel), ui.text(size_.x * 0.70f + 48 * s - ui.textWidth(74 * s, num(std::max(1.f, std::ceil(l.count)))) / 2, size_.y * 0.24f + 8 * s, 74 * s, kText, num(std::max(1.f, std::ceil(l.count)))), hint = "Get ready: A and D turn the rocket";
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
            ui.rect(x, y, w, ph, kPanel); ui.rect(x, y, w, 2 * s, rgba(0xe08a50, 0.55f));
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
            ui.rect((size_.x - tw) / 2, y - 48 * s, tw, 38 * s, kPanel); ui.text((size_.x - tw) / 2 + pad, y - 40 * s, 18 * s, c, hint);
        }
        const std::string head = v.part == VoyagePart::Launch ? "Fly the rocket into space" : "Steer the ship to Mars";
        ui.rect(pad, pad, ui.textWidth(17 * s, head) + 2 * pad, 38 * s, kPanel); ui.rect(pad, pad, 3 * s, 38 * s, kAccent); ui.text(pad * 2, pad + 8 * s, 17 * s, kText, head);
        cover(1 - v.age / 0.7f);
        cover(v.part == VoyagePart::Launch ? (l.end == Launch::End::Space ? (v.after - kAfter) / kFade : 0.f) : (v.after - 1.6f) / kFade);
    }
    if (!v.paused && !lost) {
        if (v.part == VoyagePart::Story) buttons_.push_back({{0, 0, size_.x, size_.y}, VoyagePage}); // a click anywhere; the later buttons win
        const float y = pad;
        for (int i = 0; i < 2; i++) { const glm::vec4 b{size_.x - pad - (i ? 130.f : 276.f) * s, y, (i ? 130.f : 138.f) * s, 34 * s}; ui.rect(b.x, b.y, b.z, b.w, kPanel); menuButton(ui, {b.x, b.y, b.z, b.w}, i ? "Menu (Esc)" : skips[int(v.part)], i ? int(LandingPause) : int(VoyageSkip), false, 14.5f * s); }
    }
    if (!v.paused && (!lost || v.after < kPanelAfter)) return;
    ui.rect(0, 0, size_.x, size_.y, rgba(0x080504, 0.45f));
    buttons_.clear();
    const float bw = 420 * s, bh = 308 * s, bx = (size_.x - bw) / 2, by = (size_.y - bh) / 2, in = 24 * s;
    ui.rect(bx, by, bw, bh, kSolid); ui.rect(bx, by, bw, 3 * s, lost ? rgba(0xff6a55) : rgba(0xe08a50));
    ui.text(bx + in, by + 18 * s, 28 * s, kText, lost ? "That went wrong" : "Paused");
    ui.text(bx + in, by + 56 * s, 15 * s, kDim, lost ? "The rocket strayed too far from its path. Nobody was hurt" : "The match has not begun yet");
    const struct { const char* t; int a; } rows[4] = {{lost ? "Try again" : "Go on", lost ? LandingRetry : LandingGo}, {skips[int(v.part)], VoyageSkip}, {"Skip everything, start on Mars", LandingSkip}, {"Main menu", ToMain}};
    for (int i = 0; i < 4; i++) menuButton(ui, {bx + in, by + (90 + float(i) * 50) * s, bw - 2 * in, 42 * s}, rows[i].t, rows[i].a, i == 0, 17 * s);
}
} // namespace rf

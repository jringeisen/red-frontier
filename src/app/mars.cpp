// What the ages change in the look of a colony, meteors, and the first steps for new players.
#include "app/game.h"
#include <algorithm>
#include <cmath>
#include <glm/gtc/constants.hpp>

namespace rf {
static const uint32_t kPanel = rgba(0x120d0b, 0.86f), kText = rgba(0xf6ece4), kDim = rgba(0xcdb9ab), kAccent = rgba(0x7dffd0), kWarn = rgba(0xffc861);
static float half(const Sim& s, const Building& b) { return float(s.typeOf(b).size) * kCellSize / kMetre / 2; }
static glm::vec2 squareAt(i32 i) { return (glm::vec2(i % Sim::kFog, i / Sim::kFog) + 0.5f) * kTile; }
static glm::vec4 yaw(float a) { return {0, std::sin(a / 2), 0, std::cos(a / 2)}; }

// ---- what is done to the ground --------------------------------------------------------
void Game::paint(int what, glm::vec2 a, glm::vec2 b, glm::vec2 h, bool round, float k) {
    constexpr int n = int(Renderer::kTownSide);
    const float reach = std::max(h.x, h.y) + 2, len = glm::length(b - a);
    const glm::vec2 d = len > 0.01f ? (b - a) / len : glm::vec2(1, 0), mid = (a + b) * 0.5f, lo = glm::min(a, b) - reach, hi = glm::max(a, b) + reach;
    for (int y = std::max(0, int(lo.y)); y <= std::min(n - 1, int(hi.y)); y++) for (int x = std::max(0, int(lo.x)); x <= std::min(n - 1, int(hi.x)); x++) {
        const glm::vec2 v = glm::vec2(x, y) - mid, q(std::abs(glm::dot(v, d)) - len / 2, std::abs(v.x * -d.y + v.y * d.x));
        const float in = round ? 1.4f * (1 - glm::length(q) / h.x) : (1 - std::max(q.x - h.x, q.y - h.y) - 0.5f); // 0.5 at the edge of a yard; a crater is darkest in the middle
        uint8_t& t = town_[(size_t(y) * n + size_t(x)) * 4 + size_t(what)];
        t = std::max(t, uint8_t(std::clamp(in, 0.f, 1.f) * k * 255));
    }
}
float Game::greenShare() const {
    return std::sqrt(float(sim_.air()) / 1000); // the first changes count for more than the last
}

// The roads as this player knows them; and a number that changes with everything plants must give way to.
void Game::seeRoads() {
    u64 h = 11;
    const auto mix = [&](u64 v) { h = (h ^ v) * 0x100000001b3ull; };
    const auto seen = [&](size_t i) { return sim_.roads()[i] && sim_.explored(me_, toSim(squareAt(i32(i)))); };
    if (city_.open()) {
        for (const Building& b : shown_) mix(u64(b.id) << 32 | u64(b.pipeTo) << 1 | u64(b.done || b.hurt));
        for (const Deposit& d : sim_.deposits()) mix(d.amount > 0);
        mix(fleetsFor_);
    }
    for (size_t i = 0; i < sim_.roads().size(); i++) if (seen(i)) mix(u64(i) << 8 | sim_.roads()[i]);
    if (h == roadsFor_) return;
    roadsFor_ = h;
    roads_.clear();
    for (size_t i = 0; i < sim_.roads().size(); i++) if (seen(i)) {
        const int n = Sim::kFog, x = int(i) % n, y = int(i) / n;
        const auto road = [&](int u, int v) { return u >= 0 && v >= 0 && u < n && v < n && seen(size_t(v * n + u)); };
        roads_.push_back({i32(i), (road(x + 1, y) ? East : 0) | (road(x, y + 1) ? South : 0) | (road(x - 1, y) ? West : 0) | (road(x, y - 1) ? North : 0), u8(sim_.roads()[i] - 1)});
    }
}
std::vector<glm::vec4> Game::plantFree() const {
    std::vector<glm::vec4> out;
    const auto keep = [&](glm::vec2 c, float h) { out.push_back({c.x - h, c.y - h, c.x + h, c.y + h}); };
    const auto along = [&](glm::vec2 a, glm::vec2 e, float h) { const int n = int(glm::length(e - a) / 3) + 1; for (int i = 0; i <= n; i++) keep(glm::mix(a, e, float(i) / float(n)), h); };
    for (const Building& b : shown_) {
        keep(toMetres(b.pos), half(sim_, b) + (city_.open() ? 2.8f : 1.5f));
        if (!city_.open()) if (const Building* o = shown(b.pipeTo)) along(toMetres(b.pos), toMetres(o->pos), 1.6f);
    }
    for (const RoadTile& t : roads_) keep(squareAt(t.square), kPavementHalf + 0.5f);
    for (const Fleet& f : fleets_) if (f.jetty.length > 0) along(f.jetty.from, f.jetty.at(f.jetty.length), 2.6f);
    for (const Deposit& d : sim_.deposits()) if (d.amount > 0) keep(toMetres(d.pos), 5);
    return out;
}

// Landing: buildings on bare ground. Outpost: trodden yards, and lamps along the pipes.
// Colony: paved ways and a mast. Yards turn green with the air, whatever the age.
void Game::drawTown(Renderer& r) {
    if (sim_.data().ages.empty()) return;
    static const int lamp = r.model("lamp_post"), mast = r.model("antenna"), street = r.model("street_lamp");
    if (lamp < 0 || mast < 0 || street < 0) fatal("Models of the ages missing");
    const bool city = city_.open();               // streets with pavements, and lamps to match
    u64 now = city ? 8 : 7;
    const int grown = int(greenShown_ * 12);
    for (const Building& b : shown_) {
        u8& age = townAge_[b.id];
        if (sim_.visible(me_, b.pos)) age = u8(sim_.colony(b.owner).age);
        now = (now ^ (u64(b.id) << 32 | u64(b.pipeTo) << 8 | u64(age) << 2 | u64(b.done || b.hurt))) * 0x100000001b3ull;
    }
    now = (now ^ u64(grown)) * 0x100000001b3ull;
    seeRoads();
    now = (now ^ roadsFor_) * 0x100000001b3ull;
    for (const glm::vec2& c : scorches_) now = (now ^ (u64(c.x * 16) << 32 | u64(c.y * 16))) * 0x100000001b3ull;
    if (now != townFor_) {
        townFor_ = now;
        posts_.clear(); roadLines_.clear();
        town_.assign(size_t(Renderer::kTownSide) * Renderer::kTownSide * 4, 0);
        const float rad = float(sim_.data().sky.meteorRadius) / kMetre;
        for (const glm::vec2& c : scorches_) paint(Burnt, c, c, glm::vec2(rad * 1.1f), true);
        const auto covered = [&](glm::vec2 q, float room) {
            for (const Building& b : shown_) { const glm::vec2 c = glm::abs(toMetres(b.pos) - q); const float h = half(sim_, b) + room; if (c.x < h && c.y < h) return true; }
            for (const Deposit& d : sim_.deposits()) if (d.amount > 0 && glm::length(toMetres(d.pos) - q) < 7) return true;
            return false;
        };
        for (const Building& b : shown_) {
            const int age = townAge_[b.id];
            if ((!age && !city) || (!b.done && !b.hurt)) continue;
            const glm::vec2 c = toMetres(b.pos);
            const float h = half(sim_, b);
            const bool paved = age >= 2 || city;
            paint(paved ? Paved : Trodden, c, c, glm::vec2(h + (paved ? 2.2f : 3.2f)), false);
            if (const Building* o = shown(b.pipeTo); o && !city) {
                const glm::vec2 e = toMetres(o->pos), d = glm::normalize(e - c), side(-d.y, d.x);
                const float len = glm::length(e - c);
                paint(paved ? Paved : Trodden, c, e, {0, paved ? 2.6f : 2.2f}, false);
                for (float at = h + 4; at < len - half(sim_, *o) - 2; at += 11) {
                    const glm::vec2 q = c + d * at + side * 1.9f;
                    if (!covered(q, 0.8f)) posts_.push_back({lamp, {q.x, ground_.height(q.x, q.y), q.y}, yaw(-std::atan2(d.y, d.x)), kTeam[b.owner % 4], 1, 800, true});
                }
            }
            if (b.type == 0 && paved && !city) { const glm::vec2 q = c + glm::vec2(h - 1.1f, -(h - 1.1f)); posts_.push_back({mast, {q.x, baseHeight(b) + 0.1f, q.y}, yaw(0.5f), kTeam[b.owner % 4], 1, 800, true}); }
            const BuildingType& t = sim_.typeOf(b);
            if (sim_.stage(SMoss) && (t.housing || t.foodMake || t.terraform)) {
                const float g = 0.15f + 0.85f * float(grown) / 12, reach = h + 3 + 11 * g;
                paint(Green, c, c, glm::vec2(reach), true, 0.55f + 0.45f * g);
            }
        }
        for (const RoadTile& t : roads_) {
            constexpr int n = int(Renderer::kTownSide), side = int(kTile);
            const glm::vec2 c = squareAt(t.square);
            for (int y = int(c.y) - side / 2; y < int(c.y) + side / 2; y++) for (int x = int(c.x) - side / 2; x < int(c.x) + side / 2; x++) {
                const float in = roadEdge(t.ways, glm::vec2(x, y) + 0.5f - c); // the middle of the metre
                uint8_t* q = &town_[(size_t(y) * n + size_t(x)) * 4];
                q[Paved] = std::max(q[Paved], uint8_t(std::clamp(in + kPavementHalf - kRoadHalf + 0.5f, 0.f, 1.f) * 255));
                q[Trodden] = std::max(q[Trodden], uint8_t(std::clamp(in + 0.5f, 0.f, 1.f) * 255));
            }
            for (const Dash& d : roadDashes(t.ways)) strip(roadLines_, c + d.a, c + d.b, 0.16f, {0.75f, 0.73f, 0.66f, 0.75f});
            const bool across = t.ways == (East | West), down = t.ways == (South | North);
            if ((across || down) && (t.square % Sim::kFog + t.square / Sim::kFog) % 2 == 0) { // a lamp on the pavement, bent over the road
                const glm::vec2 out = across ? glm::vec2(0, 1) : glm::vec2(1, 0), q = c + out * 3.5f;
                if (!covered(q, 0.5f)) posts_.push_back({street, {q.x, ground_.height(q.x, q.y), q.y}, yaw(-std::atan2(-out.y, -out.x)), kTeam[t.owner % 4], 1, 800, true, false, false, true});
            }
        }
        if (city) for (const Building& b : shown_) { // a paved way to the road beside it
            const glm::vec2 c = toMetres(b.pos); const float h = half(sim_, b);
            float least = kTile; glm::vec2 from(0), to(0);
            for (const RoadTile& t : roads_) {
                const glm::vec2 q = squareAt(t.square), d = q - c, a = glm::abs(d);
                const bool flat = a.x > a.y;
                if ((flat ? a.y : a.x) > h) continue;
                if (const float gap = std::max(a.x, a.y) - h - kTile / 2; gap < least) least = gap, to = q, from = flat ? glm::vec2(c.x, q.y) : glm::vec2(q.x, c.y);
            }
            if (least < kTile) paint(Paved, from, to, {0, 2.2f}, false);
        }
        r.setTown(town_);
    }
    for (const ModelDraw& m : posts_) if (cam_.visible(m.pos, 15) && (m.model == mast || cam_.pixelsPerMetre(m.pos) > 3)) r.models.push_back(m);
    if (cam_.dist < 260 && city_.buried(double(sim_.tick())) >= 1) r.decals.insert(r.decals.end(), roadLines_.begin(), roadLines_.end());
    if (air_.lamps > 0) for (const ModelDraw& m : posts_) if (m.model != mast && cam_.visible(m.pos, 10)) r.lamps.push_back({{m.pos.x, m.pos.z, 7.5f, 0}, {glm::vec3(1.9f, 1.15f, 0.55f), 0}});
}

// ---- meteors --------------------------------------------------------------------------
static const glm::vec3 kPath = glm::normalize(glm::vec3(0.62f, 0.70f, -0.36f)); // where they come from
constexpr float kFall = 2.4f;                                                     // seconds it can be seen, and heard, falling

void Game::meteorEvent(const Event& e) {
    const Vec2i w = sim_.meteor().where;
    if (e.type == EventType::MeteorSoon) {
        falling_ = false;
        if (!sim_.visible(me_, w)) return;
        const Building* near = nullptr;
        for (const Building& b : shown_) if (!near || dist2(b.pos, w) < dist2(near->pos, w)) near = &b;
        say("Meteor! It strikes " + (near && near->owner == me_ ? "near your " + nameOf(sim_.typeOf(*near)) : std::string("close by")) + " in " + std::to_string(sim_.data().sky.meteorWarning / kTicksPerSecond) + " seconds", true);
        hear(Sound::StormWarning, 0.7f);
        return;
    }
    if (!sim_.visible(me_, w)) return;
    const glm::vec3 p = sitePoint(w);
    scorches_.push_back(toMetres(w));
    if (scorches_.size() > 12) scorches_.erase(scorches_.begin());
    if (quiet_) return;
    if (nearness(p) < 0.12f) hear(Sound::Impact, 0.25f); else hearAt(Sound::Impact, p, 1.f, 1.f);
    burst_ = {p, 0};
    for (int i = 0; i < 170; i++) {
        const float a = rnd() * glm::two_pi<float>(), out = rnd();
        const bool up = i % 3 == 0;                       // a column, and a wave along the ground
        const glm::vec3 d(std::cos(a), 0, std::sin(a));
        puff(p + d * (out * 2.5f) + glm::vec3(0, 0.5f, 0), up ? d * (1 + 3 * rnd()) + glm::vec3(0, 6 + 13 * rnd(), 0) : d * (7 + 9 * rnd()) + glm::vec3(0, 0.6f + 1.6f * rnd(), 0), 2.6f + 3.2f * rnd(), 1.0f + 1.7f * rnd(), 0.55f, p.y);
    }
    for (int i = 0; i < 26; i++) {
        const float a = rnd() * glm::two_pi<float>(), v = 4 + 10 * rnd();
        bits_.push_back({p + glm::vec3(0, 0.6f, 0), {std::cos(a) * v, 7 + 11 * rnd(), std::sin(a) * v}, yaw(a * 5), 0, 0.8f + 1.8f * rnd()});
    }
}
void Game::updateMeteors(float dt) {
    if (!sim_.meteors()) return;
    if (meteorSeen() && !falling_ && !frozen()) if (const float left = float(sim_.meteor().at - sim_.tick()) / kTicksPerSecond; left < kFall) { falling_ = true; const glm::vec3 p = sitePoint(sim_.meteor().where); hearAt(Sound::Meteor, p, 0.9f, 1.f); }
    burst_.age += dt;
    const float k = std::max(0.f, 1 - burst_.age / 0.8f) * std::min(1.f, 5 * nearness(burst_.pos)) * std::min(1.2f, cam_.dist * 0.009f);
    cam_.shake = glm::vec3(std::sin(time_ * 71), std::sin(time_ * 59 + 1), std::sin(time_ * 83 + 2)) * k * k;
    for (Bit& b : bits_) {
        b.age += dt;
        b.vel.y -= 3.7f * 2.2f * dt; // Mars pulls less than Earth
        b.pos += b.vel * dt;
        const float g = voyage_ ? 0.3f : ground_.height(std::clamp(b.pos.x, 1.f, 1022.f), std::clamp(b.pos.z, 1.f, 1022.f));
        if (b.pos.y < g) { b.pos.y = g; b.vel = b.vel.y < -3 ? glm::vec3(b.vel.x * 0.4f, -b.vel.y * 0.25f, b.vel.z * 0.4f) : glm::vec3(0); }
    }
    std::erase_if(bits_, [](const Bit& b) { return b.age > 14; });
    // Smoke over what is broken
    smokeDebt_ += dt * 5;
    for (; smokeDebt_ > 1; smokeDebt_ -= 1) for (const Building& b : shown_) if (b.hurt && !b.done && sim_.visible(me_, b.pos)) {
        const glm::vec3 p = sitePoint(b.pos) + glm::vec3(rnd() - .5f, 0, rnd() - .5f) * half(sim_, b);
        if (cam_.visible(p, 10)) puff(p + glm::vec3(0, 1.5f, 0), {1.2f, 2.2f + rnd(), 0.6f}, 2.6f + rnd() * 1.6f, 0.6f + rnd() * 0.5f, 0.34f, p.y - 2);
    }
}
void Game::drawMeteors(Renderer& r) {
    static const int rock = r.model("meteor"), flash = r.model("flash");
    if (rock < 0 || flash < 0) fatal("Meteor models missing");
    if (burst_.age < 0.35f) {
        const float t = burst_.age / 0.35f;
        r.models.push_back({flash, burst_.pos + glm::vec3(0, 1, 0), {0, 0, 0, 1}, glm::vec3(1), 1.5f + 6.5f * std::sqrt(t) * (1 - t * 0.7f), 800, true, true});
    }
    if (air_.lamps > 0 && burst_.age < 1.5f) r.lamps.push_back({{burst_.pos.x, burst_.pos.z, 45, 0}, {glm::vec3(9, 4.6f, 1.8f) * (1 - burst_.age / 1.5f), 0}});
    for (const Bit& b : bits_) r.models.push_back({loadModel_[Metals], b.pos, b.rot, glm::vec3(1), b.size * std::min(1.f, 14 - b.age), 800, true});
    if (!meteorSeen()) return;
    const Vec2i w = sim_.meteor().where;
    const glm::vec3 p = sitePoint(w);
    const float left = std::max(0.f, float(sim_.meteor().at - sim_.tick()) / kTicksPerSecond - acc_), rad = float(sim_.data().sky.meteorRadius) / kMetre;
    const float beat = 0.55f + 0.45f * std::sin(time_ * 7), wide = std::max(0.35f, 2.8f * density_ / cam_.pixelsPerMetre(p));
    ring(r.decals, p, rad, wide, {2.2f, 0.62f, 0.12f, 0.45f + 0.5f * beat});
    ring(r.decals, p, rad * std::clamp(left / (float(sim_.data().sky.meteorWarning) / kTicksPerSecond), 0.04f, 1.f), wide * 0.7f, {2.2f, 0.62f, 0.12f, 0.8f});
    if (left < kFall) {
        const glm::quat q = glm::quat(glm::vec3(1, 0, 0), kPath); // the model flies towards -X
        r.models.push_back({rock, p + kPath * (left * 46 + 0.5f), {q.x, q.y, q.z, q.w}, glm::vec3(1), 1.7f, 800, true, true});
        if (air_.lamps > 0) { const float k = 1 - left / kFall; r.lamps.push_back({{p.x, p.z, 30, 0}, {glm::vec3(4, 2.2f, 0.9f) * k * k, 0}}); }
    }
}
void Game::drawMeteorLabel(UiCanvas& ui) {
    glm::vec2 q;
    if (!meteorSeen()) return;
    const glm::vec3 p = sitePoint(sim_.meteor().where) + glm::vec3(0, 3, 0);
    if (!cam_.visible(p, 1) || !cam_.project(p, q)) return;
    const float s = uiScale();
    const std::string t = std::to_string((sim_.meteor().at - sim_.tick() + kTicksPerSecond - 1) / kTicksPerSecond) + " s";
    const float w = ui.textWidth(17 * s, t) + 42 * s;
    ui.rect(q.x - w / 2, q.y - 30 * s, w, 29 * s, rgba(0x3a120b, 0.9f));
    ui.icon(31, q.x - w / 2 + 7 * s, q.y - 26 * s, 21 * s);
    ui.text(q.x - w / 2 + 34 * s, q.y - 25 * s, 17 * s, kWarn, t);
}

// ---- the first steps --------------------------------------------------------------------
struct Step { const char* text; const char* done; };
static const Step kSteps[] = {
    {"Drag a box around your rovers to select them", ""},
    {"Right-click the dark rocks or the brown heap: the crews get out and dig", ""},
    {"Solar field: click its picture below, then open ground near the lander", "solar"},
    {"Greenhouse: makes oxygen and food from ice. Your air runs out without it", "greenhouse"},
    {"Ice extractor: place it on blue ice. Too far? Build a storage on the way first", "extractor"},
    {"Battery: homes need power at night, when the solar fields stop", "battery"},
    {"Press T to see what the next age needs. H lists all controls", ""}};
constexpr int kStepCount = int(std::size(kSteps));
int Game::guideStep() const {
    if (!guideOn || !settings.guide || !playing_ || !sim_.hasColony() || sim_.colony(me_).age) return -1;
    const auto has = [&](const char* id) { for (const Building& b : sim_.buildings()) if (b.owner == me_ && sim_.typeOf(b).id == id) return true; return false; };
    bool town = false, busy = false;
    for (const Building& b : sim_.buildings()) town = town || (b.owner == me_ && b.type != 0);
    for (const Unit& u : sim_.units()) busy = busy || (u.owner == me_ && u.work.job != Job::None);
    for (int i = 0; i < kStepCount; i++) {
        if (i == 0 ? sel_.ids().empty() && !busy && !town : i == 1 ? !busy && !town : i == kStepCount - 1 ? !seenAges_ : !has(kSteps[i].done)) return i;
    }
    return -1;
}
u8 Game::guideBuilding() const { // the building the first steps ask for; 0: none
    const int step = guideStep();
    if (step >= 0 && *kSteps[step].done) for (size_t i = 1; i < sim_.data().buildings.size(); i++) if (sim_.data().buildings[i].id == kSteps[step].done) return u8(i);
    return 0;
}
float Game::drawGuide(UiCanvas& ui, float y) {
    if (progress_) seenAges_ = true;
    const int step = guideStep();
    if (step < 0) return 0;
    const float s = uiScale(), pad = 16 * s, h = 48 * s;
    const float room = size_.x - 2 * pad - (mapWide() || !sim_.isMatch() ? 0 : 190 * s);
    std::string text = word(kSteps[step].text);
    float z = 16 * s;
    if (const float w = ui.textWidth(z, text); w > room - 52 * s) z *= (room - 52 * s) / w;
    const float w = ui.textWidth(z, text) + 52 * s;
    ui.rect(pad, y, w, h, kPanel);
    ui.rect(pad, y, 3 * s, h, kAccent);
    panels_.push_back({pad, y, w, h});
    ui.text(pad + 13 * s, y + 6 * s, 12.5f * s, kAccent, "First steps, " + std::to_string(step + 1) + " of " + std::to_string(kStepCount));
    ui.text(pad + 13 * s, y + 22 * s, z, kText, text);
    const glm::vec2 c(pad + w - 17 * s, y + 16 * s);
    const bool over = glm::length(mouse_ - c) < 13 * s;
    for (float k : {-1.f, 1.f}) ui.line(c + glm::vec2(-5, -5 * k) * s, c + glm::vec2(5, 5 * k) * s, 1.8f * s, over ? kAccent : kDim);
    buttons_.push_back({{c.x - 13 * s, c.y - 13 * s, 26 * s, 26 * s}, GuideOff});
    return h + 6 * s;
}
} // namespace rf

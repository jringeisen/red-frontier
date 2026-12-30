// What placing shows and sounds like: who suits whom, before the click and when a building is ready. And the practice mode.
#include "app/game.h"
#include <algorithm>
#include <cmath>
#include <glm/gtc/constants.hpp>

namespace rf {
static const glm::vec4 kGood(0.30f, 1.30f, 0.80f, 0.95f), kNoise(1.5f, 0.35f, 0.12f, 0.95f);
static glm::vec4 faint(glm::vec4 c, float a) { c.w *= a; return c; }
static std::string num(i64 v) { return std::to_string(v); }
static bool soft(Placing p) { return p == Placing::Ok || (p >= Placing::Ice && p <= Placing::Metals); } // short of supplies: the place itself is fine

std::string Game::gainOf(const BuildingType& t, i32 pct) const { return std::string(t.foodMake ? "Food" : t.housing ? "Room" : t.make[Metals] ? "Metals" : "Output") + (pct < 0 ? " -" : " +") + num(std::abs(pct)) + "%"; }

// "an ice extractor or a water pump": what is worth standing beside, as far as it can be built or stands there
std::string Game::likesOf(const BuildingType& t) const {
    std::vector<std::string> n;
    if (!sim_.suits(me_, t)) return "";
    for (u8 k : t.likes) {
        const BuildingType& o = sim_.data().buildings[k];
        if (o.age > sim_.colony(me_).age || (o.atWater && !sim_.breathable())) continue;
        std::string s = nameOf(o);
        s[0] = char(std::tolower(static_cast<unsigned char>(s[0])));
        if (s.back() != 's') s = (std::string("aeiou").find(s[0]) != std::string::npos ? "an " : "a ") + s;
        if (std::find(n.begin(), n.end(), s) == n.end()) n.push_back(s);
    }
    std::string all;
    for (size_t i = 0; i < n.size(); i++) all += (i == 0 ? "" : i + 1 == n.size() ? " or " : ", ") + n[i];
    return all;
}
// For the card of a building: what it gains, or could gain
std::string Game::besideText(const Building& b) const {
    const BuildingType& t = sim_.typeOf(b);
    if (!sim_.suits(b.owner, t)) return "";
    const std::string shore = b.green ? "Room +" + num(sim_.skill(b.owner, PGarden)) + "% thanks to trees or water" : t.housing && b.type && sim_.skill(b.owner, PGarden) ? "Room +" + num(sim_.skill(b.owner, PGarden)) + "% beside trees or water" : "";
    if (!shore.empty()) return shore;
    const Fit f = sim_.fitAt(b.owner, b.type, b.pos, b.turn, b.id);
    for (const Fit::Link& l : f.links) if (!l.theirs && l.good != f.noise) if (const Building* o = sim_.findBuilding(l.id)) {
        std::string who = nameOf(sim_.typeOf(*o)); who[0] = char(std::tolower(static_cast<unsigned char>(who[0])));
        if (f.noise) return "too loud for more room: " + who;
        if (b.fit) return gainOf(t, b.fit) + " thanks to: " + who;
    }
    const std::string to = likesOf(t);
    return b.fit || to.empty() ? "" : gainOf(t, t.likesPct) + " beside " + to;
}

void Game::updateFit(float dt) {
    for (Glow& g : glows_) g.age += dt;
    std::erase_if(glows_, [](const Glow& g) { return g.age > Glow::kLife; });
    // Who works better than a moment ago? Nothing is said of what was there when the game was opened, or while time is skipped
    for (const Building& b : sim_.buildings()) {
        if (b.owner != me_) continue;
        const auto it = fits_.find(b.id);
        const i32 had = it == fits_.end() ? 0 : it->second;
        fits_[b.id] = b.fit;
        if (!fitsKnown_ || quiet_ || !b.done || b.fit <= had) continue;
        const Fit f = sim_.fitAt(me_, b.type, b.pos, b.turn, b.id);
        for (const Fit::Link& l : f.links) if (const Building* o = l.theirs || !l.good ? nullptr : sim_.findBuilding(l.id); o && o->done) glows_.push_back({toMetres(o->pos), toMetres(b.pos), {}, 0, true, 0, ""});
        glows_.push_back({toMetres(b.pos), toMetres(b.pos), halfOf(b), -0.45f, true, topOf(b), gainOf(sim_.typeOf(b), b.fit)});
        hearAt(Sound::Fit, sitePoint(b.pos), 1.2f, 1.5f);
    }
    fitsKnown_ = true;
    if (fits_.size() > sim_.buildings().size() + 64) std::erase_if(fits_, [&](const auto& f) { return !sim_.findBuilding(f.first); });
    // The place under the mouse
    const Fit was = std::move(fit_);
    fit_ = {};
    if (!ghostOn_ || !soft(check_.ok)) return;
    fit_ = sim_.fitAt(me_, placing_, check_.at, turn_);
    const auto count = [](const Fit& f, bool good) { return std::count_if(f.links.begin(), f.links.end(), [&](const Fit::Link& l) { return l.good == good; }); };
    const auto good = count(fit_, true), had = count(was, true);
    if (good > had) hear(Sound::Fit, 0.55f, std::pow(2.f, float(std::min<i64>(good - 1, 6)) * 2 / 12)); // a tone higher for each further one
    else if (count(fit_, false) > count(was, false)) hear(Sound::Fit, 0.55f, 0.5f);
}
// The click is answered at once, also in a shared game, where the building itself comes a moment later
void Game::placed(Vec2i at, u8 type, u8 turn) {
    const glm::vec2 half = rf::halfOf(sim_.data().buildings[type], turn);
    const glm::vec3 p = sitePoint(at);
    for (int i = 0; i < 44; i++) { // dust pushed out from under its edges
        const float a = rnd() * glm::two_pi<float>(); const glm::vec2 d(std::cos(a), std::sin(a));
        const float k = std::min(half.x / std::max(0.05f, std::abs(d.x)), half.y / std::max(0.05f, std::abs(d.y)));
        const glm::vec2 q = toMetres(at) + d * k;
        puff({q.x, ground_.height(q.x, q.y) + 0.3f, q.y}, {d.x * (2.5f + 3 * rnd()), 0.4f + 0.8f * rnd(), d.y * (2.5f + 3 * rnd())}, 0.9f + 0.9f * rnd(), 0.8f + 0.9f * rnd(), 0.30f, p.y);
    }
    const Fit f = sim_.fitAt(me_, type, at, turn);
    for (const Fit::Link& l : f.links) if (const Building* o = sim_.findBuilding(l.id)) glows_.push_back({toMetres(at), toMetres(o->pos), {}, 0, l.good, 0, ""});
}

void Game::drawFit(Renderer& r) {
    const auto wide = [&](glm::vec2 q, float metres, float px) { return std::max(metres, px * density_ / cam_.pixelsPerMetre({q.x, ground_.height(q.x, q.y), q.y})); };
    // From edge to edge: the middle of a building hides what lies under it
    const auto line = [&](glm::vec2 a, glm::vec2 b, glm::vec4 color, float px) { strip(r.decals, a, b, wide((a + b) * 0.5f, 0.45f, px), color); };
    if (ghostOn_) {
        const BuildingType& t = sim_.data().buildings[placing_];
        const glm::vec2 c = toMetres(check_.at), half = rf::halfOf(t, turn_);
        const float reach = float(sim_.data().colony.beside) / kMetre;
        // Where it would be good to stand, and where not: frames round the buildings near the mouse that matter
        for (const Building& b : sim_.buildings()) {
            if (b.owner != me_) continue;
            const glm::vec2 q = toMetres(b.pos);
            const float far = glm::length(q - c), k = std::clamp(1.6f - far / 60, 0.f, 1.f);
            if (k <= 0) continue;
            const BuildingType& o = sim_.typeOf(b);
            const bool mine = sim_.suits(me_, t), its = sim_.suits(me_, o), bad = (mine && t.quiet && o.loud) || (its && o.quiet && t.loud && b.fit), good = !bad && ((mine && sim_.likes(t, b.type)) || (its && sim_.likes(o, placing_) && !b.fit));
            if (good || bad) outline(r.decals, q, halfOf(b) + reach, wide(q, 0.25f, 2.f), faint(bad ? kNoise : kGood, 0.30f * k));
        }
        for (const Fit::Link& l : fit_.links) if (const Building* o = sim_.findBuilding(l.id)) {
            line(c, toMetres(o->pos), l.good ? kGood : kNoise, 4);
            outline(r.decals, toMetres(o->pos), halfOf(*o) + 0.6f, wide(c, 0.35f, 3), l.good ? kGood : kNoise);
        }
        if (fit_.pct) outline(r.decals, c, half + 0.6f, wide(c, 0.35f, 3), kGood);
    }
    for (const Glow& g : glows_) {
        if (g.age < 0) continue;
        const glm::vec4 color = faint(g.good ? kGood : kNoise, std::clamp((Glow::kLife - g.age) / 0.7f, 0.f, 1.f));
        if (g.text.empty()) line(g.from, glm::mix(g.from, g.to, std::min(1.f, g.age / 0.45f)), color, 5); // runs out to the neighbour
        else outline(r.decals, g.from, g.half + 0.6f + 1.8f * std::min(1.f, g.age / 0.5f), wide(g.from, 0.5f, 4), color);
    }
}
void Game::drawFitLabels(UiCanvas& ui) {
    const float s = uiScale();
    const auto label = [&](glm::vec3 at, const std::string& said, bool good, float a, float up) {
        glm::vec2 q;
        if (!cam_.visible(at, 1) || !cam_.project(at, q)) return;
        const std::string t = word(said);
        const float w = ui.textWidth(14 * s, t) + 16 * s;
        ui.panel(q.x - w / 2, q.y - (24 + up) * s, w, 23 * s, s, 0.90f * a, 0);
        const uint32_t c = good ? 0x7dffd0 : 0xffc861;
        ui.text(q.x - w / 2 + 8 * s, q.y - (20.5f + up) * s, 14 * s, rgba(c, a), t);
    };
    for (const Glow& g : glows_) if (!g.text.empty() && g.age > 0) label({g.from.x, ground_.height(g.from.x, g.from.y) + g.top + 1, g.from.y}, g.text, true, std::clamp((Glow::kLife - g.age) / 0.7f, 0.f, 1.f), 14 * std::min(1.f, g.age));
    if (!ghostOn_) return;
    const BuildingType& t = sim_.data().buildings[placing_];
    if (fit_.pct || fit_.noise) { // over the outline, clear of the ground aimed at
        Building b; b.type = placing_; b.pos = check_.at; b.turn = turn_; b.owner = me_; b.done = true;
        label(sitePoint(check_.at) + glm::vec3(0, topOf(b) + 1, 0), fit_.pct ? gainOf(t, fit_.pct) : "Too loud for more room", fit_.pct > 0, 1, 4);
    }
    for (const Fit::Link& l : fit_.links) if (const Building* o = l.theirs ? sim_.findBuilding(l.id) : nullptr) {
        const BuildingType& ot = sim_.typeOf(*o);
        label(sitePoint(o->pos) + glm::vec3(0, topOf(*o) + 1, 0), gainOf(ot, l.good ? ot.likesPct : -ot.likesPct), l.good, 1, 4);
    }
}

// ---- practice: only placing, for as long as you like -----------------------------------------------
void Game::startPractice() {
    if (!practice_) rules_ = std::make_unique<GameData>(sim_.data());
    GameData d = *rules_;
    d.sky.firstStorm = 1 << 28; d.sky.meteorGapMax = 0;                      // nothing comes in between
    d.colony.startPeople = 0; d.colony.arriveTicks = 10 * 3600 * kTicksPerSecond; // nobody who could be short of anything
    for (BuildingType& t : d.buildings) { t.crew = t.powerUse = t.terraform = 0; t.use = {}; }
    SimConfig c;
    c.seed = setup_.seed; c.colony = c.sandbox = true;
    net_.reset(); beacon_.reset(); me_ = 0; names_ = {};
    restart(Sim(std::move(d), c));
    practice_ = playing_ = true;
}
void Game::endPractice() { // back to the rules of a real game
    if (!practice_) return;
    practice_ = false;
    restart(Sim(GameData(*rules_), cfg_));
    rules_.reset();
}
} // namespace rf

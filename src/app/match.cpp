// Matches on screen: fog of war, the small map, key sites, scores, the first choice and the end.
#include "app/game.h"
#include <algorithm>
#include <cmath>

namespace rf {
static const uint32_t kEdge = rgba(0xe08a50, 0.55f), kText = rgba(0xf6ece4), kDim = rgba(0xdacabf), kAccent = rgba(0x7dffd0), kWarn = rgba(0xffc861);
enum Icon { IPeople = 12, IFlag = 27, IPlanet = 28, ICup = 29 };
static std::string num(i64 v) { return std::to_string(v); }
static std::string minutes(i32 ticks) { const int s = ticks / kTicksPerSecond; return s % 60 ? num(s / 60) + ":" + (s % 60 < 10 ? "0" : "") + num(s % 60) : num(s / 60) + " min"; }
static uint32_t uiColour(u8 player) { return player < 4 ? kTeamUi[player] : 0xf6ece4; }

void Game::begin() {
    cfg_.seed = setup_.seed; cfg_.rivals = setup_.rivals; cfg_.level = setup_.level; cfg_.region = u8(setup_.region); cfg_.humans = 1; cfg_.team = false; cfg_.gift = {};
    me_ = 0; names_ = {};
    restart(Sim(GameData(sim_.data()), cfg_));
    playing_ = true;
    regionAdvice();
}
// Everything on screen starts afresh with this state. The only way to another match, also from a file or the network.
void Game::restart(Sim s, const Bytes* view) {
    const bool other = s.seed() != sim_.seed();
    const u8 lands = sim_.region();
    sim_ = std::move(s);
    if (other || lands != sim_.region()) mapBase_.clear();
    if (other) { ground_ = Ground{}; ground_.build(sim_.terrain(), sim_.seed()); mapBase_.clear(); }
    views_.clear(); puffs_.clear(); markers_.clear(); newTracks_.clear(); sel_ = Selection{}; messages_.clear(); for (Held& h : held_) h = {};
    city_.forget(); residents_.clear(); streetsFor_ = 0; roads_.clear(); roadsFor_ = 0; fleets_.clear(); fleetsFor_ = 0; flights_.clear(); flightsFor_ = 0; shown_.clear(); depositSeen_.clear(); baseHeight_.clear(); pipes_.clear(); pipesFor_ = 0;
    building_ = deposit_ = hoverBuilding_ = hoverDeposit_ = warned_ = 0;
    placing_ = turn_ = 0; info_ = 0; keys2_ = progress_ = mapDrag_ = leftDown_ = dragging_ = false;
    supply_ = {}; closeDawn();
    glows_.clear(); fits_.clear(); fitsKnown_ = false; fit_ = {}; if (!sim_.isMatch()) fogPixels_.clear();
    acc_ = stormShown_ = 0; fogSnap_ = clearTracks_ = true; toastAge_ = 99; sinceSave_ = 0; savedAt_ = sim_.tick(); behind_.clear();
    typing_ = 0; screen_ = Screen::None; clearMars(); flight_.reset(); voyage_.reset(); arriving_ = 0;
    glm::vec2 look(0); float own = 0;
    if (me_) for (const Unit& u : sim_.units()) if (u.owner == me_) { look += toMetres(u.pos); own += 1; }
    cam_.lookAt(own > 0 ? look / own : toMetres(sim_.terrain().start()), 62, 0.55f); // where the rovers stand
    if (view) readView(*view);
    milestones(false); // what was reached before needs no news
    tickViews(); tickViews();
    updateViews(10);
}
void Game::skip(int seconds) {
    quiet_ = true;
    for (int i = 0; i < seconds * kTicksPerSecond; i++) { sim_.step(); tickViews(); readEvents(); }
    quiet_ = false;
    tickViews();
    for (View& v : views_) v.trackOn = false;
    updateViews(10);
    fogSnap_ = true;
}

// ---- what is known ---------------------------------------------------------------
// Rivals' buildings stay on the map as they were last seen.
void Game::refreshShown() {
    std::vector<Building> old = std::move(shown_);
    shown_.clear();
    for (const Building& b : sim_.buildings()) if (b.owner == me_ || sim_.visible(me_, b.pos)) shown_.push_back(b);
    if (sim_.isMatch()) {
        for (const Building& b : old) if (b.owner != me_ && !sim_.visible(me_, b.pos)) shown_.push_back(b);
        std::sort(shown_.begin(), shown_.end(), [](const Building& a, const Building& b) { return a.id < b.id; });
    }
    depositSeen_.resize(sim_.deposits().size(), {-1, 0});
    for (size_t i = 0; i < depositSeen_.size(); i++) {
        const Deposit& d = sim_.deposits()[i];
        if (sim_.visible(me_, d.pos) || (depositSeen_[i].first < 0 && sim_.explored(me_, d.pos))) depositSeen_[i] = {d.amount, d.extractor};
    }
}
void Game::updateFog(float dt) {
    constexpr int n = Sim::kFog;
    static_assert(uint32_t(n) == Renderer::kFogSide);
    if (!sim_.isMatch()) { if (fogPixels_.empty()) { fogPixels_.assign(size_t(n) * n * 2, 255); fogDirty_ = true; } return; }
    const std::vector<u8>& now = sim_.sightMap(me_);
    fogNow_.resize(now.size(), glm::vec2(0));
    bool moved = fogSnap_;
    const float step = fogSnap_ ? 1.f : dt * 2.5f;
    for (size_t i = 0; i < now.size(); i++) {
        const glm::vec2 want(now[i] & Sim::Visible ? 1.f : 0.f, now[i] ? 1.f : 0.f), d = want - fogNow_[i];
        if (d.x == 0 && d.y == 0) continue;
        fogNow_[i] += glm::clamp(d, glm::vec2(-step), glm::vec2(step));
        moved = true;
    }
    mapAge_ += dt;
    if (moved) { // softened, so the edge does not show the squares
        static thread_local std::vector<glm::vec2> a, b;
        a = fogNow_; b.resize(a.size());
        for (int pass = 0; pass < 2; pass++) {
            for (int y = 0; y < n; y++) for (int x = 0; x < n; x++) {
                const int e = pass ? n : 1, k = pass ? y : x, i = y * n + x;
                b[size_t(i)] = a[size_t(i)] * 0.5f + (a[size_t(k ? i - e : i)] + a[size_t(k < n - 1 ? i + e : i)]) * 0.25f;
            }
            std::swap(a, b);
        }
        fogPixels_.resize(a.size() * 2);
        for (size_t i = 0; i < a.size(); i++) { fogPixels_[i * 2] = uint8_t(a[i].x * 255 + .5f); fogPixels_[i * 2 + 1] = uint8_t(a[i].y * 255 + .5f); }
        fogDirty_ = true;
    }
    // The small map: lit from the north-west, redrawn a few times a second while something changes
    constexpr int m = int(Renderer::kMapSide), per = Ground::kQuads / m;
    mapStale_ = mapStale_ || moved;
    if (!mapStale_ || (mapAge_ < 0.15f && !fogSnap_)) { fogSnap_ = false; return; }
    glm::vec3 soil(1);
    if (sim_.region() < sim_.data().regions.size()) for (int i = 0; i < 3; i++) soil[i] = float(sim_.data().regions[sim_.region()].ground[size_t(i)]) / 100;
    if (mapBase_.empty()) for (int y = 0; y < m; y++) for (int x = 0; x < m; x++) {
        const float X = (float(x) + .5f) * per, Z = (float(y) + .5f) * per;
        const glm::vec3 g(ground_.height(X - 3, Z) - ground_.height(X + 3, Z), 6, ground_.height(X, Z - 3) - ground_.height(X, Z + 3)), nn = glm::normalize(g);
        const float light = 0.45f + 0.75f * std::max(0.f, glm::dot(nn, glm::normalize(glm::vec3(-0.6f, 0.75f, -0.6f)))), high = (ground_.height(X, Z) - ground_.lowest) / std::max(1.f, ground_.highest - ground_.lowest);
        mapBase_.push_back(glm::mix(glm::vec3(0.60f, 0.34f, 0.22f), glm::vec3(0.86f, 0.58f, 0.40f), high) * light * (nn.y < 0.80f ? 0.62f : 1.f) * soil);
    }
    mapPixels_.resize(size_t(m) * m * 4);
    for (int y = 0; y < m; y++) for (int x = 0; x < m; x++) {
        const size_t f = size_t(y * n / m) * n + size_t(x * n / m), i = size_t(y) * m + size_t(x);
        const float k = 0.07f + 0.42f * float(fogPixels_[f * 2 + 1]) / 255 + 0.51f * float(fogPixels_[f * 2]) / 255;
        glm::vec3 land = mapBase_[i];
        if (!turf_.empty() && turf_[f]) land = glm::mix(land, glm::vec3(0.52f, 0.56f, 0.28f) * (0.4f + 0.6f * land.x), 0.60f * float(turf_[f]) / 255);
        if (!plantsSeen_.empty() && plantsSeen_[f].kind) land = glm::mix(land, (plantsSeen_[f].kind == Moss ? glm::vec3(0.46f, 0.58f, 0.27f) : glm::vec3(0.20f, 0.44f, 0.22f)) * (0.4f + 0.6f * land.x), 0.35f + 0.5f * float(plantsSeen_[f].growth) / 255);
        if (const Wet w = sim_.wetAt(toSim(glm::vec2((float(x) + .5f) * per, (float(y) + .5f) * per))); w != Wet::Dry) land = w == Wet::Lake ? glm::vec3(0.16f, 0.42f, 0.62f) : glm::vec3(0.26f, 0.52f, 0.68f);
        const glm::vec3 c = glm::clamp(land * k, 0.f, 1.f) * 255.f;
        mapPixels_[i * 4] = uint8_t(c.x); mapPixels_[i * 4 + 1] = uint8_t(c.y); mapPixels_[i * 4 + 2] = uint8_t(c.z); mapPixels_[i * 4 + 3] = 255;
    }
    mapDirty_ = true; mapAge_ = 0; mapStale_ = moved && !fogSnap_; fogSnap_ = false;
}

// ---- key sites -------------------------------------------------------------------
void Game::drawSites(Renderer& r) {
    static const int mast = r.model("key_site");
    if (mast < 0) fatal("Key site model missing");
    for (const KeySite& k : sim_.sites()) {
        if (!sim_.explored(me_, k.pos)) continue;
        const glm::vec3 p = sitePoint(k.pos), c = k.owner < 4 ? kTeam[k.owner] : glm::vec3(0.55f, 0.52f, 0.48f);
        r.models.push_back({mast, p, {0, 0, 0, 1}, c, 1, 800, true});
        const glm::vec3 glow = k.owner < 4 ? c * 1.6f + 0.06f : glm::vec3(0.8f, 0.75f, 0.7f);
        ring(r.decals, p, float(sim_.data().match.siteRadius) / kMetre, std::max(0.35f, 2.f * density_ / cam_.pixelsPerMetre(p)), glm::vec4(glow, sim_.visible(me_, k.pos) ? 0.75f : 0.3f));
        if (air_.lamps > 0 && sim_.visible(me_, k.pos)) r.lamps.push_back({{p.x, p.z, 14, 0}, {glow * 1.6f, 0}});
    }
}
void Game::drawSiteLabels(UiCanvas& ui) {
    const float s = uiScale();
    const MatchParams& m = sim_.data().match;
    for (const KeySite& k : sim_.sites()) {
        const glm::vec3 at = sitePoint(k.pos) + glm::vec3(0, 13, 0);
        glm::vec2 q;
        if (!cam_.visible(at, 2) || !cam_.project(at, q)) continue;
        std::string t = "Key site";
        float share = 0; u8 by = k.owner;
        if (k.owner < 4) { t = "Key site: " + (k.owner == me_ ? std::string("yours") : colonyName(k.owner)); if (k.claim < m.claimTicks) share = float(k.claim) / float(std::max(1, m.claimTicks)); }
        else if (k.claimant < 4 && k.claim) { by = k.claimant; share = float(k.claim) / float(std::max(1, m.claimTicks)); t = by == me_ ? "You are claiming it" : colonyName(by) + " is claiming it"; }
        if (k.owner != me_ && sim_.colony(me_).age < m.siteAge && std::any_of(sim_.units().begin(), sim_.units().end(), [&](const Unit& u) { return u.owner == me_ && !sim_.flies(u) && dist(u.pos, k.pos) <= m.siteRadius; }))
            t += ". You can claim it from the " + sim_.data().ages[size_t(m.siteAge)].name + " age on";
        const float w = ui.textWidth(13.5f * s, t) + 62 * s;
        ui.panel(q.x - w / 2, q.y - 28 * s, w, 26 * s, s, 0.90f);
        ui.icon(IFlag, q.x - w / 2 + 6 * s, q.y - 25 * s, 19 * s, 1, uiColour(by));
        ui.text(q.x - w / 2 + 29 * s, q.y - 23.5f * s, 13.5f * s, kText, t);
        infoDot(ui, q.x + w / 2 - 14 * s, q.y - 15 * s, InfoSite, 0.85f);
        if (share > 0) ui.rect(q.x - w / 2, q.y - 4 * s, w * share, 3 * s, rgba(uiColour(by)));
    }
}

// ---- the small map and the scores ----------------------------------------------------
bool Game::mapWide() const { const float s = uiScale(); return sim_.isMatch() && size_.x - (300 + 176 + 4 * 16) * s >= 415 * s; }
float Game::cardRoom() const { // for the card of the selection below the map; that of a launch site says more than any other
    const Building* b = sel_.ids().empty() ? shown(building_) : nullptr;
    const bool ship = b && b->done && sim_.typeOf(*b).launch && (b->owner == me_ || sim_.team());
    return std::max(118.f, ship ? 86 + 15 * float(shipLines().size()) : 0.f) * uiScale();
}
Game::Rect Game::mapRect() const {
    const float s = uiScale(), pad = 16 * s;
    if (!sim_.isMatch() || !settings.map) return {0, 0, 0, 0};
    const float side = std::min((settings.map == 2 ? 236 : 170) * s, size_.y - (mapWide() ? 200 : 250) * s);
    if (mapWide()) return {size_.x - pad - side, size_.y - pad - side, side, side};
    return {pad, size_.y - pad - cardRoom() - side, side, side};
}
Game::Rect Game::mapFrame() const {
    const float s = uiScale(), pad = 16 * s, w = 62 * s, h = 27 * s;
    if (!sim_.isMatch() || settings.map) return mapRect();
    return mapWide() ? Rect{size_.x - pad - w, size_.y - pad - h, w, h} : Rect{pad, size_.y - pad - cardRoom() - h, w, h};
}
float Game::scoresTop() const {
    const float s = uiScale(), h = scoresHeight();
    return mapWide() ? mapFrame().y - 8 * s - h : barHeight() + 10 * s;
}
float Game::rightEdge(float bottom) const { return mapWide() && bottom > scoresTop() - 6 * uiScale() ? size_.x - 24 * uiScale() - std::max(mapFrame().w, 176 * uiScale()) : size_.x - 16 * uiScale(); }
void Game::lookOnMap(glm::vec2 px) {
    const Rect m = mapRect();
    cam_.jumpTo(glm::clamp((px - glm::vec2(m.x, m.y)) / m.w * 1024.f, glm::vec2(0), glm::vec2(1024)));
}
void Game::drawMap(UiCanvas& ui) {
    const Rect m = mapRect(), f = mapFrame();
    const float s = uiScale();
    drawSiteLabels(ui);
    const Rect fold = settings.map ? Rect{m.x + m.w - 19 * s, m.y, 19 * s, 19 * s} : f; // small, large, folded away, small...
    const bool on = mouse_.x >= fold.x && mouse_.x < fold.x + fold.w && mouse_.y >= fold.y && mouse_.y < fold.y + fold.h;
    if (!settings.map) {
        ui.panel(f.x, f.y, f.w, f.h, s, on ? 1.f : 0.90f);
        ui.text(f.x + 9 * s, f.y + 5.5f * s, 14 * s, kText, "Map");
        ui.rect(f.x + 41 * s, f.y + 6 * s, 15 * s, 15 * s, rgba(0xffffff, 0.14f));
        ui.text(f.x + 44.5f * s, f.y + 7 * s, 11.5f * s, kDim, "N");
        panels_.push_back(f); buttons_.push_back({fold, MapSize});
        return;
    }
    ui.panel(m.x - 3 * s, m.y - 3 * s, m.w + 6 * s, m.h + 6 * s, s, 0.95f);
    ui.picture(m.x, m.y, m.w, m.h);
    panels_.push_back({m.x - 3 * s, m.y - 3 * s, m.w + 6 * s, m.h + 6 * s});
    const auto at = [&](glm::vec2 metres) { return glm::vec2(m.x, m.y) + metres / 1024.f * m.w; };
    const auto dot = [&](glm::vec2 metres, float size, uint32_t c) { const glm::vec2 q = glm::clamp(at(metres), glm::vec2(m.x, m.y) + size / 2, glm::vec2(m.x, m.y) + m.w - size / 2) - size / 2; ui.rect(q.x, q.y, size, size, c); };
    static const uint32_t kinds[kResources] = {0x9fe4ff, 0xc98a5a, 0xd8d8e0};
    for (size_t i = 0; i < depositSeen_.size(); i++) if (depositSeen_[i].first > 0 && !depositSeen_[i].second) dot(toMetres(sim_.deposits()[i].pos), 2.6f * s, rgba(kinds[sim_.deposits()[i].kind], 0.9f));
    for (const Building& b : shown_) { dot(toMetres(b.pos), 6 * s, rgba(0x120d0b)); dot(toMetres(b.pos), 4.6f * s, rgba(uiColour(b.owner), sim_.visible(me_, b.pos) ? 1.f : 0.6f)); }
    if (meteorSeen() && std::fmod(time_, 0.5f) < 0.3f) { dot(toMetres(sim_.meteor().where), 11 * s, rgba(0x120d0b)); dot(toMetres(sim_.meteor().where), 8 * s, rgba(0xff7a3c)); }
    for (size_t i = 0; i < views_.size(); i++) if (views_[i].seen) { const u8 o = sim_.units()[i].owner; dot(views_[i].cur, 3 * s, o == me_ ? rgba(0xcfe4ff) : rgba(uiColour(o))); }
    for (const KeySite& k : sim_.sites()) { const glm::vec2 q = at(toMetres(k.pos)); ui.icon(IFlag, q.x - 5 * s, q.y - 14 * s, 17 * s, 1, 0x120d0b); ui.icon(IFlag, q.x - 4 * s, q.y - 13 * s, 15 * s, 1, uiColour(k.owner)); }
    // What the camera sees
    glm::vec2 c[4];
    const glm::vec2 corner[4] = {{0, 0}, {size_.x, 0}, size_, {0, size_.y}};
    for (int i = 0; i < 4; i++) {
        const glm::vec3 d = cam_.ray(corner[i]);
        const float far = 3.5f * cam_.dist + 60, t = d.y < -0.02f ? std::min(far, (cam_.eye.y - cam_.target.y) / -d.y) : far;
        c[i] = at({cam_.eye.x + d.x * t, cam_.eye.z + d.z * t});
    }
    for (int i = 0; i < 4; i++) { // cut off at the edge of the map
        const glm::vec2 a = c[i], d = c[(i + 1) % 4] - a, lo(m.x, m.y), hi = lo + m.w;
        float t0 = 0, t1 = 1;
        for (int k = 0; k < 2; k++) {
            if (std::abs(d[k]) < 1e-4f) { if (a[k] < lo[k] || a[k] > hi[k]) t1 = -1; continue; }
            const float u = (lo[k] - a[k]) / d[k], v = (hi[k] - a[k]) / d[k];
            t0 = std::max(t0, std::min(u, v)); t1 = std::min(t1, std::max(u, v));
        }
        if (t0 < t1) ui.line(a + d * t0, a + d * t1, 1.6f * s, rgba(0xffffff, 0.85f));
    }
    ui.rect(fold.x, fold.y, fold.w, fold.h, on ? rgba(0x1f7a62, 0.95f) : rgba(0x120d0b, 0.8f));
    const glm::vec2 mid(fold.x + fold.w / 2, fold.y + fold.h / 2);
    ui.line(mid - glm::vec2(4.5f * s, 0), mid + glm::vec2(4.5f * s, 0), 1.8f * s, kText);
    if (settings.map == 1) ui.line(mid - glm::vec2(0, 4.5f * s), mid + glm::vec2(0, 4.5f * s), 1.8f * s, kText);
    buttons_.push_back({fold, MapSize});
}
float Game::scoresHeight() const { return (sim_.players() == 1 ? 27.f : 29 + 18 * float(sim_.players())) * uiScale(); }
void Game::drawScores(UiCanvas& ui) {
    const float s = uiScale(), w = 176 * s, row = 18 * s, h = scoresHeight(), y = scoresTop(), x = size_.x - 16 * s - w;
    const MatchParams& m = sim_.data().match;
    ui.panel(x, y, w, h, s, 0.90f, kEdge);
    panels_.push_back({x, y, w, h});
    const float col[3] = {x + 71 * s, x + 109 * s, x + 159 * s};
    const std::string goal[3] = {num(m.people), "100%", num(i64(sim_.sites().size()))};
    static const int icons[3] = {IPeople, IPlanet, IFlag};
    int over = -1;
    const auto held = [&](size_t p) { i32 n = 0; for (const KeySite& k : sim_.sites()) n += k.owner == p; return n; };
    const auto air = [&](const Colony& c) { return float(c.terraform / 1000) / float(std::max<i64>(1, i64(m.terraform) * kSupply / 1000)); };
    const auto part = [&](float a, float b) { return mouse_.x >= a && mouse_.x < b && mouse_.y >= y && mouse_.y < y + h; };
    if (!sim_.contest()) { // nobody to beat: one line, and in a team how the others are
        const Colony& c = sim_.colony(me_);
        const i32 people = sim_.peopleOf(me_), crowd = std::max(1, chapterOf(sim_, me_) + 2 >= kChapters ? cityCrowd(sim_) : m.people * (sim_.team() ? i32(sim_.players()) : 1));
        const float share[3] = {float(people) / float(crowd), sim_.team() ? float(sim_.air()) / 1000 : air(c), float(sim_.sitesOf(me_)) / float(std::max<size_t>(1, sim_.sites().size()))};
        const std::string v[3] = {num(people) + "/" + num(crowd), num(std::min(100, int(share[1] * 100))) + "%", num(sim_.sitesOf(me_)) + "/" + goal[2]};
        const float at[4] = {x + 7 * s, x + 80 * s, x + 132 * s, x + w};
        if (sim_.team()) for (size_t p = 0; p < sim_.players(); p++) {
            const Colony& o = sim_.colony(u8(p));
            const float ry = y + 25 * s + row * float(p);
            ui.rect(x + 8 * s, ry + 4 * s, 8 * s, 8 * s, rgba(kTeamUi[p]));
            std::string who = p == me_ ? "You" : names_[p].empty() ? std::string(kColony[p]).substr(0, std::string(kColony[p]).find(' ')) : names_[p];
            while (who.size() > 3 && ui.textWidth(12.5f * s, who) > 42 * s) who.pop_back();
            ui.text(x + 19 * s, ry + 1 * s, 12.5f * s, p == me_ ? kText : rgba(kTeamUi[p]), who);
            ui.text(x + 65 * s, ry + 1 * s, 12.5f * s, kText, num(o.people) + "/" + num(o.housing));
            static const char* const lacks[kNeeds] = {"no oxygen", "no water", "no food", "no heat"};
            std::string how = "Chapter " + num(chapterOf(sim_, u8(p)) + 1);
            bool bad = !o.people;
            if (bad) how = "nobody left";
            else for (size_t n = kNeeds; n-- > 0;) if (o.lack[n]) { how = lacks[n]; bad = true; }
            ui.text(x + 110 * s, ry + 1 * s, 12.5f * s, bad ? rgba(0xff8a70) : kDim, how);
        }
        for (int i = 0; i < 3; i++) {
            ui.icon(icons[i], at[i], y + 5.5f * s, 16 * s);
            ui.text(at[i] + 18 * s, y + 6 * s, 13 * s, share[i] >= 0.8f ? kAccent : kText, v[i]);
            if (part(i ? at[i] : x, at[i + 1])) over = i;
        }
    } else {
    ui.text(x + 8 * s, y + 7 * s, 12.5f * s, kDim, "Goals");
    for (int i = 0; i < 3; i++) {
        ui.icon(icons[i], col[i] - 17 * s, y + 6 * s, 15 * s);
        ui.text(col[i], y + 7 * s, 12.5f * s, kText, goal[i]);
        if (part(col[i] - 18 * s, col[i] + 24 * s)) over = i;
    }
    for (size_t p = 0; p < sim_.players(); p++) {
        const Colony& c = sim_.colony(u8(p));
        const float ry = y + 25 * s + row * float(p);
        ui.rect(x + 8 * s, ry + 4 * s, 8 * s, 8 * s, rgba(kTeamUi[p], c.out ? 0.35f : 1));
        static const char* const names[4] = {"Blue", "Red", "Yellow", "Purple"};
        std::string who = p == me_ ? "You" : names_[p].empty() ? names[p] : names_[p];
        while (who.size() > 3 && ui.textWidth(12.5f * s, who) > 36 * s) who.pop_back();
        ui.text(x + 19 * s, ry + 1 * s, 12.5f * s, c.out ? kDim : p == me_ ? kText : rgba(kTeamUi[p]), who);
        if (c.out) { ui.text(col[0] - 15 * s, ry + 1 * s, 12.5f * s, kDim, "lost"); continue; }
        const float share[3] = {float(c.people) / float(std::max(1, m.people)), air(c), float(held(p)) / float(std::max<size_t>(1, sim_.sites().size()))};
        const std::string v[3] = {num(c.people), num(std::min(100, int(share[1] * 100))) + "%", num(held(p))};
        for (int i = 0; i < 3; i++) ui.text(col[i] - 15 * s, ry + 1 * s, 12.5f * s, share[i] >= 0.8f ? (p == me_ ? kAccent : kWarn) : kText, v[i]);
    }
    }
    if (over >= 0) {
        const std::string t = !sim_.contest() ? std::string(over == 0 ? sim_.team() ? "People in all settlements" : "People in your colony" : over == 1 ? "How far the air is" : sim_.team() ? "Old masts that are lit" : "Key sites you hold") + ", on the way to a milestone" : over == 0 ? "First to " + num(m.people) + " people wins" : over == 1 ? "First to make its full share of the air wins: run atmosphere plants" : "Hold all key sites for " + minutes(m.holdTicks) + " to win";
        const float tw = ui.textWidth(14 * s, t) + 20 * s, tx = std::min(x, size_.x - 16 * s - tw), ty = mapWide() ? y - 32 * s : y + h + 5 * s;
        ui.panel(tx, ty, tw, 27 * s, s, 0.97f);
        ui.text(tx + 10 * s, ty + 5 * s, 14 * s, kText, t);
    }
}

// ---- news of the match -----------------------------------------------------------------
void Game::matchEvent(const Event& e) {
    const bool me = e.player == me_;
    const std::string who = colonyName(e.player);
    switch (e.type) {
    case EventType::SiteTaken: sim_.team() ? say((me ? "You have" : who + " has") + " lit an old mast. It shines for all of you") : say(me ? "You have claimed a key site" : who + " has claimed a key site", !me); break;
    case EventType::SiteLost: say(me ? "Your hold on a key site is broken" : who + " has lost a key site", me); break;
    case EventType::AgeReached: if (!me) say(who + " has reached the " + sim_.data().ages[e.detail].name + " age"); break;
    case EventType::ColonyOut:
        if (!me) say(who + " has been lost");
        else if (sim_.result().how == Win::None || !sim_.contest()) screen_ = Screen::End;
        break;
    case EventType::GameOver:
        if (!sim_.contest()) break; // nobody to beat: the story goes on, see milestones()
        screen_ = Screen::End; placing_ = planting_ = 0; stroke_ = false; leftDown_ = dragging_ = mapDrag_ = false; break;
    default: break;
    }
    // Somebody is close to winning
    if (sim_.contest()) for (size_t p = 0; p < sim_.players(); p++) {
        if (p == me_) continue;
        const Colony& c = sim_.colony(u8(p));
        const MatchParams& m = sim_.data().match;
        const auto warn = [&](u32 bit, bool now, const std::string& t) { if (now && !(warned_ >> bit & 1) && sim_.result().how == Win::None) { warned_ |= 1u << bit; say(t, true); } };
        warn(u32(p), c.people * 5 >= m.people * 4, colonyName(u8(p)) + " has " + num(c.people) + " of the " + num(m.people) + " people it needs to win");
        warn(u32(p) + 8, c.terraform * 5 >= m.terraform * kSupply * 4, colonyName(u8(p)) + " has almost made its full share of the air");
    }
}

// ---- the first choice and the end ------------------------------------------------------------
// Four regions side by side, and what the chosen one is like. mine: this player chooses
void Game::drawRegions(UiCanvas& ui, float x, float y, float w, float s, int chosen, bool mine) {
    const auto& all = sim_.data().regions;
    if (all.empty()) return;
    const float gap = 8 * s, bw = (w - gap * float(all.size() - 1)) / float(all.size());
    const int free = settings.toOpen();
    const auto line = [&](float at, uint32_t colour, const std::string& t) { ui.text(x, at, std::min(13.5f * s, 13.5f * s * w / std::max(1.f, ui.textWidth(13.5f * s, t))), colour, t); };
    size_t shut = 0;
    ui.text(x, y, 15 * s, kDim, "Region of Mars");
    for (size_t i = 0; i < all.size(); i++) {
        const bool open = settings.open(i);
        shut += !open;
        menuButton(ui, {x + float(i) * (bw + gap), y + 23 * s, bw, 34 * s}, all[i].name, Region0 + int(i), chosen == int(i), 15 * s, mine && (open || free));
    }
    const RegionType& r = all[size_t(std::clamp(chosen, 0, int(all.size()) - 1))];
    line(y + 63 * s, kText, r.about);
    if (mine && shut && free) line(y + 82 * s, kAccent, "You may open another region: click the one you want");
    else if (mine && shut && !chosen) line(y + 82 * s, kDim, "A first city opens another region, a first launch one more. You choose which");
    else line(y + 82 * s, kDim, r.opening);
}
void Game::regionAdvice() { if (sim_.region()) say(sim_.data().regions[sim_.region()].name + ": " + sim_.data().regions[sim_.region()].opening); }
void Game::pickRegion(int i) {
    if (size_t(i) >= sim_.data().regions.size()) return;
    if (!settings.open(size_t(i))) {
        if (!settings.toOpen()) return;
        settings.regions |= 1u << (i - 1);
        keepSettings();
        hear(Sound::Win, 0.6f);
    }
    setup_.region = i;
    if (net_) { MatchSetup m = net_->setup(); m.region = u8(i); net_->change(m); }
}
void Game::drawScreen(UiCanvas& ui) {
    if (screen_ != Screen::Start && screen_ != Screen::End) { drawMenu(ui); return; }
    const float more = landingOn ? 44.f : 0.f; // room for the choice where to begin
    const float s = std::min(uiScale(), std::min(size_.x / 660, size_.y / (screen_ == Screen::Start ? 632 + more : 470))), w = 620 * s, in = 26 * s;
    const MatchParams& m = sim_.data().match;
    buttons_.clear(); infoRect_ = {}; // only this panel answers
    panels_.push_back({0, 0, size_.x, size_.y});
    ui.rect(0, 0, size_.x, size_.y, rgba(0x080504, 0.55f));
    const auto button = [&](float x, float y, float bw, float bh, const std::string& t, int action, bool on, float size) {
        const bool over = mouse_.x >= x && mouse_.x < x + bw && mouse_.y >= y && mouse_.y < y + bh;
        ui.button(x, y, bw, bh, s, on ? rgba(0x1f7a62, 0.96f) : rgba(0xffffff, 0.09f), over);
        ui.text(x + (bw - ui.textWidth(size, t)) / 2, y + (bh - size * 1.25f) / 2, size, kText, t);
        buttons_.push_back({{x, y, bw, bh}, action});
    };
    const auto goals = [&](float x, float y) {
        const std::string t[3] = {num(m.people) + " people live in your colony", "You make air for Mars: like one atmosphere plant in " + num(m.terraform) + " minutes. Greenhouses and plants help", "You hold all " + num(i64(sim_.sites().size())) + " key sites for " + minutes(m.holdTicks) + " (park rovers there, from the " + sim_.data().ages[size_t(m.siteAge)].name + " age on)"};
        static const int icons[3] = {IPeople, IPlanet, IFlag};
        for (int i = 0; i < 3; i++) { ui.icon(icons[i], x, y + float(i) * 25 * s, 20 * s); ui.text(x + 29 * s, y + float(i) * 25 * s + 1.5f * s, 14.5f * s, kText, word(t[i])); }
    };
    if (screen_ == Screen::Start) {
        const float h = (606 + more) * s, x = (size_.x - w) / 2;
        float y = (size_.y - h) / 2;
        ui.panel(x, y, w, h, s, 0.97f, rgba(0xe08a50));
        ui.text(x + in, y + 20 * s, 32 * s, kText, "Red Frontier");
        drawSpeaker(ui, x + w - in - 10 * s, y + 38 * s, s);
        ui.text(x + in, y + 64 * s, 15 * s, kDim, setup_.rivals ? "Build a colony on Mars. The first to reach one of these goals wins:" : "Build a colony on Mars, chapter by chapter. Milestones on the way:");
        goals(x + in, y + 92 * s);
        ui.text(x + in, y + 190 * s, 15 * s, kDim, "Map");
        button(x + in + 60 * s, y + 182 * s, 36 * s, 34 * s, "-", MapLess, false, 18 * s);
        const std::string map = num(i64(setup_.seed));
        ui.text(x + in + 150 * s - ui.textWidth(18 * s, map) / 2, y + 188 * s, 18 * s, kText, map);
        button(x + in + 204 * s, y + 182 * s, 36 * s, 34 * s, "+", MapMore, false, 18 * s);
        button(x + in + 252 * s, y + 182 * s, 130 * s, 34 * s, "Random map", MapRandom, false, 14.5f * s);
        drawRegions(ui, x + in, y + 230 * s, w - 2 * in, s, setup_.region, true);
        y += 112 * s;
        ui.text(x + in, y + 240 * s, 15 * s, kDim, "Computer rivals");
        const float gap = 8 * s, r4 = (w - 2 * in - 3 * gap) / 4, r3 = (w - 2 * in - 2 * gap) / 3;
        for (int i = 0; i < 4; i++) button(x + in + float(i) * (r4 + gap), y + 263 * s, r4, 36 * s, i ? num(i) : "None", Rivals + i, setup_.rivals == i, 16 * s);
        ui.text(x + in, y + 316 * s, 15 * s, setup_.rivals ? kDim : rgba(0xcdb9ab, 0.4f), "Difficulty");
        for (int i = 0; i < int(m.levels.size()) && i < 3; i++) button(x + in + float(i) * (r3 + gap), y + 339 * s, r3, 36 * s, m.levels[size_t(i)].name, Level + i, setup_.level == i && setup_.rivals, 16 * s);
        ui.text(x + in, y + 383 * s, 13.5f * s, kDim, setup_.rivals ? m.levels[size_t(setup_.level)].about + ". Rivals follow the same rules as you." : "No rivals: the story of your colony, in your own time. Nobody wins, nobody ends it.");
        if (landingOn) {
            ui.text(x + in, y + 424 * s, 15 * s, kDim, "Begin");
            static const char* const from[] = {"On Earth", "At the landing", "On Mars"}; // the first match tells the whole story
            for (int i = 0; i < 3; i++) button(x + in + (70 + float(i) * 142) * s, y + 416 * s, 134 * s, 34 * s, from[i], FromEarth + i, settings.beginning == 2 - i, 15 * s);
        }
        button(x + in, y + (422 + more) * s, 130 * s, 46 * s, "Back", Back, false, 17 * s);
        button(x + in + 138 * s, y + (422 + more) * s, w - 2 * in - 138 * s, 46 * s, "Start", Begin, true, 20 * s);
        return;
    }
    const Result& res = sim_.result();
    const bool won = res.winner == me_ && sim_.contest(), over = res.how != Win::None && sim_.contest();
    const float h = (230 + 27 * float(sim_.players())) * s, x = (size_.x - w) / 2, y = (size_.y - h) / 2;
    const std::string who = over && res.winner < 4 ? colonyName(res.winner) : "";
    std::string why = "Everyone in your colony has died, and no more help can come.";
    if (over) switch (res.how) {
        case Win::People: why = (won ? "You have " : who + " has ") + num(m.people) + " people."; break;
        case Win::Terraform: why = (won ? "You have" : who + " has") + " made a full share of the air of Mars."; break;
        case Win::Sites: why = (won ? "You held" : who + " held") + " every key site for " + minutes(m.holdTicks) + "."; break;
        case Win::Last: why = won ? "Yours is the last colony left on Mars." : who + " is the last colony left on Mars."; break;
        default: break;
    }
    std::string next;
    if (won && sim_.data().climate.on()) next = sim_.air() < 1000 ? "Keep playing, and Mars goes on turning green." : "Keep playing: the base becomes a city, and a new age can begin.";
    ui.panel(x, y, w, h, s, 0.97f, won ? kAccent : rgba(0xff6a55));
    if (won) ui.icon(ICup, x + in, y + 18 * s, 52 * s);
    const float tx = x + in + (won ? 66 * s : 0);
    ui.text(tx, y + 18 * s, 32 * s, won ? kAccent : rgba(0xff8a70), won ? "Victory" : over ? "Defeat" : "Your colony is lost");
    ui.text(tx, y + 59 * s, 15 * s, kText, why);
    ui.text(tx, y + 80 * s, 13.5f * s, kDim, next);
    endFits_ = tx + std::max(ui.textWidth(15 * s, why), ui.textWidth(13.5f * s, next)) <= x + w - in / 2;
    const float col[4] = {x + in + 190 * s, x + in + 290 * s, x + in + 400 * s, x + in + 490 * s};
    static const char* const head[4] = {"People", "Share of air", "Key sites", "Buildings"};
    for (int i = 0; i < 4; i++) ui.text(col[i], y + 115 * s, 13 * s, kDim, head[i]);
    ui.rect(x + in, y + 107 * s, w - 2 * in, std::max(1.f, s), rgba(0xffe9d8, 0.12f));
    ui.text(x + in, y + 115 * s, 13 * s, kDim, "After " + num(sim_.tick() / (60 * kTicksPerSecond)) + " min");
    for (size_t p = 0; p < sim_.players(); p++) {
        const Colony& c = sim_.colony(u8(p));
        const float ry = y + 137 * s + 27 * s * float(p);
        i32 held = 0; int stand = 0;
        for (const KeySite& k : sim_.sites()) held += k.owner == p;
        for (const Building& b : sim_.buildings()) stand += b.owner == p && b.done;
        ui.rect(x + in, ry + 4 * s, 11 * s, 11 * s, rgba(kTeamUi[p]));
        ui.text(x + in + 19 * s, ry, 15.5f * s, over && res.winner == p ? kAccent : kText, colonyName(u8(p)) + (c.out ? " (lost)" : ""));
        const std::string v[4] = {num(c.people), num(std::min<i64>(100, c.terraform * 100 / std::max<i64>(1, m.terraform * kSupply))) + "%", num(held), num(stand)};
        for (int i = 0; i < 4; i++) ui.text(col[i], ry, 15.5f * s, kText, v[i]);
    }
    const float bw = (w - 2 * in - 16 * s) / 3, by = y + h - 62 * s;
    button(x + in, by, bw, 38 * s, net_ ? "Main menu" : "Play again", Again, true, 16 * s);
    button(x + in + bw + 8 * s, by, bw, 38 * s, sim_.colony(me_).out ? sim_.players() > 1 ? "Watch the others" : "Look around" : "Keep playing", KeepPlaying, false, 16 * s);
    button(x + in + 2 * (bw + 8 * s), by, bw, 38 * s, "Quit", Leave, false, 16 * s);
}
} // namespace rf

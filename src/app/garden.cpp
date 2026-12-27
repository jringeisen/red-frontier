// Planting, the air meter, the news of the climate, and what the picture is told of plants and weather.
#include "app/game.h"
#include <algorithm>
#include <cmath>
#include <glm/gtc/constants.hpp>

namespace rf {
static const uint32_t kPanel = rgba(0x120d0b, 0.78f), kText = rgba(0xf6ece4), kDim = rgba(0xcdb9ab), kBad = rgba(0xff8a70);
static const char* const kPlants[kPlantKinds] = {"", "Moss", "Bushes", "Trees"};
static std::string num(i64 v) { return std::to_string(v); }
static std::string percent(i32 perMille) { return num(perMille / 10) + (perMille < 1000 ? "." + num(perMille % 10) : "") + "%"; }
static Stage stageOf(int kind) { return Stage(SMoss + kind - Moss); }
static glm::vec2 squareAt(i32 i) { return (glm::vec2(i % Sim::kFog, i / Sim::kFog) + 0.5f) * float(Sim::kFogCell) / float(kMetre); }

// ---- planting -----------------------------------------------------------------------
void Game::startPlanting(u8 kind) {
    if (!sim_.data().climate.on() || !sim_.stage(stageOf(kind))) { hear(Sound::Refuse, 0.6f); return; } // the hint above the row says why
    placing_ = 0; keys2_ = false; stroke_ = false;
    planting_ = planting_ == kind ? 0 : kind;
}
void Game::nextPlant() { // V: moss, bushes, trees, none
    if (!sim_.data().climate.on()) return;
    const u8 next = u8((planting_ + 1) % kPlantKinds);
    if (next && (next == Moss || sim_.stage(stageOf(next)))) startPlanting(next); else planting_ = 0;
}
bool Game::plantTarget(Vec2i& at) const {
    glm::vec3 hit;
    if (!planting_ || mouse_.x < 0 || overPanel(mouse_) || !cam_.pickGround(mouse_, ground_, hit)) return false;
    at = toSim(glm::clamp(glm::vec2(hit.x, hit.z), glm::vec2(1), glm::vec2(Ground::kQuads - 1)));
    return true;
}
void Game::beginField() {
    Vec2i at;
    if (!plantTarget(at)) return;
    corner_ = cornerTo_ = at; stroke_ = true; field_ = {}; fieldAt_ = ~0u;
    followField();
}
void Game::followField() {
    if (!stroke_ || !planting_) return;
    Vec2i at = cornerTo_;
    plantTarget(at); // over a panel or the sky it stays where it was
    const bool same = Sim::squareOf(at) == Sim::squareOf(cornerTo_);
    cornerTo_ = at;
    if (same && fieldAt_ == sim_.tick()) return; // at most 20 times a second, and when another square is reached
    fieldAt_ = sim_.tick();
    std::vector<i32> waiting; Amounts owed{};
    for (const Seed& s : seeds_) { waiting.push_back(s.square); for (size_t r = 0; r < kResources; r++) owed[r] += sim_.data().climate.plants[s.kind].cost[r]; }
    field_ = Field::plan(sim_, me_, planting_, corner_, cornerTo_, cam_.yaw, waiting, owed);
}
void Game::endField() {
    if (!stroke_) return;
    followField();
    stroke_ = false;
    if (!planting_) return;
    if (!field_.pays) { hear(Sound::Refuse, 0.6f); return; } // the reason was shown at the cursor
    for (size_t i = 0; i < field_.pays; i++) seeds_.push_back({planting_, field_.open[i]});
    hear(Sound::Place, 0.5f);
    if (!mod(SDL_KMOD_SHIFT)) planting_ = 0;
}
// A host takes no more than 60 orders of one player in a turn, and drops the rest. A computer that has fallen behind sends many
// steps' worth at once, so in a shared match the next squares wait until the last ones are back; 20 orders are left for rovers.
void Game::sow() {
    if (!net_) sownOut_ = 0;
    if (seeds_.empty() || sownAt_ == sim_.tick()) return;
    if (sownOut_ && sim_.tick() - sownAt_ < 5 * kTicksPerSecond) return; // later than that they are lost: once more
    sownAt_ = sim_.tick(); sownOut_ = 0;
    const size_t most = net_ ? 40 : 20;
    std::vector<Seed> rest;
    for (const Seed& s : seeds_) {
        Command c;
        c.type = CommandType::Plant; c.building = s.kind;
        c.target = {s.square % Sim::kFog * Sim::kFogCell + Sim::kFogCell / 2, s.square / Sim::kFog * Sim::kFogCell + Sim::kFogCell / 2};
        if (sownOut_ >= most) { rest.push_back(s); continue; }
        if (sim_.canPlant(me_, s.kind, c.target) != Placing::Ok) continue; // something may have come up there since
        sownOut_++;
        if (net_) rest.push_back(s);
        issue(c);
    }
    seeds_ = std::move(rest);
}
void Game::sown(const Command& c) {
    const auto end = seeds_.begin() + std::ptrdiff_t(std::min(sownOut_, seeds_.size()));
    const auto it = std::find_if(seeds_.begin(), end, [&](const Seed& s) { return s.kind == c.building && s.square == Sim::squareOf(c.target); });
    if (it != end) { seeds_.erase(it); sownOut_--; }
}
void Game::drawPlanting(Renderer& r) {
    const glm::vec3 good(0.25f, 1.2f, 0.75f), wrong(1.5f, 0.22f, 0.12f), poor(1.3f, 0.75f, 0.2f);
    const auto box = [&](i32 square, glm::vec3 color, float alpha, float half) {
        const glm::vec2 c = squareAt(square);
        const glm::vec3 p(c.x, ground_.height(c.x, c.y), c.y);
        if (cam_.visible(p, 8)) outline(r.decals, c, half, std::max(0.25f, 2.5f * density_ / cam_.pixelsPerMetre(p)), glm::vec4(color, alpha));
    };
    for (const Seed& s : seeds_) box(s.square, good, 0.5f, 3.4f);
    Vec2i at;
    if (!stroke_) { if (plantTarget(at)) box(Sim::squareOf(at), sim_.canPlant(me_, planting_, at) == Placing::Ok ? good : wrong, 0.9f, 3.9f); return; }
    if (field_.squares <= 1) { box(Sim::squareOf(cornerTo_), field_.pays ? good : wrong, 0.9f, 3.9f); return; }
    for (size_t i = 0; i < field_.open.size(); i++) box(field_.open[i], i < field_.pays ? good : poor, i < field_.pays ? 0.8f : 0.5f, 3.4f);
    // The rectangle itself
    const glm::vec2 a = toMetres(corner_), b = toMetres(cornerTo_), u(std::cos(cam_.yaw), std::sin(cam_.yaw)), along = u * glm::dot(b - a, u), q[4] = {a, a + along, b, b - along};
    const glm::vec2 m = (a + b) * 0.5f;
    const float wide = std::max(0.3f, 3 * density_ / cam_.pixelsPerMetre({m.x, ground_.height(m.x, m.y), m.y}));
    for (int i = 0; i < 4; i++) strip(r.decals, q[i], q[(i + 1) % 4], wide, glm::vec4(field_.pays ? glm::vec3(0.9f, 1.1f, 1.0f) : wrong, 0.8f));
}

// ---- interface ------------------------------------------------------------------------
void Game::plantGlyph(UiCanvas& ui, int kind, float x, float y, float size, float alpha) const { // x, y: top left. 4: a rain cloud
    const float s = size / 24;
    const auto dot = [&](float cx, float cy, float r, uint32_t c) { disc(ui, {x + cx * s, y + cy * s}, r * s, rgba(c, alpha)); };
    if (kind == Moss) { for (int i = 0; i < 5; i++) dot(4 + 4 * float(i), i % 2 ? 16.f : 18.5f, i % 2 ? 4.f : 3.4f, i % 2 ? 0x8fd05a : 0x6fae45); }
    else if (kind == Bushes) { dot(7, 15, 5.5f, 0x5a9a3c); dot(17, 15, 5.5f, 0x5a9a3c); dot(12, 11, 7, 0x86c653); dot(10, 9, 2, 0xb8e986); }
    else if (kind == Trees) { ui.rect(x + 10.5f * s, y + 13 * s, 3 * s, 10 * s, rgba(0xa9794f, alpha)); dot(12, 8, 7.5f, 0x4f9a48); dot(7, 12, 4.5f, 0x4f9a48); dot(17, 12, 4.5f, 0x4f9a48); dot(10, 6, 3, 0x8fd07a); }
    else { dot(7, 11, 5, 0xbfd4e6); dot(17, 11, 5, 0xbfd4e6); dot(12, 8, 6.5f, 0xd9e7f2); for (int i = 0; i < 3; i++) ui.line({x + (7.5f + 5 * float(i)) * s, y + 17 * s}, {x + (6 + 5 * float(i)) * s, y + 22 * s}, 1.8f * s, rgba(0x73daff, alpha)); }
}
// The air of the planet and what may be planted, above the build menu. Returns the height used.
float Game::drawGarden(UiCanvas& ui, float x, float bottom, float w) {
    const ClimateParams& k = sim_.data().climate;
    if (!k.on() || (!sim_.colony(me_).age && !sim_.stage(SMoss))) return 0;
    const float s = uiScale(), gap = 6 * s, line = 28 * s, row = sim_.stage(SMoss) ? 34 * s : 0, h = line + row, y = bottom - gap - h;
    const auto inside = [&](const Rect& q) { return mouse_.x >= q.x && mouse_.x < q.x + q.w && mouse_.y >= q.y && mouse_.y < q.y + q.h; };
    ui.rect(x, y, w, h, kPanel);
    ui.rect(x, y, w, 2 * s, rgba(0x73daff, 0.6f));
    panels_.push_back({x, y, w, h});
    // How far to the next change
    static const char* const brings[kStages] = {"moss", "bushes", "trees", "clouds", "rain", "thunderstorms"};
    const i32 air = sim_.air();
    int next = -1; i32 before = 0;
    for (int i = 0; i < kStages; i++) {
        if (sim_.stage(Stage(i))) before = std::max(before, k.at[size_t(i)]);
        else if (next < 0 || k.at[size_t(i)] < k.at[size_t(next)]) next = i;
    }
    const i32 goal = next < 0 ? 1000 : k.at[size_t(next)];
    ui.icon(28, x + 8 * s, y + 6 * s, 18 * s);
    const float tx = x + 31 * s, ex = tx + ui.text(tx, y + 7 * s, 14 * s, kText, "Air " + percent(air)) + 10 * s;
    const std::string what = next < 0 ? air < 1000 ? "Breathable at 100%" : "Breathable" : std::string(brings[next]) + " at " + percent(goal);
    const float ww = ui.textWidth(13 * s, what), bx = std::max(ex, x + 100 * s), bw = x + w - 38 * s - ww - bx;
    ui.rect(bx, y + 12 * s, bw, 6 * s, rgba(0xffffff, 0.13f));
    ui.rect(bx, y + 12 * s, bw * std::clamp(float(air - before) / float(std::max(1, goal - before)), 0.f, 1.f), 6 * s, rgba(0x73daff));
    ui.text(bx + bw + 8 * s, y + 7.5f * s, 13 * s, kDim, what);
    infoDot(ui, x + w - 15 * s, y + 15 * s, InfoAir, 0.85f);
    if (row <= 0) return h + gap;
    const float cw = w / 3;
    for (int kind = Moss; kind < kPlantKinds; kind++) {
        const PlantType& t = k.plants[size_t(kind)];
        const Rect q{x + float(kind - Moss) * cw, y + line, cw, row};
        const bool can = sim_.stage(stageOf(kind));
        bool pay = can;
        for (size_t r = 0; r < kResources; r++) pay = pay && sim_.colony(me_).whole(Resource(r)) >= t.cost[r];
        if (planting_ == kind) ui.rect(q.x + 2 * s, q.y, cw - 4 * s, row - 3 * s, rgba(0x7dffd0, 0.24f));
        else if (can) ui.rect(q.x + 2 * s, q.y, cw - 4 * s, row - 3 * s, rgba(0xffffff, inside(q) ? 0.13f : 0.06f));
        plantGlyph(ui, kind, q.x + 6 * s, q.y + 4 * s, 22 * s, pay ? 1.f : 0.45f);
        float cx = q.x + 32 * s;
        cx += ui.text(cx, q.y + 7.5f * s, 13.5f * s, pay ? kText : kDim, kPlants[kind]) + 8 * s;
        if (!can && cw > 125 * s) ui.text(cx, q.y + 8 * s, 12 * s, kDim, "at " + percent(k.at[size_t(stageOf(kind))]));
        else if (can && cw > 150 * s) for (size_t r = 0; r < kResources; r++) if (t.cost[r]) { ui.icon(7 + int(r), cx, q.y + 7 * s, 16 * s); cx += 17 * s + ui.text(cx + 17 * s, q.y + 8.5f * s, 12.5f * s, sim_.colony(me_).whole(Resource(r)) >= t.cost[r] ? kDim : kBad, num(t.cost[r])) + 5 * s; }
        buttons_.push_back({q, PlantKind0 + kind});
        infoDot(ui, q.x + cw - 14 * s, q.y + 15 * s, InfoAir + kind, 0.8f);
    }
    return h + gap;
}
std::string Game::gardenHint() const {
    const auto costs = [&](int kind) { const auto& c = sim_.data().climate.plants[size_t(kind)].cost; return num(c[Ice]) + " ice and " + num(c[Regolith]) + " regolith a square"; };
    if (const int over = buttonAt(mouse_) - PlantKind0; over >= Moss && over < kPlantKinds) return std::string(kPlants[over]) + (sim_.stage(stageOf(over)) ? ": " + costs(over) : (over == Moss ? " needs more air: " : " need more air: ") + percent(sim_.data().climate.at[size_t(stageOf(over))]));
    return planting_ ? std::string(kPlants[planting_]) + ": click, or drag over an area · Shift: go on · Esc cancels" : "";
}
std::string Game::plantNote(bool& bad) const { // at the cursor
    Vec2i at;
    bad = true;
    if (!planting_ || (!stroke_ && !plantTarget(at))) return "";
    const auto& cost = sim_.data().climate.plants[planting_].cost;
    static const char* const names[kResources] = {"ice", "regolith", "metals"};
    const auto lack = [](Placing p) { return p >= Placing::Ice && p <= Placing::Metals; };
    const auto why = [&](Placing p) { const size_t r = size_t(p) - size_t(Placing::Ice); return lack(p) ? "Needs " + num(cost[r]) + " " + names[r] : refusal(p); };
    if (!stroke_) return why(sim_.canPlant(me_, planting_, at));
    if (!field_.pays) return why(field_.why);
    if (field_.squares <= 1) return "";
    const i64 n = i64(field_.pays);
    if (field_.pays < field_.open.size()) return "Enough " + std::string(names[size_t(field_.why) - size_t(Placing::Ice)]) + " for " + num(n) + " of " + num(i64(field_.open.size())) + " squares";
    bad = false;
    std::string s = num(n) + (n == 1 ? " square" : " squares");
    for (size_t r = 0, k = 0; r < kResources; r++) if (cost[r]) s += (k++ ? ", " : ": ") + num(n * cost[r]) + " " + names[r];
    return s;
}
std::string Game::refusal(Placing p) const {
    switch (p) {
    case Placing::Ok: return "";
    case Placing::Outside: return "Outside the map";
    case Placing::Occupied: return "No room to grow here";
    case Placing::OnDeposit: return "Too close to a deposit";
    case Placing::Unseen: return "Nobody has been there yet: send a rover to look";
    case Placing::ThinAir: return "The air is still too thin";
    case Placing::Planted: return "Something grows here already";
    case Placing::TooFarOut: return "Too far: plants need one of your buildings within " + num(sim_.data().climate.reach / kMetre) + " m";
    case Placing::Ice: return "Not enough ice";
    case Placing::Regolith: return "Not enough regolith";
    default: return "Nothing can be planted here";
    }
}

void Game::climateEvent(const Event& e) {
    const auto seconds = num(sim_.data().climate.warning / kTicksPerSecond) + " seconds";
    if (e.type == EventType::StageReached) {
        static const char* const news[kStages] = {"The air is thick enough for moss: plant it from the row above the build menu", "Bushes can grow now", "Trees can grow now", "The first clouds drift over Mars", "The air holds water now: rain is on its way", "The air is thick enough for thunderstorms"};
        say(news[e.object % kStages]);
    } else if (e.type == EventType::RainSoon) say((e.detail ? "A thunderstorm arrives in " : "Rain in ") + seconds, e.detail);
    else if (e.type == EventType::RainBegan) say(std::string(e.object ? "The first rain on Mars! " : e.detail ? "Thunderstorm: " : "Rain: ") + (e.detail ? "Solar fields are dim and work outside is slower" : e.object ? "Plants grow faster now" : "plants grow faster, solar fields give a little less"), e.detail);
    else if (e.type == EventType::RainOver) say("The rain is over");
    else if (e.type == EventType::WaterCame) say(e.object ? "Rain runs together into the first rivers. Rovers can drive through them, but slowly" : "Lakes are filling in the low ground. A water pump beside one never runs dry");
}

Game::Card Game::climateCard(int topic) const {
    const ClimateParams& k = sim_.data().climate;
    if (!k.on()) return {};
    const auto when = [&](Stage s) { return percent(k.at[s]); };
    if (topic == InfoAir) return {"Air of Mars", "The whole planet", "Everybody breathes life into the same air: greenhouses a little, plants outdoors more, atmosphere plants most. The thicker it gets, the more can live in it, and it goes on after the match is won.", 28,
        {"Moss from " + when(SMoss) + ", bushes from " + when(SBushes) + ", trees from " + when(STrees), "Grass comes up by itself from " + percent(k.grass.from) + ", first on low ground and beside water", "Clouds from " + when(SClouds) + ", rain from " + when(SRain) + ", thunderstorms from " + when(SThunder),
         sim_.hasWater() && sim_.waterFallen() ? "Rain has filled the lakes and rivers to " + percent(sim_.waterShare()) : "Rain will gather in lakes and rivers, and pumps can take water from them",
         "Rain makes plants grow faster; solar fields fall to " + num(k.rainSolar) + "%, in a thunderstorm to " + num(k.thunderSolar) + "%", city_.open() ? "It can be breathed: oxygen is free, nobody wears a space suit, and people live in houses" : "At 100% oxygen is free, people take off their space suits, and houses replace the domes", "Dust storms get rarer and weaker", "Your own share is the planet in the list of goals"}, {}};
    const int kind = topic - InfoAir;
    const PlantType& t = k.plants[size_t(kind)];
    static const char* const text[kPlantKinds] = {"", "The first life outdoors. It is cheap, creeps over open ground by itself and prepares the way for bigger plants.", "They follow moss, or start on bare ground. Slower than moss, but each square gives the air twice as much.", "The slowest and the best: nothing outdoors gives more air and oxygen."};
    return {kPlants[kind], "Plant, from " + when(stageOf(kind)) + " air", text[kind], -kind,
        {"Choose it above the build menu, or with V. Click, or drag over an area", "Grown after " + num(t.growTicks / (60 * kTicksPerSecond)) + " to " + num(t.growTicks * 100 / std::max(1, k.nightPct) / (60 * kTicksPerSecond) + 1) + " min, then it spreads", "Needs one of your buildings within " + num(k.reach / kMetre) + " m",
         "100 squares make " + num(t.oxygen) + " oxygen a minute", "Rovers drive over it. A new building clears it", "Dust storms set young plants back"}, t.cost};
}

// ---- the picture -------------------------------------------------------------------------
// Wild grass follows the air and the water, in small steps. True if it changed.
bool Game::growGrass() {
    const GrassParams& p = sim_.data().climate.grass;
    const i32 air = sim_.air() < p.from ? 0 : std::min(sim_.air(), p.full) / 4 * 4 + 1;
    const bool fresh = !grass_.founded();
    if (!fresh && air == grassAir_ && (!air || grassWet_ == sim_.waterNow())) return false;
    if (fresh) grass_.found(sim_.terrain(), sim_.seed(), p);
    if (!fresh && air && !grassAir_) say("Grass is coming up by itself in the best places");
    grassAir_ = air; grassWet_ = sim_.waterNow();
    std::vector<u8> wet;
    if (air && sim_.hasWater() && sim_.climateWet()) {
        wet.assign(size_t(Sim::kFog) * Sim::kFog, 0);
        for (i32 c = 0; c < kCells * kCells; c++) if (const Vec2i q = Terrain::cellCentre(c); sim_.wetAt(q) != Wet::Dry) wet[size_t(Sim::squareOf(q))] = 1;
    }
    static_assert(Grass::kSide == Sim::kFog);
    turf_ = grass_.grown(air ? std::max(sim_.air(), p.from) : 0, wet);
    return true;
}
// Plants out of sight stay as they were last seen.
void Game::seePlants() {
    const auto& now = sim_.plants();
    const bool fresh = plantsSeen_.size() != now.size();
    if (!fresh && sim_.tick() % 40) return;
    if (fresh) plantsSeen_.assign(now.size(), {});
    if (now.empty()) return;
    if (growGrass()) mapStale_ = true;
    u64 h = 11 + u64(grassAir_) * 7919;
    for (u8 n : grassWet_.lake) h = h * 31 + n;
    for (u8 n : grassWet_.river) h = h * 31 + n;
    const bool all = !sim_.isMatch();
    for (size_t i = 0; i < now.size(); i++) {
        if (all || (sim_.sightMap(me_)[i] & (fresh ? Sim::Explored : Sim::Visible))) plantsSeen_[i] = now[i];
        if (const Plant& p = plantsSeen_[i]; p.kind) h = (h ^ (u64(i) << 8 | u64(p.kind) << 5 | u64(p.growth / 16))) * 0x100000001b3ull;
    }
    if (h != greenFor_) mapStale_ = true;
    greenFor_ = h;
}
float Game::leafy(glm::vec2 at) const {
    if (plantsSeen_.empty() || at.x < 0 || at.y < 0 || at.x >= Ground::kQuads || at.y >= Ground::kQuads) return 0;
    const Plant& p = plantsSeen_[size_t(Sim::squareOf(toSim(at)))];
    const float wild = turf_.empty() ? 0 : float(turf_[size_t(Sim::squareOf(toSim(at)))]) / 255;
    return std::max(wild, p.kind ? float(p.growth) / 255 : 0);
}
// Lakes and rivers. Working out a new surface takes a while, so several rises are shown together.
void Game::drawWater(Renderer& r) {
    const bool none = voyage_ || !sim_.hasWater();
    if (wetSent_ && (none || wetShown_ == sim_.waterNow() || (wetAge_ < 2.5f && !wetShown_.lake.empty()))) return;
    const WaterState now = none ? WaterState{} : sim_.waterNow();
    wetShown_ = now; wetSent_ = true; wetAge_ = 0; pipesFor_ = 0; mapStale_ = true;
    const auto some = [](const std::vector<u8>& v) { return std::any_of(v.begin(), v.end(), [](u8 n) { return n > 0; }); };
    if (none || (!some(now.lake) && !some(now.river))) { r.setWater({}, {}); return; }
    const WaterPlan& plan = sim_.waterPlan();
    static_assert(i32(Renderer::kWaterSide) == kCells);
    std::vector<float> top(size_t(kCells) * kCells, Renderer::kDry);
    for (size_t l = 0; l < plan.lakes().size(); l++) {
        const float y = float(plan.level(now, l)) / float(kMetre);
        for (i32 c : plan.lakes()[l].cells) if (plan.lakeRise(c) <= now.lake[l]) top[size_t(c)] = y;
    }
    std::vector<Stream> streams;
    for (size_t i = 0; i < plan.rivers().size(); i++) {
        const auto [a, b] = plan.shown(now, i);
        Stream s;
        for (size_t k = a; k < b; k++) { const RiverPoint& p = plan.rivers()[i].points[k]; const glm::vec2 m = toMetres(p.pos); s.points.push_back({m.x, float(p.surface) / float(kMetre), m.y, float(plan.width(now, i, k)) / float(kMetre)}); }
        streams.push_back(std::move(s));
    }
    r.setWater(std::move(top), std::move(streams));
}
void Game::drawLiving(Renderer& r) {
    if (!ownLiving) return;
    drawnOn_ = &r;
    r.climate = {};
    if (!livingFor_) wetSent_ = false;
    drawWater(r);
    if (!livingFor_) r.snapClimate(); // another game: nothing is left of the weather of the last one
    if (voyage_ || !sim_.data().climate.on()) { if (!livingFor_) { r.setPlants({}); livingFor_ = 1; } return; } // not there yet
    const float rain = float(sim_.rain()) / 1000;
    r.climate = {greenShare(), float(sim_.cloudiness()) / 1000, rain, sim_.thunder() ? rain : 0};
    // Plants, and where none may stand: buildings, pipes and deposits
    u64 h = greenFor_;
    const auto mix = [&](u64 v) { h = (h ^ v) * 0x100000001b3ull; };
    for (const Building& b : shown_) mix(u64(b.id) << 32 | b.pipeTo);
    for (const Deposit& d : sim_.deposits()) mix(d.amount > 0);
    if ((h |= 1) == livingFor_) return;
    livingFor_ = h;
    std::vector<PlantCell> cells(plantsSeen_.size());
    for (size_t i = 0; i < cells.size(); i++) cells[i] = {plantsSeen_[i].kind, plantsSeen_[i].growth, i < turf_.size() ? turf_[i] : u8(0)};
    std::vector<glm::vec4> built;
    const auto keep = [&](glm::vec2 c, float half) { built.push_back({c.x - half, c.y - half, c.x + half, c.y + half}); };
    for (const Building& b : shown_) {
        const glm::vec2 c = toMetres(b.pos);
        keep(c, float(sim_.typeOf(b).size) * float(kCellSize) / float(kMetre) / 2 + 1.5f);
        if (const Building* o = shown(b.pipeTo)) { const glm::vec2 e = toMetres(o->pos); const int n = int(glm::length(e - c) / 3) + 1; for (int i = 1; i < n; i++) keep(glm::mix(c, e, float(i) / float(n)), 1.6f); }
    }
    for (const Deposit& d : sim_.deposits()) if (d.amount > 0) keep(toMetres(d.pos), 5);
    r.setPlants(std::move(cells), std::move(built));
}
} // namespace rf

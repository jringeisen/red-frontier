// Planting, the air meter, the news of the climate, and what the picture is told of plants and weather.
#include "app/game.h"
#include <algorithm>
#include <cmath>
#include <glm/gtc/constants.hpp>

namespace rf {
static const uint32_t kText = rgba(0xf6ece4), kDim = rgba(0xdacabf);
static const char* const kPlants[kPlantKinds] = {"", "Moss", "Bushes", "Trees"};
static std::string num(i64 v) { return std::to_string(v); }
static std::string percent(i32 perMille) { return num(perMille / 10) + (perMille < 1000 ? "." + num(perMille % 10) : "") + "%"; }
static Stage stageOf(int kind) { return Stage(SMoss + kind - Moss); }
static glm::vec2 squareAt(i32 i) { return (glm::vec2(i % Sim::kFog, i / Sim::kFog) + 0.5f) * float(Sim::kFogCell) / float(kMetre); }

// ---- planting -----------------------------------------------------------------------
void Game::startPlanting(u8 kind) {
    if (kind >= kPlantKinds ? !sim_.breathable() : !sim_.data().climate.on() || !sim_.stage(stageOf(kind))) { hear(Sound::Refuse, 0.6f); return; } // the hint above the row says why
    placing_ = 0; keys2_ = false; stroke_ = false;
    planting_ = planting_ == kind ? 0 : kind;
}
void Game::nextPlant() { // V: moss, bushes, trees, none
    if (!sim_.data().climate.on()) return;
    const u8 next = planting_ >= kPlantKinds ? u8(Moss) : u8((planting_ + 1) % kPlantKinds);
    if (next && (next == Moss || sim_.stage(stageOf(next)))) startPlanting(next); else planting_ = 0;
}
bool Game::plantTarget(Vec2i& at) const {
    glm::vec3 hit;
    if (!planting_ || mouse_.x < 0 || (!stroke_ && overPanel(mouse_)) || !cam_.pickGround(mouse_, ground_, hit)) return false;
    at = toSim(glm::clamp(glm::vec2(hit.x, hit.z), glm::vec2(1), glm::vec2(Ground::kQuads - 1)));
    return true;
}
const Amounts& Game::toolCost(u8 kind) const {
    static const Amounts free{};
    return kind < kPlantKinds ? sim_.data().climate.plants[kind].cost : kind == kLayRoad ? sim_.data().colony.roadCost : free;
}
Placing Game::canTool(u8 kind, Vec2i at) const { return kind < kPlantKinds ? sim_.canPlant(me_, kind, at) : sim_.canRoad(me_, kind == kLayRoad, at); }
void Game::beginField() {
    Vec2i at;
    if (!plantTarget(at)) return;
    corner_ = cornerTo_ = at; stroke_ = true; field_ = {}; fieldAt_ = ~0u;
    followField();
}
void Game::followField() {
    if (!stroke_ || !planting_) return;
    Vec2i at = cornerTo_;
    plantTarget(at); // over the sky it stays where it was; panels do not stop an area that is being drawn
    const bool same = Sim::squareOf(at) == Sim::squareOf(cornerTo_);
    cornerTo_ = at;
    if (same && fieldAt_ == sim_.tick()) return; // at most 20 times a second, and when another square is reached
    fieldAt_ = sim_.tick();
    std::vector<i32> waiting; Amounts owed{};
    for (const Seed& s : seeds_) { waiting.push_back(s.square); for (size_t r = 0; r < kResources; r++) owed[r] += toolCost(s.kind)[r]; }
    field_ = planting_ >= kPlantKinds ? Field::road(sim_, me_, planting_ == kLayRoad, corner_, cornerTo_, waiting, owed) : Field::plan(sim_, me_, planting_, corner_, cornerTo_, cam_.yaw, waiting, owed);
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
        const bool road = s.kind >= kPlantKinds;
        c.type = road ? CommandType::Road : CommandType::Plant; c.building = road ? u8(s.kind == kLayRoad) : s.kind;
        c.target = {s.square % Sim::kFog * Sim::kFogCell + Sim::kFogCell / 2, s.square / Sim::kFog * Sim::kFogCell + Sim::kFogCell / 2};
        if (sownOut_ >= most) { rest.push_back(s); continue; }
        if (canTool(s.kind, c.target) != Placing::Ok) continue; // something may have come up there since
        sownOut_++;
        if (net_) rest.push_back(s);
        issue(c);
    }
    seeds_ = std::move(rest);
}
void Game::sown(const Command& c) {
    const u8 kind = c.type == CommandType::Road ? c.building ? kLayRoad : kLiftRoad : c.building;
    const auto end = seeds_.begin() + std::ptrdiff_t(std::min(sownOut_, seeds_.size()));
    const auto it = std::find_if(seeds_.begin(), end, [&](const Seed& s) { return s.kind == kind && s.square == Sim::squareOf(c.target); });
    if (it != end) { seeds_.erase(it); sownOut_--; }
}
void Game::drawPlanting(Renderer& r) {
    const glm::vec3 good(0.25f, 1.2f, 0.75f), wrong(1.5f, 0.22f, 0.12f), poor(1.3f, 0.75f, 0.2f);
    const auto box = [&](i32 square, glm::vec3 color, float alpha, float half) {
        const glm::vec2 c = squareAt(square);
        const glm::vec3 p(c.x, ground_.height(c.x, c.y), c.y);
        if (cam_.visible(p, 8)) outline(r.decals, c, glm::vec2(half), std::max(0.25f, 2.5f * density_ / cam_.pixelsPerMetre(p)), glm::vec4(color, alpha));
    };
    for (const Seed& s : seeds_) box(s.square, good, 0.5f, 3.4f);
    Vec2i at;
    if (!stroke_) { if (plantTarget(at)) box(Sim::squareOf(at), canTool(planting_, at) == Placing::Ok ? good : wrong, 0.9f, 3.9f); return; }
    if (field_.squares <= 1) { box(Sim::squareOf(cornerTo_), field_.pays ? good : wrong, 0.9f, 3.9f); return; }
    for (size_t i = 0; i < field_.open.size(); i++) box(field_.open[i], i < field_.pays ? good : poor, i < field_.pays ? 0.8f : 0.5f, 3.4f);
    for (i32 i : field_.shut) box(i, wrong, 0.8f, 3.4f);
    if (planting_ >= kPlantKinds) return;
    // The rectangle itself
    const glm::vec2 a = toMetres(corner_), b = toMetres(cornerTo_), u(std::cos(cam_.yaw), std::sin(cam_.yaw)), along = u * glm::dot(b - a, u), q[4] = {a, a + along, b, b - along};
    const glm::vec2 m = (a + b) * 0.5f;
    const float wide = std::max(0.3f, 3 * density_ / cam_.pixelsPerMetre({m.x, ground_.height(m.x, m.y), m.y}));
    for (int i = 0; i < 4; i++) strip(r.decals, q[i], q[(i + 1) % 4], wide, glm::vec4(field_.pays ? glm::vec3(0.9f, 1.1f, 1.0f) : wrong, 0.8f));
}

// ---- interface ------------------------------------------------------------------------
void Game::plantGlyph(UiCanvas& ui, int kind, float x, float y, float size, float alpha) const { // x, y: top left
    const float s = size / 24;
    const auto dot = [&](float cx, float cy, float r, uint32_t c) { disc(ui, {x + cx * s, y + cy * s}, r * s, rgba(c, alpha)); };
    if (kind == kLayRoad || kind == kLiftRoad) {
        ui.rect(x + 3 * s, y + 2 * s, 18 * s, 20 * s, rgba(0x9a958d, alpha)); ui.rect(x + 6 * s, y + 2 * s, 12 * s, 20 * s, rgba(0x3b3a3d, alpha));
        for (int i = 0; i < 3; i++) ui.rect(x + 11 * s, y + (3.5f + 6.5f * float(i)) * s, 2 * s, 4 * s, rgba(0xf0ead8, alpha));
        if (kind == kLiftRoad) { ui.line({x + 3 * s, y + 3 * s}, {x + 21 * s, y + 21 * s}, 3 * s, rgba(0xff6a4d, alpha)); ui.line({x + 21 * s, y + 3 * s}, {x + 3 * s, y + 21 * s}, 3 * s, rgba(0xff6a4d, alpha)); }
    } else if (kind == Moss) { for (int i = 0; i < 5; i++) dot(4 + 4 * float(i), i % 2 ? 16.f : 18.5f, i % 2 ? 4.f : 3.4f, i % 2 ? 0x8fd05a : 0x6fae45); }
    else if (kind == Bushes) { dot(7, 15, 5.5f, 0x5a9a3c); dot(17, 15, 5.5f, 0x5a9a3c); dot(12, 11, 7, 0x86c653); dot(10, 9, 2, 0xb8e986); }
    else if (kind == Trees) { ui.rect(x + 10.5f * s, y + 13 * s, 3 * s, 10 * s, rgba(0xa9794f, alpha)); dot(12, 8, 7.5f, 0x4f9a48); dot(7, 12, 4.5f, 0x4f9a48); dot(17, 12, 4.5f, 0x4f9a48); dot(10, 6, 3, 0x8fd07a); }
    else if (kind == kRainCloud) { dot(7, 11, 5, 0xbfd4e6); dot(17, 11, 5, 0xbfd4e6); dot(12, 8, 6.5f, 0xd9e7f2); for (int i = 0; i < 3; i++) ui.line({x + (7.5f + 5 * float(i)) * s, y + 17 * s}, {x + (6 + 5 * float(i)) * s, y + 22 * s}, 1.8f * s, rgba(0x73daff, alpha)); }
}
// The air of the planet and what may be planted: one line above the buildings, or beside the button they fold away to.
bool Game::gardenShown() const { return sim_.data().climate.on() && (sim_.colony(me_).age || sim_.stage(SMoss)); }
void Game::drawGarden(UiCanvas& ui, float x, float y, float w) {
    const ClimateParams& k = sim_.data().climate;
    const float s = uiScale(), h = 27 * s, chip = sim_.stage(SMoss) ? 38 * s : 0, end = x + w - float(sim_.breathable() ? 5 : 3) * chip; // in a city also roads: lay, take up
    // How far to the next change
    static const char* const brings[kStages] = {"moss", "bushes", "trees", "clouds", "rain", "thunderstorms"};
    const i32 air = sim_.air();
    int next = -1; i32 before = 0;
    for (int i = 0; i < kStages; i++) {
        if (sim_.stage(Stage(i))) before = std::max(before, k.at[size_t(i)]);
        else if (next < 0 || k.at[size_t(i)] < k.at[size_t(next)]) next = i;
    }
    const i32 goal = next < 0 ? 1000 : k.at[size_t(next)];
    ui.icon(28, x + 7 * s, y + 5 * s, 17 * s);
    const float tx = x + 28 * s, bx = tx + ui.text(tx, y + 6 * s, 13.5f * s, kText, "Air " + percent(air)) + 9 * s;
    const std::string what = next < 0 ? air < 1000 ? "Breathable at 100%" : "Breathable" : std::string(brings[next]) + " at " + percent(goal);
    const float ww = ui.textWidth(12.5f * s, what), bw = end - 34 * s - ww - bx;
    if (bw > 16 * s) {
        ui.box(bx, y + 11 * s, bw, 5 * s, 2.5f * s, rgba(0xffffff, 0.13f), rgba(0xffffff, 0.13f));
        ui.box(bx, y + 11 * s, std::max(5 * s, bw * std::clamp(float(air - before) / float(std::max(1, goal - before)), 0.f, 1.f)), 5 * s, 2.5f * s, rgba(0x9be6ff), rgba(0x4fc0ee));
    }
    if (bw > -4 * s) ui.text(end - 27 * s - ww, y + 6.5f * s, 12.5f * s, kDim, what); // else the card behind the i says it
    infoDot(ui, end - 14 * s, y + 14 * s, InfoAir, 0.75f);
    for (int kind = Moss; chip > 0 && kind < (sim_.breathable() ? kLiftRoad + 1 : int(kPlantKinds)); kind++) {
        const Amounts& cost = toolCost(u8(kind));
        const Rect q{end + float(kind - Moss) * chip, y, chip, h};
        const bool can = kind >= kPlantKinds || sim_.stage(stageOf(kind)), in = mouse_.x >= q.x && mouse_.x < q.x + q.w && mouse_.y >= q.y && mouse_.y < q.y + q.h;
        bool pay = can;
        const bool gift = kind < kPlantKinds && sim_.colony(me_).kits[KSeeds];
        for (size_t r = 0; r < kResources; r++) pay = pay && (gift || sim_.colony(me_).whole(Resource(r)) >= cost[r]);
        ui.button(q.x + s, q.y + 2.5f * s, chip - 2 * s, h - 4 * s, s, planting_ == kind ? rgba(0x7dffd0, 0.30f) : rgba(0xffffff, can ? 0.07f : 0.03f), can && in);
        plantGlyph(ui, kind, q.x + 6 * s, q.y + 3 * s, 21 * s, pay ? 1.f : 0.35f);
        buttons_.push_back({q, PlantKind0 + kind});
        if (kind < kPlantKinds) cornerDot(ui, q, InfoAir + kind, in); // roads have no card: the hint says it all
    }
}
void Game::cornerDot(UiCanvas& ui, const Rect& q, int topic, bool shown) { // the small i of a tile, seen when the mouse is on it
    const float s = uiScale(), reach = 11 * 0.62f * s;
    const glm::vec2 c(q.x + q.w - 7.5f * s, q.y + 8 * s);
    if (shown) infoDot(ui, c.x, c.y, topic, 0.62f); else buttons_.push_back({{c.x - reach, c.y - reach, 2 * reach, 2 * reach}, topic});
}
std::string Game::gardenHint() const {
    const auto costs = [&](int kind) { const auto& c = sim_.data().climate.plants[size_t(kind)].cost; return num(c[Ice]) + " ice and " + num(c[Regolith]) + " regolith a square" + (sim_.colony(me_).kits[KSeeds] ? ". " + num(sim_.colony(me_).kits[KSeeds]) + " squares are free: seedlings from Earth" : std::string()); };
    const std::string road = "Roads: click, or drag from here to there; " + num(sim_.data().colony.roadCost[Regolith]) + " regolith a square · Key L", lift = "Take up roads: click, or drag along them";
    if (const int over = buttonAt(mouse_) - PlantKind0; over == kLayRoad || over == kLiftRoad) return over == kLayRoad ? road : lift;
    if (planting_ >= kPlantKinds && buttonAt(mouse_) <= 0) return planting_ == kLayRoad ? road + " · Shift: go on · Esc cancels" : lift + " · Shift: go on · Esc cancels";
    if (const int over = buttonAt(mouse_) - PlantKind0; over >= Moss && over < kPlantKinds) return std::string(kPlants[over]) + (sim_.stage(stageOf(over)) ? ": " + costs(over) : (over == Moss ? " needs more air: " : " need more air: ") + percent(sim_.data().climate.at[size_t(stageOf(over))]));
    return planting_ && planting_ < kPlantKinds ? std::string(kPlants[planting_]) + ": click, or drag over an area · Shift: go on · Esc cancels" : "";
}
std::string Game::plantNote(bool& bad) const { // at the cursor
    Vec2i at;
    bad = true;
    if (!planting_ || (!stroke_ && !plantTarget(at))) return "";
    const Amounts& cost = toolCost(planting_);
    static const char* const names[kResources] = {"ice", "regolith", "metals"};
    const auto lack = [](Placing p) { return p >= Placing::Ice && p <= Placing::Metals; };
    const auto why = [&](Placing p) { const size_t r = size_t(p) - size_t(Placing::Ice); return lack(p) ? "Needs " + num(cost[r]) + " " + names[r] : planting_ >= kPlantKinds ? roadRefusal(p) : refusal(p); };
    if (!stroke_) { if (canTool(planting_, at) == Placing::Ok) bad = false; return why(canTool(planting_, at)); }
    if (!field_.pays) return why(field_.why);
    if (field_.squares <= 1) return "";
    const i64 n = i64(field_.pays);
    if (field_.pays < field_.open.size()) return "Enough " + std::string(names[size_t(field_.why) - size_t(Placing::Ice)]) + " for " + num(n) + " of " + num(i64(field_.open.size())) + " squares";
    bad = false;
    if (planting_ == kLiftRoad) return "Take up " + num(n) + (n == 1 ? " square" : " squares");
    std::string s = num(n) + (n == 1 ? " square" : " squares");
    const i64 gifts = planting_ < kPlantKinds ? std::min<i64>(n, std::max<i64>(0, i64(sim_.colony(me_).kits[KSeeds]) - i64(seeds_.size()))) : 0;
    if (gifts) s += gifts == n ? ": free" : ", " + num(gifts) + " of them free";
    for (size_t r = 0, k = 0; r < kResources; r++) if (cost[r] && n > gifts) s += (k++ ? ", " : ": ") + num((n - gifts) * cost[r]) + " " + names[r];
    return s;
}
std::string Game::roadRefusal(Placing p) const {
    switch (p) {
    case Placing::Ok: return "";
    case Placing::Outside: return "Outside the map";
    case Placing::Occupied: return "A building stands here";
    case Placing::OnDeposit: return "Too close to a deposit";
    case Placing::Unseen: return "Nobody has been there yet: send a truck to look";
    case Placing::ThinAir: return "Roads need air that can be breathed";
    case Placing::Planted: return "Somebody else's plants grow here";
    case Placing::TooFarOut: return "Too far: roads need one of your buildings within " + num(sim_.data().climate.reach / kMetre) + " m";
    case Placing::RiverBed: return "A river runs here";
    case Placing::LakeBed: return "This is the bed of a lake";
    case Placing::Uneven: return "Too steep, or rocks are in the way";
    case Placing::HasRoad: return "There is a road already";
    case Placing::NoRoad: return "No road of yours here";
    case Placing::KeySite: return "Too close to a key site";
    default: return "No road can lie here";
    }
}
std::string Game::refusal(Placing p) const {
    switch (p) {
    case Placing::Ok: return "";
    case Placing::Outside: return "Outside the map";
    case Placing::Occupied: return "No room to grow here";
    case Placing::HasRoad: return "There is a road here";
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
         "Rain makes plants grow faster; solar fields fall to " + num(k.rainSolar) + "%, in a thunderstorm to " + num(k.thunderSolar) + "%", city_.open() ? "It can be breathed: oxygen is free, nobody wears a space suit, and people live in houses" : "At 100% oxygen is free, space suits come off, houses replace the domes, and the City age can begin", "Dust storms get rarer and weaker", "Your own share is the planet in the list of goals"}, {}};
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
    const bool none = coming() || !sim_.hasWater();
    u64 used = 7; // ground that brooks give way to
    if (!none) {
        const auto mix = [&](u64 v) { used = (used ^ v) * 0x100000001b3ull; };
        for (const Building& b : shown_) mix(u64(b.id) << 32 | u64(b.pipeTo) << 1 | u64(city_.open()));
        for (const Deposit& d : sim_.deposits()) mix(d.amount > 0);
        mix(roadsFor_); mix(fleetsFor_);
    }
    const bool same = none || wetShown_ == sim_.waterNow();
    if (wetSent_ && ((same && used == streamsFor_) || (wetAge_ < 2.5f && !wetShown_.lake.empty()))) return;
    const WaterState now = none ? WaterState{} : sim_.waterNow();
    const auto some = [](const std::vector<u8>& v) { return std::any_of(v.begin(), v.end(), [](u8 n) { return n > 0; }); };
    streamsFor_ = used;
    const WaterPlan& plan = sim_.waterPlan();
    std::vector<Stream> streams;
    if (!none && some(now.river)) {
        if (!brooksFound_) { brooks_ = findBrooks(sim_.terrain(), plan); brooksFound_ = true; }
        streams = streamsOf(plan, now, brooks_, plantFree());
    }
    if (wetSent_ && same && streams == streams_) return; // a new building, but no brook in its way
    streams_ = streams;
    wetShown_ = now; wetSent_ = true; wetAge_ = 0; pipesFor_ = 0; mapStale_ = true;
    if (none || (!some(now.lake) && !some(now.river))) { r.setWater({}, {}); return; }
    static_assert(i32(Renderer::kWaterSide) == kCells);
    r.setWater(lakesOf(plan, now, Renderer::kDry), std::move(streams));
}
void Game::drawLiving(Renderer& r) {
    if (!ownLiving) {                             // made-up plants give way to a city too
        seeRoads();
        if (city_.open() && livingFor_ != roadsFor_) { livingFor_ = roadsFor_; r.clearPlants(plantFree()); }
        return;
    }
    seeRoads();
    drawnOn_ = &r;
    r.climate = {};
    if (!livingFor_) wetSent_ = false;
    drawWater(r);
    if (!livingFor_) r.snapClimate(); // another game: nothing is left of the weather of the last one
    if (coming() || !sim_.data().climate.on()) { if (!livingFor_) { r.setPlants({}); livingFor_ = 1; } return; } // not there yet
    const float rain = float(sim_.rain()) / 1000;
    r.climate = {greenShare(), float(sim_.cloudiness()) / 1000, rain, sim_.thunder() ? rain : 0};
    // Plants, and where none may stand: buildings, pipes and deposits
    u64 h = greenFor_;
    const auto mix = [&](u64 v) { h = (h ^ v) * 0x100000001b3ull; };
    for (const Building& b : shown_) mix(u64(b.id) << 32 | b.pipeTo);
    for (const Deposit& d : sim_.deposits()) mix(d.amount > 0);
    mix(roadsFor_); mix(fleetsFor_);
    if ((h |= 1) == livingFor_) return;
    livingFor_ = h;
    std::vector<PlantCell> cells(plantsSeen_.size());
    for (size_t i = 0; i < cells.size(); i++) cells[i] = {plantsSeen_[i].kind, plantsSeen_[i].growth, i < turf_.size() ? turf_[i] : u8(0)};
    r.setPlants(std::move(cells), plantFree());
}
} // namespace rf

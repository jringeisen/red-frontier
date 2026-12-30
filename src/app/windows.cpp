// The supply ship from Earth on screen: it lands beside the lander at dawn, and one card shows what came, what lies ahead and
// what can be ordered. Between two ships a single line says how long it takes. The rules are in sim/window.cpp.
#include "app/game.h"
#include <algorithm>
#include <cmath>
#include <glm/gtc/constants.hpp>

namespace rf {
enum Icon { IIce = 7, IPeople = 12, IRover = 13, IFood = 19, ISun = 20, IMoon = 21, IStorm = 22, IResearch = 24, IFlag = 27, IReactor = 30, IMeteor = 31, IPlant = 98 }; // IPlant is drawn, not a picture
static const uint32_t kText = rgba(0xf6ece4), kDim = rgba(0xdacabf), kAccent = rgba(0x7dffd0), kWarn = rgba(0xffc861), kBad = rgba(0xff8a70), kEdge = rgba(0xe08a50, 0.55f);
static constexpr float kComes = 9, kStays = 45, kLeaves = 9; // seconds: on its way down, on the ground, on its way up
static std::string num(i64 v) { return std::to_string(v); }
static std::string clock(u32 ticks) { const u32 s = (ticks + kTicksPerSecond - 1) / kTicksPerSecond; return num(s / 60) + (s % 60 < 10 ? ":0" : ":") + num(s % 60); }
static std::string few(i32 n, const char* one, const char* many) { return num(n) + " " + (n == 1 ? one : many); }

static std::string amountText(Offer o, i32 n) {
    switch (o) {
    case OSettlers: return few(n, "settler", "settlers");
    case OReactor: return "Reactor kit";
    case OSurvey: return "Survey";
    case OCrews: return "Storm crews";
    case OSeeds: return "Seedlings for " + few(n, "square", "squares");
    case OMetals: return num(n) + " metals";
    default: return "Guest scientists";
    }
}
static int signOf(u8 forecast) { static const int k[kForecasts] = {ISun, IStorm, IMeteor, IMoon, IFood}; return k[forecast % kForecasts]; }
static int signOf(Offer o) { static const int k[kOffers] = {IPeople, IReactor, IFlag, IRover, IPlant, IResearch, IIce + 2}; return k[o]; }
// "Cold spell", "Cold spell and dust season"
std::string Game::aheadText() const {
    const Window& w = sim_.window();
    const auto& f = sim_.data().window.forecasts;
    std::string t = f[w.forecast[0]].name;
    if (w.forecast[1] != FQuiet) { std::string more = f[w.forecast[1]].name; more[0] = char(std::tolower(static_cast<unsigned char>(more[0]))); t += " and " + more; }
    return t;
}
std::string Game::orderedText() const {
    std::string t;
    for (u8 o : sim_.colony(me_).ordered) if (o) t += (t.empty() ? "" : ", ") + amountText(Offer(o - 1), sim_.offerAmount(me_, Offer(o - 1)));
    return t;
}
std::string Game::savedAge() const { // what the lists of saved games say
    const Colony& c = sim_.colony(me_);
    std::string t = sim_.data().ages[c.age].name;
    if (c.window && c.window == sim_.window().number) { std::string f = aheadText(); f[0] = char(std::tolower(static_cast<unsigned char>(f[0]))); t += ", window " + num(c.window) + ", " + f; }
    return t;
}

// What keeps people of the settler ship from staying: homes first, then what a city lacks
std::string Game::crowdText() const {
    const Colony& c = sim_.colony(me_);
    const i32 most = sim_.data().window.crowd.people, find = sim_.crowdRoom(me_), beds = c.housing - c.people - (c.coming(OSettlers) ? sim_.offerAmount(me_, OSettlers) : 0);
    if (find >= most) return "";
    if (beds <= find) return "build homes";
    return c.limit == std::max(c.taught, sim_.data().colony.schoolFrom) ? "build a school" : c.limit == std::max(c.cared, sim_.data().colony.clinicFrom) ? "build a clinic" : "more kinds of food";
}

// ---- news ---------------------------------------------------------------------------
void Game::windowEvent(const Event& e) {
    const WindowParams& w = sim_.data().window;
    if (e.type == EventType::ShipCame) {
        if (e.detail && (net_ || !shipStops)) say("The ship has brought: " + amountText(Offer(e.detail - 1), i32(e.object)));
    } else if (e.type == EventType::ForecastCame) {
        const ForecastType& f = w.forecasts[e.object % kForecasts];
        say(f.name + ": " + f.advice, true);
    } else if (e.type == EventType::CrowdSoon) {
        if (sim_.colony(me_).age >= w.crowd.age && !quiet_) say("Settler ship in " + clock(sim_.window().next - sim_.tick()) + " min: homes for up to " + num(e.object) + " people are needed", true);
    } else if (e.type == EventType::CrowdCame) {
        say(e.object ? "The settler ship has landed: " + few(i32(e.object), "person has", "people have") + " found a home" : "The settler ship flew back: nobody could stay. Homes, schools or clinics are missing", !e.object);
    } else if (e.type == EventType::WindowBegan) {
        if (quiet_ || !playing_) return;
        if (e.object > 1 && !net_) saveGame(SaveKind::Automatic);
        if (e.object == 1 && !shipStops) say("Earth is calling: a supply ship will come. Order something for it");
        if (shipStops) { dawn_ = true; dawnStop_ = !net_; progress_ = false; info_ = 0; }
    }
}
void Game::order(u8 offer) {
    const Colony& c = sim_.colony(me_);
    const Offer o = Offer(offer);
    const bool back = c.coming(offer);
    if (!back && !sim_.canOrder(me_, o)) {
        const OfferType& t = sim_.data().window.offers[o];
        static const char* const kinds[] = {"ice", "regolith", "metals", "food"};
        toast(std::string("Not enough ") + kinds[t.pay] + " for that yet. Until the ship lands you can still order"); hear(Sound::Refuse, 0.6f);
        return;
    }
    Command k; k.type = CommandType::Order; k.building = offer;
    issue(k);
    if (net_) return;
    if (frozen()) { sim_.step(); tickViews(); readEvents(); } // one step, so that the card shows it
    if (!back && dawnStop_ && c.ordered[sim_.shipRoom(me_) - 1]) { closeDawn(); toast("On order: " + orderedText() + ". The ship brings it in " + clock(sim_.window().next - sim_.tick()) + " min"); }
}
void Game::closeDawn() { dawn_ = dawnStop_ = false; }

// ---- the card and the line -------------------------------------------------------------
float Game::drawWindow(UiCanvas& ui, float y) {
    const Colony& c = sim_.colony(me_);
    const Window& w = sim_.window();
    if (!w.number || c.window != w.number || c.out || progress_ || practice_) return 0;
    const WindowParams& d = sim_.data().window;
    float s = uiScale();
    const float pad = 16 * s;
    const Rect map = mapFrame();
    const auto inside = [&](const Rect& q) { return mouse_.x >= q.x && mouse_.x < q.x + q.w && mouse_.y >= q.y && mouse_.y < q.y + q.h; };
    const bool full = c.ordered[sim_.shipRoom(me_) - 1];
    if (!dawn_) {
        bool can = false;
        for (u8 o : c.offers) can = can || (o && !full && sim_.canOrder(me_, Offer(o - 1)));
        const u32 day = u32(sim_.data().sky.dayTicks), strikes = w.next - std::min(w.next, day);
        const std::string ship = "Ship in " + clock(w.next - std::min(w.next, sim_.tick())), has = orderedText();
        const std::string what = !has.empty() ? has : can ? "Choose an order" : "Nothing ordered";
        const std::string sky = w.forecast[0] == FQuiet ? "" : w.struck ? aheadText() + " now" : aheadText() + " in " + clock(strikes - std::min(strikes, sim_.tick()));
        const bool crowd = sim_.crowdComes() && c.age >= d.crowd.age;
        const i32 find = sim_.crowdRoom(me_);
        const std::string lack = crowd ? crowdText() : "", many = crowd ? "Settlers: room for " + num(find) + " of " + num(d.crowd.people) + (lack.empty() ? "" : ", " + lack) : "";
        const float z = 13.5f * s, tw = ui.textWidth(z, ship) + ui.textWidth(z, what) + (crowd ? ui.textWidth(z, many) + 36 * s : 0) + (sky.empty() ? 0 : ui.textWidth(z, sky) + 36 * s) + 38 * s;
        const Rect q{map.w > 0 && !mapWide() && y + 25 * s > map.y ? map.x + map.w + 10 * s : pad, y, tw, 25 * s};
        ui.panel(q.x, q.y, q.w, q.h, s, inside(q) ? 0.96f : 0.88f, can && has.empty() ? kAccent : kEdge, true);
        panels_.push_back(q); buttons_.push_back({q, WindowCard});
        float x = q.x + 12 * s;
        x += ui.text(x, y + 5 * s, z, kText, ship) + 14 * s;
        x += ui.text(x, y + 5 * s, z, can && has.empty() ? kAccent : kDim, what) + 14 * s;
        if (crowd) { ui.icon(IPeople, x, y + 3.5f * s, 18 * s); x += 22 * s + ui.text(x + 22 * s, y + 5 * s, z, lack.empty() ? kAccent : kWarn, many) + 14 * s; }
        if (!sky.empty()) { ui.icon(signOf(w.forecast[0]), x, y + 3.5f * s, 18 * s); ui.text(x + 22 * s, y + 5 * s, z, kWarn, sky); }
        return q.h + 6 * s;
    }
    std::vector<Offer> offers;
    for (u8 o : c.offers) if (o) offers.push_back(Offer(o - 1));
    struct Line { std::string text; uint32_t color; };
    std::vector<Line> news;
    const Report& r = c.report;
    if (w.number > 1) {
        std::string came;
        for (size_t i = 0; i < kShipRoom; i++) if (r.came[i]) came += (came.empty() ? "On board: " : ", ") + amountText(Offer(r.came[i] - 1), r.amount[i]);
        if (!came.empty() || r.settled < 0) news.push_back({came.empty() ? "It came without cargo: nothing was ordered" : came, came.empty() ? kDim : kAccent});
        if (r.settled >= 0) news.push_back({"Settler ship: " + (r.settled ? few(r.settled, "person has", "people have") + " found a home" : std::string("nobody could stay, so all flew back")), r.settled ? kAccent : kWarn});
        std::string grew;
        if (r.people > 0) grew = few(r.people, "more person", "more people");
        if (r.buildings > 0) grew += (grew.empty() ? "" : ", ") + few(r.buildings, "more building", "more buildings");
        if (!grew.empty()) news.push_back({"Since the last ship: " + grew, kDim});
        if (r.lost || r.hurt) news.push_back({(r.lost ? few(r.lost, "person", "people") + " lost" : std::string()) + (r.lost && r.hurt ? ", " : "") + (r.hurt ? few(r.hurt, "building", "buildings") + " hit by meteors" : std::string()), kWarn});
    } else news.push_back({"From now on a supply ship lands every " + (d.days == 2 ? std::string("second") : num(d.days) + "th") + " dawn", kDim});
    const bool crowd = sim_.crowdComes() && c.age >= d.crowd.age;
    const int skies = w.forecast[1] != FQuiet ? 2 : crowd && w.forecast[0] == FQuiet ? 0 : 1; // a crowd is news enough
    const float wide = std::min(470 * s, size_.x - 2 * pad - (mapWide() ? 0 : 190 * s));
    const auto tall = [&] { return 50 * s + 18 * s * float(news.size()) + 10 * s + 50 * s * float(skies + crowd) + 26 * s + 42 * s * float(std::max<size_t>(1, offers.size())) + 44 * s; };
    s *= std::min(1.f, (size_.y - pad / 2 - y) / tall()); // a very low window: everything smaller, so that the buttons stay inside
    const float h = tall(), ow = 38 * s, in = 15 * s;
    dawnBottom_ = y + h;
    const float x = pad;
    ui.panel(x, y, wide, h, s, 0.97f, kAccent);
    panels_.push_back({x, y, wide, h});
    const auto line = [&](float lx, float ly, float z, uint32_t color, const std::string& t, float right = 0) { return ui.text(lx, ly, std::min(z, z * (x + wide - in - right - lx) / std::max(1.f, ui.textWidth(z, t))), color, t); };
    line(x + in, y + 9 * s, 12.5f * s, kAccent, "Window " + num(w.number) + "  ·  next ship in " + clock(w.next - std::min(w.next, sim_.tick())) + " min");
    line(x + in, y + 24 * s, 20 * s, kText, w.number == 1 ? "Earth is calling" : sim_.tick() - w.from < u32(kStays) * kTicksPerSecond ? "The ship has landed" : "Until the next ship");
    float at = y + 50 * s;
    for (const Line& l : news) { line(x + in, at, 13.5f * s, l.color, word(l.text)); at += 18 * s; }
    at += 4 * s; ui.rect(x + in, at, wide - 2 * in, std::max(1.f, s), kEdge); at += 6 * s;
    if (crowd) { // with the next ship, whatever the sky does
        const std::string lack = crowdText();
        ui.icon(IPeople, x + in, at + 6 * s, 32 * s);
        const float tx = x + in + 42 * s;
        line(tx + ui.text(tx, at, 14.5f * s, kAccent, d.crowd.name) + 8 * s, at + 1 * s, 12.5f * s, kDim, "with the next ship");
        line(tx, at + 17 * s, 13 * s, kText, word(d.crowd.about));
        line(tx, at + 32 * s, 13 * s, lack.empty() ? kAccent : kWarn, "Now there is room for " + (sim_.crowdRoom(me_) ? num(sim_.crowdRoom(me_)) : std::string("nobody")) + (lack.empty() ? ": all of them" : ": " + lack));
        at += 50 * s;
    }
    for (int i = 0; i < skies; i++) {
        const ForecastType& f = d.forecasts[w.forecast[size_t(i)]];
        const bool calm = w.forecast[size_t(i)] == FQuiet;
        ui.icon(signOf(w.forecast[size_t(i)]), x + in, at + 6 * s, 32 * s);
        const float tx = x + in + 42 * s;
        line(tx + ui.text(tx, at, 14.5f * s, calm ? kText : kWarn, f.name) + 8 * s, at + 1 * s, 12.5f * s, kDim, calm ? "" : w.struck ? "now" : "ahead");
        line(tx, at + 17 * s, 13 * s, kText, word(f.about));
        line(tx, at + 32 * s, 13 * s, kDim, word(f.advice));
        at += 50 * s;
    }
    ui.rect(x + in, at, wide - 2 * in, std::max(1.f, s), kEdge); at += 6 * s;
    line(x + in, at, 13.5f * s, kAccent, sim_.shipRoom(me_) > 1 ? std::string("Order for the next ship: it has room for ") + (sim_.shipRoom(me_) > 2 ? "three" : "two") : "Order one thing for the next ship"); at += 20 * s;
    if (offers.empty()) line(x + in, at + 8 * s, 13.5f * s, kDim, "Earth has nothing to offer this time");
    for (const Offer o : offers) {
        const OfferType& t = d.offers[o];
        const Rect q{x + in - 4 * s, at, wide - 2 * in + 8 * s, ow};
        const bool on = c.coming(o), can = on || sim_.canOrder(me_, o), over = inside(q);
        ui.button(q.x, q.y, q.w, q.h, s, on ? rgba(0x1f7a62, 0.96f) : rgba(0xffffff, can ? 0.09f : 0.04f), over && can);
        if (signOf(o) == IPlant) plantGlyph(ui, Bushes, q.x + 7 * s, q.y + 6 * s, 26 * s, can ? 1.f : 0.45f); else ui.icon(signOf(o), q.x + 6 * s, q.y + 5 * s, 28 * s, can ? 1.f : 0.45f);
        size_t berth = 0;
        for (size_t i = 0; i < kShipRoom; i++) if (c.ordered[i] == o + 1) berth = i;
        const std::string price = on ? "On order" : num(sim_.offerPrice(me_, o));
        const float pw = ui.textWidth(15 * s, price) + (on ? 0 : 23 * s) + 12 * s;
        line(q.x + 42 * s, q.y + 3.5f * s, 15 * s, can ? kText : kDim, amountText(o, sim_.offerAmount(me_, o)), pw);
        line(q.x + 42 * s, q.y + 20.5f * s, 12.5f * s, kDim, word(on ? "Paid: " + num(c.paid[berth]) + ". Click to take it back" : t.about), pw);
        const float px = q.x + q.w - pw;
        if (!on) ui.icon(t.pay == kPayFood ? int(IFood) : IIce + t.pay, px, q.y + 9 * s, 19 * s);
        ui.text(px + (on ? 0 : 22 * s), q.y + 10 * s, 15 * s, can ? kText : kBad, price);
        buttons_.push_back({q, Offer0 + int(o)});
        at += ow + 4 * s;
    }
    if (offers.empty()) at += ow + 4 * s;
    const auto button = [&](float bx, float bw, const char* t, int action, bool main) {
        const Rect q{bx, at + 5 * s, bw, 28 * s};
        ui.button(q.x, q.y, q.w, q.h, s, main ? rgba(0x1f7a62, 0.96f) : rgba(0xffffff, 0.09f), inside(q));
        ui.text(q.x + (q.w - ui.textWidth(14.5f * s, t)) / 2, q.y + 5 * s, 14.5f * s, kText, t);
        buttons_.push_back({q, action});
    };
    const bool stop = dawnStop_ && !folder.empty() && w.number > 1;
    button(x + in, stop ? 200 * s : wide - 2 * in, dawnStop_ ? "Go on" : "Close", WindowGo, true);
    if (stop) button(x + in + 208 * s, wide - 2 * in - 208 * s, "Save and stop", WindowStop, false);
    return h + 8 * s;
}

// ---- the ship ----------------------------------------------------------------------------
// Seconds since it touched down, below 0 while it comes down. False: it is not here
bool Game::supplyTime(u8 player, float& t) const {
    const Window& w = sim_.window();
    const Colony& c = sim_.colony(player);
    if (!w.number || c.out || c.window != w.number) return false;
    const float part = std::clamp(acc_ * kTicksPerSecond, 0.f, 1.f);
    t = (float(w.next) - float(sim_.tick()) - part) / -float(kTicksPerSecond);
    if (t > -kComes) return true;
    t = (float(sim_.tick() - w.from) + part) / kTicksPerSecond;
    return w.number > 1 && t < kStays + kLeaves;
}
// Level open ground near the lander, clear of buildings, deposits, water and plants
bool Game::supplySpot(u8 player, glm::vec2& at) {
    glm::vec2 home(-1);
    for (const Building& b : sim_.buildings()) if (b.owner == player && b.type == 0) home = toMetres(b.pos);
    if (home.x < 0) return false;
    float best = -1;
    for (int ring = 0; ring < 16 && best < 0; ring++) for (int k = 0; k < 16; k++) {
        const float a = float(k) * glm::two_pi<float>() / 16, far = 28 + 9 * float(ring);
        const glm::vec2 p = home + far * glm::vec2(std::cos(a), std::sin(a));
        if (p.x < 20 || p.y < 20 || p.x > 1004 || p.y > 1004) continue;
        bool ok = !sim_.roadAt(Sim::squareOf(toSim(p)));
        float lo = 1e9f, hi = -1e9f;
        for (int i = 0; i < 9 && ok; i++) {
            const glm::vec2 q = p + (i ? 6.f * glm::vec2(std::cos(float(i) * 0.785f), std::sin(float(i) * 0.785f)) : glm::vec2(0));
            ok = sim_.terrain().passableAt(toSim(q)) && sim_.wetAt(toSim(q)) == Wet::Dry && (sim_.plants().empty() || sim_.plantAt(Sim::squareOf(toSim(q))).kind < Bushes);
            const float y = ground_.height(q.x, q.y); lo = std::min(lo, y); hi = std::max(hi, y);
        }
        for (const Building& b : sim_.buildings()) if (ok) { const glm::vec2 e = glm::abs(toMetres(b.pos) - p) - halfOf(b); ok = std::max(e.x, e.y) > 7; }
        for (const Deposit& d : sim_.deposits()) if (ok && d.amount > 0) ok = glm::length(toMetres(d.pos) - p) > 14;
        if (!ok || hi - lo > 1.2f) continue;
        const float worth = 2 - (hi - lo);
        if (worth > best) { best = worth; at = p; }
    }
    return best >= 0;
}
void Game::updateSupply(float dt) {
    for (size_t i = 0; i < supply_.size(); i++) {
        Supply& v = supply_[i];
        v.here = false;
        float t = 0;
        if (i >= sim_.players() || !sim_.hasColony() || !supplyTime(u8(i), t)) { v.chosen = false; continue; }
        if (!v.chosen) { v.chosen = true; v.room = supplySpot(u8(i), v.at); }
        if (!v.room || !(i == me_ || sim_.visible(me_, toSim(v.at)))) continue;
        v.here = true;
        const float up = t < 0 ? 1.9f * t * t * (0.35f + 0.65f * -t / kComes) : t > kStays ? 1.5f * (t - kStays) * (t - kStays) : 0;
        v.engine = t < 0 ? 0.55f + 0.35f * std::min(1.f, -t / 3) : t > kStays ? 1.f : std::max(0.f, 0.5f - t * 2);
        const float ground = ground_.height(v.at.x, v.at.y);
        v.pos = {v.at.x, ground + up, v.at.y};
        if (up < 16 && v.engine > 0.2f && cam_.visible(v.pos, 20)) for (v.debt += dt * 46 * (1 - up / 16) * (frozen() ? 0.f : 1.f); v.debt > 1; v.debt -= 1) {
            const float a = rnd() * glm::two_pi<float>(), speed = 4 + 7 * rnd();
            const glm::vec3 d(std::cos(a), 0, std::sin(a));
            puff(glm::vec3(v.at.x, ground + 0.4f, v.at.y) + d * 2.2f, d * speed + glm::vec3(0, 0.7f + rnd(), 0), 1.6f + 1.6f * rnd(), 1.1f + 1.3f * rnd(), 0.36f, ground);
        }
    }
}
void Game::drawSupply(Renderer& r) {
    static const int ship = r.model("ship"), flame = r.model("flame");
    if (ship < 0 || flame < 0) fatal("Models of the supply ship missing");
    for (size_t i = 0; i < supply_.size(); i++) {
        const Supply& v = supply_[i];
        if (!v.here || !cam_.visible(v.pos, 12)) continue;
        r.models.push_back({ship, v.pos, {0, 0, 0, 1}, kTeam[i % 4], 1, 1e5f, air_.lamps > 0.1f || v.engine > 0.1f, true});
        if (v.engine > 0.03f) r.models.push_back({flame, v.pos + glm::vec3(0, 0.75f, 0), {0, 0, 0, 1}, glm::vec3(1), (0.35f + 0.85f * v.engine) * (0.92f + 0.10f * std::sin(time_ * 90)), 1e5f, true, true});
        if (air_.lamps > 0) r.lamps.push_back({{v.at.x, v.at.y, 24, 0}, {glm::vec3(2.4f, 1.9f, 1.3f) * (0.35f + v.engine), 0}});
    }
}
} // namespace rf

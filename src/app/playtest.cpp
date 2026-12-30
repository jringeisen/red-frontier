// Plays the game by itself: feeds in the same mouse and key events a person would cause,
// then checks what happened and saves pictures.
#include "app/game.h"
#include "app/testworld.h"
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <functional>

namespace rf {
namespace {
struct Player {
    static Audio& ears() { static Audio a; return a; } // mixes without a loudspeaker, and counts
    static size_t heard(Sound s) { return ears().mixer().played[size_t(s)]; }
    Game* game; Renderer& r; std::string dir; int failures = 0, checks = 0;
    void frames(int n) { for (int i = 0; i < n; i++) { game->update(1.f / 60); if (i % 6 == 5 || i == n - 1) game->render(r, false); } }
    // Game time without drawing every frame: at most `seconds`, stops when done() is true.
    bool wait(float seconds, const std::function<bool()>& done) {
        for (int i = 0; i < int(seconds * 60); i++) { game->update(1.f / 60); if (i % 30 == 29) game->render(r, false); if (done()) return true; }
        return done();
    }
    void check(bool ok, const std::string& what) { checks++; if (!ok) failures++; std::printf("  %s  %s\n", ok ? "ok    " : "FAILED", what.c_str()); std::fflush(stdout); }
    void shot(const std::string& name) { game->render(r, false); if (!r.screenshot(dir + "/" + name + ".png")) check(false, "save picture " + name); }
    void move(glm::vec2 p) { SDL_Event e{}; e.type = SDL_EVENT_MOUSE_MOTION; e.motion.x = p.x; e.motion.y = p.y; game->handle(e); }
    void button(glm::vec2 p, Uint8 b, bool down) { SDL_Event e{}; e.type = down ? SDL_EVENT_MOUSE_BUTTON_DOWN : SDL_EVENT_MOUSE_BUTTON_UP; e.button.button = b; e.button.x = p.x; e.button.y = p.y; game->handle(e); }
    void click(glm::vec2 p, Uint8 b = SDL_BUTTON_LEFT) { move(p); button(p, b, true); game->update(1.f / 60); button(p, b, false); }
    void drag(glm::vec2 a, glm::vec2 b, const char* picture = nullptr) {
        move(a); button(a, SDL_BUTTON_LEFT, true);
        for (int i = 1; i <= 10; i++) { move(glm::mix(a, b, float(i) / 10)); game->update(1.f / 60); }
        if (picture) shot(picture);
        button(b, SDL_BUTTON_LEFT, false);
    }
    void key(SDL_Scancode k, bool down, SDL_Keymod m = SDL_KMOD_NONE) { SDL_Event e{}; e.type = down ? SDL_EVENT_KEY_DOWN : SDL_EVENT_KEY_UP; e.key.scancode = k; e.key.mod = m; game->handle(e); }
    void tap(SDL_Scancode k, SDL_Keymod m = SDL_KMOD_NONE) { key(k, true, m); game->update(1.f / 60); key(k, false); }
    void wheel(float y) { SDL_Event e{}; e.type = SDL_EVENT_MOUSE_WHEEL; e.wheel.y = y; game->handle(e); }
    bool parked() const { for (const Unit& u : game->sim().units()) if (u.state != UnitState::Idle) return false; return true; }
    glm::vec2 at(UnitId id) const { return game->screenPoint(game->unitPoint(id)); }
};

u8 typeId(const Game& g, const char* id) { const auto& b = g.sim().data().buildings; for (size_t i = 0; i < b.size(); i++) if (b[i].id == id) return static_cast<u8>(i); return 0; }

// How much of the picture the interface covers, whatever draws it.
double covered(Renderer& r, uint32_t w, uint32_t h) {
    constexpr int W = 480, H = 300;
    std::vector<u8> hit(size_t(W) * H);
    const auto& v = r.ui.verts;
    for (size_t i = 0; i + 2 < v.size(); i += 3) {
        if ((v[i].color >> 24) < 40) continue; // hardly there
        const glm::vec2 k(float(W) / float(w), float(H) / float(h)), a = v[i].pos * k, b = v[i + 1].pos * k, c = v[i + 2].pos * k, lo = glm::min(a, glm::min(b, c)), hi = glm::max(a, glm::max(b, c));
        const auto side = [](glm::vec2 p, glm::vec2 q, glm::vec2 x) { return (q.x - p.x) * (x.y - p.y) - (q.y - p.y) * (x.x - p.x); };
        for (int y = std::max(0, int(lo.y)); y <= std::min(H - 1, int(hi.y)); y++) for (int x = std::max(0, int(lo.x)); x <= std::min(W - 1, int(hi.x)); x++) {
            const glm::vec2 q(float(x) + .5f, float(y) + .5f);
            const float d = side(a, b, q), e = side(b, c, q), f = side(c, a, q);
            if ((d >= 0 && e >= 0 && f >= 0) || (d <= 0 && e <= 0 && f <= 0)) hit[size_t(y) * W + size_t(x)] = 1;
        }
    }
    size_t n = 0; for (u8 c : hit) n += c;
    return double(n) * 100 / double(hit.size());
}
struct ScreenSize { uint32_t w, h; };
constexpr double kMost[2][3][3] = {{{9, 11, 10}, {15, 19, 17}, {19, 25, 22}}, {{16, 18, 17}, {29, 33, 31}, {45, 51, 48}}}; // percent, with the next goal on screen; once it was 13 to 55
constexpr ScreenSize kScreens[] = {{2880, 1800}, {1920, 1200}, {1500, 940}};

// The share of the screen left for the scene: a new colony and a late match, at three window sizes.
void spacePart(Player& first, const std::string& data, u64 seed) {
    std::printf("Space for the scene (share of the screen covered)\n");
    for (int late = 0; late < 2; late++) {
        Game g(data, seed, 0, late ? Game::Mode::Match : Game::Mode::Colony, [&](GameData& d) {
            d.sky = {}; d.climate.gapMin = d.climate.gapMax = 1000000000;
            if (late) { d.colony.start = {900, 900, 900}; for (BuildingType& t : d.buildings) t.age = 0; d.buildings[0].terraform = 40; }
        }, {late ? 3 : 0, 0});
        g.edgePan = false; g.showHelp = false;
        g.resize(kScreens[0].w, kScreens[0].h, 2); g.guideOn = true; g.start(first.r);
        Player p{&g, first.r, first.dir};
        if (late) for (int i = 0; i < 900 && !g.sim().stage(STrees); i++) g.skip(1);
        const Vec2i home = g.sim().buildings()[0].pos;
        for (const ScreenSize& z : kScreens) {
            g.resize(z.w, z.h, 2);
            const std::string size = std::to_string(z.w);
            g.camera().lookAt(toMetres(home), 90, 0.55f);
            p.move({float(z.w) / 4, float(z.h) / 2 * 0.3f}); p.tap(SDL_SCANCODE_ESCAPE); p.wait(10, [] { return false; });
            const auto look = [&](const char* what) {
                p.move({float(z.w) / 4, float(z.h) / 2 * 0.3f}); p.frames(6);
                g.render(first.r, false);
                const double share = covered(first.r, z.w, z.h);
                std::printf("          %-6s %s %-9s %.1f%%\n", size.c_str(), late ? "match " : "colony", what, share);
                const size_t at = size_t(&z - kScreens), kind = what[0] == 'n' ? 0 : what[0] == 'b' ? 1 : 2;
                p.check(share < kMost[late][at][kind], "most of the screen shows the scene: " + size + (late ? ", match, " : ", colony, ") + what);
                p.check(g.panelsApart(), "and its panels do not touch each other");
                p.shot("90_" + size + (late ? "_match_" : "_colony_") + what);
            };
            look("nothing");
            p.click(g.screenPoint(g.sitePoint(home) + glm::vec3(0, 2, 0))); look("building");
            p.check(g.selectedBuilding() == g.sim().buildings()[0].id, "a click on the lander reaches it at " + size);
            p.tap(SDL_SCANCODE_ESCAPE);
            p.tap(SDL_SCANCODE_A, SDL_KMOD_LCTRL); look("rovers"); p.tap(SDL_SCANCODE_ESCAPE);
        }
        // Smaller windows, and larger letters
        for (const ScreenSize& z : {ScreenSize{2560, 1600}, ScreenSize{1920, 1080}, ScreenSize{1280, 800}}) for (int large = 0; large < 2; large++) {
            g.resize(z.w, z.h, 2); g.settings.large = large; p.move({float(z.w) / 4, 90}); p.frames(2);
            p.tap(SDL_SCANCODE_A, SDL_KMOD_LCTRL); p.frames(2);
            bool fits = g.panelsApart();
            for (int k = 1; k < int(g.sim().data().buildings.size()); k++) if (g.sim().data().buildings[size_t(k)].age == 0) { const glm::vec2 b = g.buttonPoint(k); fits = fits && b.x > 0 && b.y > 0 && b.x < float(z.w) / 2 && b.y < float(z.h) / 2; }
            p.check(fits, "everything fits at " + std::to_string(z.w) + "x" + std::to_string(z.h) + (large ? ", large" : ""));
            p.shot("91_" + std::to_string(z.w) + (large ? "_large" : "") + (late ? "_match" : "_colony"));
            p.tap(SDL_SCANCODE_ESCAPE);
        }
        g.settings.large = false; g.resize(1920, 1200, 2); p.move({480, 200}); p.frames(3);
        // The row of buildings: explained, folded away, called back
        const int solar = typeId(g, "solar");
        const glm::vec2 picture = g.buttonPoint(solar);
        p.move(picture); p.frames(3); p.shot(late ? "92_hover_match" : "92_hover");
        p.button(picture, SDL_BUTTON_RIGHT, true); p.button(picture, SDL_BUTTON_RIGHT, false); p.frames(2);
        p.check(g.infoOpen() == 300 + solar && !g.placing(), "a right-click on a picture tells about the building"); p.tap(SDL_SCANCODE_ESCAPE); p.frames(2);
        p.click(g.buttonPoint(Game::Tray)); p.move({480, 200}); p.frames(3); p.shot(late ? "93_folded_match" : "93_folded");
        p.check(!g.trayOpen() && g.buttonPoint(solar).x < 0 && g.buttonPoint(Game::Tray).x > 0, "a click folds the buildings away and leaves a button");
        const glm::vec2 freed(picture.x, late ? picture.y - 60 : picture.y);
        g.camera().lookAt(toMetres(home), 90, 0.55f); p.frames(2);
        // The lander where the pictures were
        for (int i = 0; i < 40; i++) { const glm::vec2 d = freed - g.screenPoint(g.sitePoint(home) + glm::vec3(0, 2, 0)); if (glm::length(d) < 3) break; glm::vec3 a, b; if (!g.camera().pickGround(freed * 2.f, g.ground(), a) || !g.camera().pickGround((freed - d) * 2.f, g.ground(), b)) break; const glm::vec3 n = g.camera().target - (a - b); g.camera().lookAt({n.x, n.z}, 90, 0.55f); p.frames(1); }
        p.click(freed); p.frames(2);
        p.check(!g.onInterface(freed) && g.selectedBuilding() == g.sim().buildings()[0].id, "a click where it was reaches the scene");
        p.tap(SDL_SCANCODE_ESCAPE);
        p.tap(SDL_SCANCODE_B); p.frames(2);
        p.check(g.trayOpen() && g.buttonPoint(solar).x > 0, "B brings the buildings back");
        p.tap(SDL_SCANCODE_1); p.frames(2);
        const bool chosen = g.placing() == solar && g.trayOpen();
        p.tap(SDL_SCANCODE_ESCAPE); p.frames(2);
        p.check(chosen && !g.placing() && !g.trayOpen(), "until the choice is over");
        p.click(g.buttonPoint(Game::Tray)); p.frames(2);
        p.check(g.trayOpen() && g.settings.tray, "a click opens them for good");
        if (late) {
            const float small = g.mapPoint({1024 * kMetre, 0}).x - g.mapPoint({0, 0}).x;
            p.tap(SDL_SCANCODE_N); p.frames(2); p.shot("94_large_map");
            p.check(g.mapPoint({1024 * kMetre, 0}).x - g.mapPoint({0, 0}).x > small * 1.2f && g.panelsApart(), "N makes the small map larger");
            const glm::vec2 above(900, 380);
            const bool under = g.onInterface(above);
            p.click(g.buttonPoint(Game::MapSize)); p.frames(2); p.shot("95_no_map");
            p.check(under && g.settings.map == 0 && g.panelsApart() && !g.onInterface(above), "a click on its corner folds it away");
            p.click(g.buttonPoint(Game::MapSize)); p.frames(2);
            p.check(g.settings.map == 1, "and its tab brings it back");
        }
        for (int i = 0; i < 3; i++) g.say("New people have arrived");
        p.frames(2); p.shot(late ? "96_news_match" : "96_news");
        p.check(g.timesTold("New people have arrived") == 3, "the same news three times is one line");
        first.checks += p.checks; first.failures += p.failures;
    }
}

// Plays a colony from the landing on, using only clicks and keys.
void colonyPart(Player& first, const std::string& data, u64 seed, uint32_t w, uint32_t h, float density) {
    std::printf("Colony\n");
    Game g(data, seed, 0, Game::Mode::Colony, [](GameData& d) { d.sky.dayTicks = 0; }); // calm: night and storms have their own part
    g.resize(w, h, density);
    g.edgePan = false;
    g.start(first.r);
    g.audio = &Player::ears(); g.setVolume(2);
    Player p{&g, first.r, first.dir};
    const Sim& sim = g.sim();
    const glm::vec2 view(float(w) / density, float(h) / density);
    const auto inView = [&](glm::vec2 q) { return q.x > 30 && q.x < view.x - 30 && q.y > 70 && q.y < view.y - 190; };
    const auto look = [&](Vec2i at, float dist) { g.camera().lookAt(toMetres(at), dist, 0.55f); p.frames(12); };
    const auto nearest = [&](Resource k) { const Deposit* b = nullptr; for (const Deposit& d : sim.deposits()) if (d.kind == k && d.amount > 0 && !d.extractor && (!b || dist2(d.pos, sim.buildings()[0].pos) < dist2(b->pos, sim.buildings()[0].pos))) b = &d; return b; };
    const Vec2i home = sim.buildings()[0].pos;
    const auto stock = [&](Resource k) { return sim.colony(0).whole(k); };
    const auto send = [&](std::vector<UnitId> who, Resource k) { // click the first rover, shift-click the others, right-click the deposit
        for (size_t i = 0; i < who.size(); i++) {
            look(sim.find(who[i])->pos, 45);
            if (i) p.key(SDL_SCANCODE_LSHIFT, true, SDL_KMOD_LSHIFT);
            p.click(p.at(who[i]));
            p.key(SDL_SCANCODE_LSHIFT, false);
        }
        look(nearest(k)->pos, 60);
        p.click(g.screenPoint(g.sitePoint(nearest(k)->pos)), SDL_BUTTON_RIGHT);
        p.frames(8);
    };
    // Finds a place that works, moves the view there and clicks. Keys: B and a number; else the menu.
    const auto place = [&](const char* id, bool keys, const char* picture = nullptr) {
        const u8 t = typeId(g, id);
        std::vector<Vec2i> from{home};
        for (const Building& b : sim.buildings()) from.push_back(b.pos);
        if (sim.data().buildings[t].onIce) from = {nearest(Ice)->pos};
        for (const Vec2i& f : from) for (int r = 0; r < 14; r++) for (int a = 0; a < 16; a++) {
            const float an = float(a) * 0.3927f, m = 14 + 3 * float(r);
            const Vec2i at = sim.data().buildings[t].onIce ? f : Vec2i{f.x + i32(std::cos(an) * m * kMetre), f.y + i32(std::sin(an) * m * kMetre)};
            if (sim.canPlace(0, t, at) != Placing::Ok) continue;
            look(at, 70);
            const size_t n = sim.buildings().size();
            if (keys) { p.tap(SDL_SCANCODE_B); p.tap(SDL_Scancode(SDL_SCANCODE_1 + t - 1)); } else p.click(g.buttonPoint(t));
            if (g.placing() != t) return false;
            const glm::vec2 q = g.screenPoint(g.sitePoint(sim.snap(t, at)));
            if (!inView(q)) { p.tap(SDL_SCANCODE_ESCAPE); return false; }
            p.move(q); p.frames(20);
            if (picture) p.shot(picture);
            p.click(q);
            p.frames(8);
            return sim.buildings().size() == n + 1;
        }
        return false;
    };
    p.frames(30);
    p.tap(SDL_SCANCODE_H);
    p.check(sim.buildings().size() == 1 && sim.colony(0).people == 4, "the colony starts with a lander and 4 people");

    // Gathering
    const i32 reg0 = stock(Regolith), met0 = stock(Metals);
    send({1, 2, 3}, Regolith);
    p.check(g.selection().ids().size() == 3 && sim.find(1)->work.job == Job::Gather && sim.find(3)->work.job == Job::Gather, "right-clicking a deposit sends rovers gathering");
    send({4, 5, 6}, Metals);
    p.wait(9, [] { return false; });
    p.shot("07_gathering");
    // The crew gets out, digs and carries
    look(nearest(Metals)->pos, 26);
    const auto digging = [&](UnitId id) { const Work& k = sim.find(id)->work; return k.phase == Phase::Load && k.job == Job::Gather && crewPose(k, 0, sim.data().colony.loadTicks).what == CrewPose::Working; };
    p.check(p.wait(40, [&] { return digging(4) || digging(5) || digging(6); }) && g.peopleOut() >= 1, "people in suits get out and dig");
    p.frames(20);
    p.shot("07b_crew_digging");
    const auto digs = [&] { return p.heard(Sound::DigIce) + p.heard(Sound::DigSoil) + p.heard(Sound::DigMetal); };
    p.check(p.wait(5, [&] { return digs() >= 3; }) && p.heard(Sound::Order) > 0, "the pick strikes can be heard");
    const auto carrying = [&] { for (UnitId id : {4, 5, 6}) for (int k = 0; k < kCrew; k++) if (const CrewPose c = crewPose(sim.find(id)->work, k, sim.data().colony.loadTicks); c.carrying && c.out < 800 && c.out > 300) return true; return false; };
    p.check(p.wait(30, carrying), "and carry pieces back by hand");
    p.frames(1);
    p.shot("07c_crew_carrying");
    p.check(p.wait(60, [&] { return stock(Regolith) >= reg0 + 30 && stock(Metals) >= met0 + 30; }), "supplies rise as they bring loads home");
    look(nearest(Metals)->pos, 60);
    p.click({view.x * 0.5f, 100}); p.tap(SDL_SCANCODE_ESCAPE);
    p.click(g.screenPoint(g.sitePoint(nearest(Metals)->pos)));
    p.frames(3);
    p.check(g.buttonPoint(100).x < 0 && g.selectedBuilding() == 0, "clicking a deposit shows what is left, with nothing to take down");

    // Placing: refused, cancelled, then done
    look(home, 60);
    p.tap(SDL_SCANCODE_B); p.tap(SDL_SCANCODE_1);
    p.check(g.placing() == typeId(g, "solar"), "B then 1 chooses the solar field");
    p.move(g.screenPoint(g.sitePoint(home))); p.frames(20);
    p.shot("08_cannot_place");
    p.click(g.screenPoint(g.sitePoint(home))); p.frames(6);
    p.check(sim.buildings().size() == 1 && g.placing(), "a click on a bad spot is refused and costs nothing");
    p.tap(SDL_SCANCODE_ESCAPE);
    p.check(!g.placing(), "Escape cancels placing");
    p.click(g.buttonPoint(typeId(g, "solar"))); p.click({view.x * 0.5f, view.y * 0.4f}, SDL_BUTTON_RIGHT);
    p.check(!g.placing() && sim.buildings().size() == 1, "right-click cancels placing too");
    const auto metals = [&] { i32 n = stock(Metals); for (const Deposit& d : sim.deposits()) if (d.kind == Metals) n += d.amount; for (const Unit& u : sim.units()) if (u.work.cargoKind == Metals) n += u.work.cargo; return n; };
    const i32 before = metals();
    p.check(place("solar", true, "09_can_place"), "a click on a good spot places it");
    p.check(metals() == before - 30, "and it is paid for");
    p.check(p.wait(40, [&] { return sim.buildings()[1].progress > sim.data().buildings[1].buildTicks * 50; }), "rovers drive over and build");
    int builders = 0;
    for (const Unit& u : sim.units()) for (int k = 0; k < kCrew; k++) builders += u.work.job == Job::Build && crewPose(u.work, k, sim.data().colony.loadTicks).what == CrewPose::Working;
    p.check(builders >= 1, "their crews get out to build");
    p.shot("10_building_site");
    p.check(p.wait(12, [&] { return p.heard(Sound::Hammer) + p.heard(Sound::Wrench) + p.heard(Sound::Weld) >= 3; }) && p.heard(Sound::Place) > 0, "and building can be heard");
    p.check(p.wait(40, [&] { return sim.buildings()[1].done; }) && sim.colony(0).powerMake == 50, "it finishes and adds 30 kW");
    p.frames(4);

    // Oxygen
    p.check(sim.colony(0).oxygenMake < sim.colony(0).oxygenUse, "without a greenhouse oxygen goes down");
    const auto afford = [&](const char* id) { const auto& c = sim.data().buildings[typeId(g, id)].cost; for (size_t k = 0; k < kResources; k++) if (stock(Resource(k)) < c[k]) return false; return true; };
    const auto built = [&](const char* id) { int n = 0; for (const Building& b : sim.buildings()) n += b.done && b.type == typeId(g, id); return n; };
    // What a player does when something is missing: send three rovers for it
    const auto collect = [&](const Amounts& cost) {
        const auto lacking = [&] { size_t r = 0; while (r < kResources && stock(Resource(r)) >= cost[r]) r++; return r; };
        for (int i = 0; i < 6; i++) {
            if (p.wait(25, [&] { return lacking() == kResources; })) return true;
            const Resource r = Resource(lacking());
            const Deposit* d = sim.findDeposit(sim.find(4)->work.deposit);
            if (nearest(r) && (!d || d->kind != r)) { p.tap(SDL_SCANCODE_ESCAPE); p.tap(SDL_SCANCODE_ESCAPE); send({4, 5, 6}, r); p.tap(SDL_SCANCODE_ESCAPE); }
        }
        return p.wait(60, [&] { return lacking() == kResources; });
    };
    const auto raise = [&](const char* id, const char* picture = nullptr) {
        const int n = built(id);
        return collect(sim.data().buildings[typeId(g, id)].cost) && place(id, false, picture) && p.wait(150, [&] { return built(id) > n; });
    };
    p.check(raise("greenhouse"), "a greenhouse is chosen from the menu and built");
    p.frames(6);
    p.check(sim.colony(0).oxygenMake > sim.colony(0).oxygenUse, "now oxygen goes up");

    // Ice, by building towards it as far as the pipes need
    for (int i = 0; i < 3 && sim.canPlace(0, typeId(g, "extractor"), nearest(Ice)->pos) == Placing::TooFar; i++) {
        p.wait(150, [&] { return afford("storage"); });
        const Vec2i ice = nearest(Ice)->pos;
        const Building* from = &sim.buildings()[0];
        for (const Building& b : sim.buildings()) if (dist2(b.pos, ice) < dist2(from->pos, ice)) from = &b;
        const u8 t = typeId(g, "storage");
        const Vec2i d = normalize(ice.x - from->pos.x, ice.y - from->pos.y);
        for (int m = 34; m > 14; m -= 4) {
            const Vec2i at{from->pos.x + d.x * m / 16, from->pos.y + d.y * m / 16};
            if (sim.canPlace(0, t, at) != Placing::Ok) continue;
            look(at, 70); p.click(g.buttonPoint(t)); p.click(g.screenPoint(g.sitePoint(sim.snap(t, at)))); p.frames(8);
            break;
        }
    }
    p.check(raise("extractor"), "an ice extractor is built on the ice");
    const i32 ice0 = stock(Ice);
    p.wait(30, [] { return false; });
    p.check(stock(Ice) >= ice0 + 3, "it brings in more ice than the greenhouse uses");

    // Cut the power: take the solar field down with its button
    p.tap(SDL_SCANCODE_ESCAPE); p.tap(SDL_SCANCODE_ESCAPE);
    look(sim.buildings()[1].pos, 60);
    p.click(g.screenPoint(g.sitePoint(sim.buildings()[1].pos) + glm::vec3(0, 1, 0)));
    p.frames(3);
    p.check(g.selectedBuilding() == 2 && g.buttonPoint(100).x > 0, "clicking a building shows its panel");
    p.shot("11_building_panel");
    { // information cards
        const int solar = 300 + typeId(g, "solar"), green = 300 + typeId(g, "greenhouse");
        p.click(g.buttonPoint(solar)); p.frames(2);
        p.check(g.infoOpen() == solar && !g.placing() && g.selectedBuilding() == 2, "the small i opens a card and nothing else");
        p.shot("11b_card_building");
        p.click(g.buttonPoint(green)); p.frames(2);
        p.check(g.infoOpen() == green, "another i changes the card");
        p.shot("11c_card_greenhouse");
        p.click(g.buttonPoint(399)); p.frames(2);
        p.check(!g.infoOpen(), "the cross closes it");
        p.click(g.buttonPoint(384)); p.frames(2);
        p.check(g.infoOpen() == 384, "a supply in the bar has a card too");
        p.shot("11d_card_oxygen");
        p.tap(SDL_SCANCODE_ESCAPE); p.frames(2);
        p.check(!g.infoOpen() && g.selectedBuilding() == 2, "Escape closes the card first");
        std::string bad; // every card has text, and fits
        for (int t = 300; t < 395; t++) if (!g.cardFits(t, bad)) p.check(false, "card " + bad);
        p.check(bad.empty(), "every card has its text and fits the window");
    }
    p.click(g.buttonPoint(100)); p.frames(8);
    p.check(sim.findBuilding(2) == nullptr && sim.colony(0).speed < 1000, "taking down the solar field leaves too little power");
    p.wait(3, [] { return false; });
    p.shot("12_power_short");
    p.check(raise("solar") && sim.colony(0).speed == 1000, "a new solar field brings full power back");

    // Grow
    // The next age, from its panel
    p.check(g.buttonPoint(typeId(g, "dome")).x < 0, "the dome is not on offer in the first age");
    p.tap(SDL_SCANCODE_T); p.frames(3);
    p.check(g.buttonPoint(103).x > 0, "T opens ages and research");
    p.shot("12b_ages");
    p.click(g.buttonPoint(200)); p.frames(4);
    p.check(sim.colony(0).tech < 0, "nothing can be studied without a lab");
    p.check(p.wait(200, [&] { return sim.canAdvance(0) == Sim::Blocked::No; }), "the needs of the Outpost age are met");
    p.click(g.buttonPoint(103)); p.frames(6);
    p.check(sim.colony(0).advancing > 0, "a click starts the next age");
    p.tap(SDL_SCANCODE_T);
    p.check(p.wait(60, [&] { return sim.colony(0).age == 1; }), "the Outpost age begins");
    p.frames(3);
    p.check(raise("solar") && raise("dome"), "another solar field and a habitat dome are built");
    p.check(p.wait(200, [&] { return sim.colony(0).people >= 6; }), "new people arrive to live in it");
    p.check(raise("refinery"), "a refinery is built");
    p.wait(10, [] { return false; });
    p.check(p.wait(60, [&] { for (const Building& b : sim.buildings()) if (b.type == typeId(g, "refinery")) return b.running == Running::Working; return false; }), "and it runs");

    // A garage and a lab, used through their panels
    const auto open = [&](const char* id) { p.tap(SDL_SCANCODE_ESCAPE); for (const Building& b : sim.buildings()) if (b.type == typeId(g, id)) { look(b.pos, 60); p.click(g.screenPoint(g.sitePoint(b.pos) + glm::vec3(0, 1, 0))); p.frames(3); return; } };
    p.check(raise("garage"), "a rover garage is built");
    collect(sim.data().colony.roverCost);
    open("garage");
    p.click(g.buttonPoint(104)); p.frames(6);
    p.shot("12c_garage");
    p.check(p.wait(90, [&] { return sim.units().size() == 7; }), "its button builds a seventh rover");
    p.frames(3);
    p.check(raise("solar") && raise("lab"), "a research lab is built");
    open("lab");
    p.click(g.buttonPoint(102)); p.frames(3);
    size_t study = 0; for (size_t i = 0; i < sim.data().techs.size(); i++) if (sim.data().techs[i].id == "carts") study = i;
    if (sim.canResearch(0, study) != Sim::Blocked::No) { p.tap(SDL_SCANCODE_T); collect(sim.data().techs[study].cost); p.tap(SDL_SCANCODE_T); p.frames(3); }
    p.click(g.buttonPoint(200 + int(study))); p.frames(6);
    p.check(sim.colony(0).tech == int(study), "a click in the panel starts research");
    p.wait(5, [] { return false; });
    p.shot("12d_research");
    p.click(g.buttonPoint(340)); p.frames(2);
    p.check(g.infoOpen() == 340 && g.buttonPoint(103).x > 0, "research has cards as well");
    p.shot("12e_card_research");
    p.tap(SDL_SCANCODE_ESCAPE); p.frames(2);
    p.tap(SDL_SCANCODE_ESCAPE); p.tap(SDL_SCANCODE_ESCAPE);
    p.check(p.wait(150, [&] { return sim.colony(0).has(study); }), "research is finished: loads are bigger now");
    p.tap(SDL_SCANCODE_ESCAPE);
    look(home, 105);
    p.shot("13_colony");
    // Called away in the middle of the work, the crew runs back in first
    p.tap(SDL_SCANCODE_ESCAPE); p.tap(SDL_SCANCODE_ESCAPE);
    { Resource low = Ice; for (Resource r : {Regolith, Metals}) if (stock(r) < stock(low) && nearest(r)) low = r; send({1, 2, 3}, low); p.tap(SDL_SCANCODE_ESCAPE); }
    UnitId busy = 0;
    p.wait(90, [&] { for (const Unit& u : sim.units()) if (u.work.job == Job::Gather && u.work.phase == Phase::Load && crewPose(u.work, 0, sim.data().colony.loadTicks).what == CrewPose::Working) busy = u.id; return busy != 0; });
    p.check(busy != 0, "someone is out digging");
    if (busy) {
        look(sim.find(busy)->pos, 40);
        p.click(p.at(busy));
        glm::vec2 away{view.x * 0.62f, view.y * 0.30f}; // free ground: a click on rocks would mean digging there
        glm::vec3 hit;
        if (g.camera().pickGround(away * float(w) / view.x, g.ground(), hit)) for (const Deposit& d : sim.deposits()) if (d.amount > 0 && glm::length(toMetres(d.pos) - glm::vec2(hit.x, hit.z)) < 9) away.x = view.x * 0.25f;
        p.click(away, SDL_BUTTON_RIGHT); p.frames(5);
        const bool waits = sim.find(busy)->work.boarding > 0 || sim.find(busy)->work.phase != Phase::Load;
        p.check(waits && p.wait(3, [&] { return sim.find(busy)->speed > 0; }), "a rover called away lets its crew in, then drives");
    }
    // Unload by hand: stop a loaded rover, then right-click the lander
    UnitId loaded = 0;
    p.wait(60, [&] { for (const Unit& u : sim.units()) if (u.work.cargo && dist(u.pos, home) > 25 * kMetre && stock(u.work.cargoKind) + 40 < sim.colony(0).capacity) loaded = u.id; return loaded != 0; });
    if (!loaded) { p.check(false, "a rover with a load"); first.checks += p.checks; first.failures += p.failures; return; }
    look(sim.find(loaded)->pos, 45);
    p.click(p.at(loaded)); p.tap(SDL_SCANCODE_X); p.frames(8);
    const bool held = sim.find(loaded)->work.cargo > 0 && sim.find(loaded)->work.job == Job::None;
    look(home, 60);
    p.click(g.screenPoint(g.sitePoint(home) + glm::vec3(0, 2, 0)), SDL_BUTTON_RIGHT);
    p.check(held && p.wait(40, [&] { return sim.find(loaded)->work.cargo == 0; }), "right-clicking the lander unloads a stopped rover");
    p.tap(SDL_SCANCODE_ESCAPE);
    // Turn, place two with Shift, take one down again with Delete
    look(home, 100);
    const size_t before2 = sim.buildings().size();
    for (const Building& b : sim.buildings()) if (b.type == typeId(g, "refinery")) { p.click(g.screenPoint(g.sitePoint(b.pos) + glm::vec3(0, 1, 0))); break; }
    p.tap(SDL_SCANCODE_DELETE); p.frames(8); // it eats the regolith needed next
    p.check(sim.buildings().size() == before2 - 1, "Delete takes the selected building down");
    p.check(collect({0, 125, 65}), "supplies build up again");
    const u8 st = typeId(g, "storage");
    std::vector<Vec2i> two;
    look(home, 100);
    for (int m = 24; m < 48 && two.size() < 2; m += 3) for (int a = 0; a < 16 && two.size() < 2; a++) {
        const Vec2i at{home.x + i32(std::cos(float(a) * 0.3927f) * float(m) * kMetre), home.y + i32(std::sin(float(a) * 0.3927f) * float(m) * kMetre)};
        if (sim.canPlace(0, st, at) == Placing::Ok && inView(g.screenPoint(g.sitePoint(at))) && (two.empty() || dist(two[0], at) > 20 * kMetre)) two.push_back(sim.snap(st, at));
    }
    const size_t had = sim.buildings().size();
    p.click(g.buttonPoint(st)); p.tap(SDL_SCANCODE_R);
    for (const Vec2i& at : two) {
        p.key(SDL_SCANCODE_LSHIFT, true, SDL_KMOD_LSHIFT);
        p.move(g.screenPoint(g.sitePoint(at))); p.frames(10); p.click(g.screenPoint(g.sitePoint(at))); p.frames(8);
    }
    p.key(SDL_SCANCODE_LSHIFT, false);
    p.check(sim.buildings().size() == had + 2 && g.placing() == st, "Shift+click places several");
    p.check(sim.buildings().size() > had && sim.buildings().back().turn == 1, "R turns the building");
    p.tap(SDL_SCANCODE_ESCAPE); p.tap(SDL_SCANCODE_ESCAPE); p.frames(2);
    // How much the placing preview costs while the mouse moves
    p.click(g.buttonPoint(st));
    float slowest = 0, sum = 0; int slow = 0, free = 0;
    p.tap(SDL_SCANCODE_ESCAPE); collect(sim.data().buildings[st].cost); look(home, 100); p.click(g.buttonPoint(st));
    for (int i = 0; i < 240; i++) {
        const glm::vec2 m(view.x * (0.15f + 0.7f * float(i % 48) / 48), view.y * (0.15f + 0.12f * float(i / 48)));
        glm::vec3 on(0);
        if (g.camera().pickGround(m * density, g.ground(), on)) free += sim.canPlace(0, st, toSim({on.x, on.z})) == Placing::Ok;
        p.move(m);
        const auto t0 = std::chrono::steady_clock::now();
        g.update(1.f / 60);
        const float ms = std::chrono::duration<float, std::milli>(std::chrono::steady_clock::now() - t0).count();
        slowest = std::max(slowest, ms); sum += ms; slow += ms > 3;
    }
    std::printf("  placing preview: %.2f ms a frame on average, %.1f ms at worst, %d of 240 frames over 3 ms, %d spots free\n", double(sum / 240), double(slowest), slow, free);
    p.check(free > 20 && sum / 240 < 3, "the placing preview stays quick over free ground");
    p.tap(SDL_SCANCODE_ESCAPE); p.tap(SDL_SCANCODE_ESCAPE);
    // The idle counter in the bar
    p.tap(SDL_SCANCODE_A, SDL_KMOD_LCTRL); p.tap(SDL_SCANCODE_X); p.tap(SDL_SCANCODE_ESCAPE);
    p.wait(3, [] { return false; });
    p.click(g.buttonPoint(101));
    p.check(g.selection().ids().size() == sim.units().size(), "clicking the idle counter selects the idle rovers");
    p.tap(SDL_SCANCODE_ESCAPE); p.tap(SDL_SCANCODE_I);
    p.check(g.selection().ids().size() == sim.units().size(), "and so does I");
    std::printf("  after %u s: %d people, oxygen %d (%+d a minute), ice %d, regolith %d, metals %d, %zu buildings\n", sim.tick() / 20, sim.colony(0).people, sim.colony(0).wholeOxygen(), sim.colony(0).oxygenMake - sim.colony(0).oxygenUse, stock(Ice), stock(Regolith), stock(Metals), sim.buildings().size());
    first.checks += p.checks; first.failures += p.failures;
}

// A short day, night and storm over a ready-made base.
void skyPart(Player& first, const std::string& data, u64 seed, uint32_t w, uint32_t h, float density) {
    std::printf("Day, night and storm\n");
    Game g(data, seed, 0, Game::Mode::Sandbox, [](GameData& d) { SkyParams& k = d.sky; k.dayTicks = 120 * 20; k.sunTicks = 60 * 20; k.startTicks = 20 * 20; k.firstStorm = 125 * 20; k.warning = 10 * 20; k.stormMin = k.stormMax = 25 * 20; });
    g.resize(w, h, density);
    g.edgePan = false; g.showHelp = false;
    g.start(first.r); g.audio = &Player::ears(); g.setVolume(2);
    g.demoBase(12);
    Player p{&g, first.r, first.dir};
    const Sim& sim = g.sim();
    const Deposit* near = nullptr;
    for (const Deposit& d : sim.deposits()) if (d.kind != Ice && d.amount > 0 && (!near || dist2(d.pos, sim.buildings()[0].pos) < dist2(near->pos, sim.buildings()[0].pos))) near = &d;
    g.camera().lookAt(toMetres(near->pos), 60, 0.55f); p.frames(10);
    p.tap(SDL_SCANCODE_A, SDL_KMOD_LCTRL);
    p.click(g.screenPoint(g.sitePoint(near->pos)), SDL_BUTTON_RIGHT);
    p.tap(SDL_SCANCODE_ESCAPE);
    const i32 day = sim.colony(0).powerMake;
    p.check(day > 60 && !sim.night(), "solar fields work by day");
    p.wait(33, [] { return false; });
    p.shot("14_evening");
    p.check(p.wait(60, [&] { return sim.night(); }), "night falls");
    p.wait(18, [] { return false; });
    p.check(sim.colony(0).powerMake == 20, "at night only the lander makes power");
    p.shot("15_night_digging");
    g.camera().lookAt(toMetres(sim.buildings()[0].pos), 95, 0.55f); p.frames(10);
    p.shot("16_night_base");
    p.check(p.wait(90, [&] { return !sim.night(); }), "the sun comes up again");
    p.wait(25, [&] { return sim.weather().from > sim.tick() && sim.weather().from - sim.tick() < 100; });
    p.shot("17_storm_warning");
    p.check(p.heard(Sound::StormWarning) == 1 && Player::ears().mixer().loopVolume(Sound::Storm) < 0.01f, "a siren warns of it");
    p.check(p.wait(60, [&] { return sim.storm(); }), "the storm arrives");
    const i32 before = sim.colony(0).powerMake;
    p.wait(1, [] { return false; });
    p.check(sim.colony(0).powerMake < before / 2 + 12, "and dims the solar fields");
    p.wait(11, [] { return false; });
    p.shot("18_storm");
    p.check(Player::ears().mixer().loopVolume(Sound::Storm) > 0.6f && p.heard(Sound::Thunder) >= 1, "the storm can be heard");
    p.tap(SDL_SCANCODE_M); p.check(g.volume() == 1, "M turns the sound down"); p.tap(SDL_SCANCODE_M); p.check(g.volume() == 0, "and off");
    p.click(g.buttonPoint(134)); p.check(g.volume() == 2, "a click on the speaker turns it on again");
    p.check(p.wait(40, [&] { return !sim.storm(); }), "it passes");
    p.check(p.wait(12, [&] { return Player::ears().mixer().loopVolume(Sound::Storm) < 0.01f; }), "and falls silent");
    first.checks += p.checks; first.failures += p.failures;
}

// Drones: the pad and its button, gathering over a cliff, a storm, and what they refuse to do.
void dronePart(Player& first, const std::string& data, u64 seed, uint32_t w, uint32_t h, float density) {
    std::printf("Drones\n");
    Game g(data, seed, 0, Game::Mode::Sandbox, [](GameData& d) { SkyParams& k = d.sky; k.dayTicks = 700 * 20; k.sunTicks = 420 * 20; k.startTicks = 100 * 20; k.firstStorm = 150 * 20; k.warning = 10 * 20; k.stormMin = k.stormMax = 30 * 20; k.meteorFirst = 1000000; d.colony.droneTicks = 40; d.colony.start = {450, 450, 450}; d.buildings[0].store = 5000; });
    g.resize(w, h, density);
    g.edgePan = false; g.showHelp = false;
    g.start(first.r); g.audio = &Player::ears(); g.setVolume(2);
    g.demoBase(9);
    Player p{&g, first.r, first.dir};
    const Sim& sim = g.sim();
    const auto never = [] { return false; };
    const Vec2i home = sim.buildings()[0].pos; const u8 kind = typeId(g, "dronepad");
    bool open = false; Vec2i spot{};
    for (i32 r = 4; r < 24 && !open; r++) for (i32 y = -r; y <= r && !open; y++) for (i32 x = -r; x <= r && !open; x += std::abs(y) == r ? 1 : 2 * r) { spot = {home.x + x * 4 * kMetre, home.y + y * 4 * kMetre}; open = sim.canPlace(0, kind, spot) == Placing::Ok; }
    g.camera().lookAt(toMetres(spot), 60, 0.55f); p.frames(12);
    p.click(g.buttonPoint(kind)); p.check(g.placing() == kind, "the drone pad is in the menu");
    const glm::vec2 q = g.screenPoint(g.sitePoint(sim.snap(kind, spot))); p.move(q); p.frames(20); p.click(q); p.frames(10);
    p.tap(SDL_SCANCODE_ESCAPE); p.tap(SDL_SCANCODE_ESCAPE);
    const Building* pad = nullptr; for (const Building& b : sim.buildings()) if (b.type == kind) pad = &b;
    p.check(pad != nullptr, "it is built");
    if (pad) {
        const Vec2i at = pad->pos;
        p.click(g.screenPoint(g.sitePoint(at) + glm::vec3(0, 1, 0))); p.frames(3);
        for (int i = 0; i < 4; i++) { p.click(g.buttonPoint(104)); p.frames(6); }
        p.shot("19_drone_pad_panel");
        p.check(p.wait(30, [&] { return sim.fleet(0, true) == 4 && sim.units().size() == 10; }) && g.told("A new drone is ready"), "its button builds four drones");
        p.tap(SDL_SCANCODE_ESCAPE); p.wait(3, never);
        g.camera().lookAt(toMetres(at), 32, 0.55f); p.frames(12); p.shot("19a_drones_on_pad");
        std::vector<UnitId> who; for (const Unit& u : sim.units()) if (sim.flies(u)) who.push_back(u.id);
        g.selection().set(who); p.frames(3);
        const Deposit* near = nullptr;
        for (const Deposit& d : sim.deposits()) if (d.kind == Metals && d.amount > 0 && (!near || dist2(d.pos, home) < dist2(near->pos, home))) near = &d;
        const Vec2i pile = near->pos; const i32 had = sim.colony(0).whole(Metals);
        g.camera().lookAt(toMetres(pile), 60, 0.55f); p.frames(10);
        p.click(g.screenPoint(g.sitePoint(pile)), SDL_BUTTON_RIGHT); p.frames(4);
        p.check(sim.find(who[0])->work.job == Job::Gather, "a right-click sends them gathering");
        const auto loading = [&] { int n = 0; for (UnitId i : who) n += sim.find(i)->work.phase == Phase::Load && sim.find(i)->work.timer > 0; return n; };
        g.camera().lookAt(toMetres(pile), 30, 0.55f);
        p.check(p.wait(40, [&] { return loading() >= 3; }), "they hover over the deposit and load");
        p.check(g.peopleOut() == 0, "nobody has to get out");
        p.wait(4, never); p.shot("19b_drones_loading");
        p.wait(6, never); p.shot("19c_drones_winch_up");
        p.wait(20, [&] { return sim.find(who[0])->work.cargo > 0 && dist(sim.find(who[0])->pos, pile) > 20 * kMetre; });
        g.camera().lookAt(toMetres(sim.find(who[0])->pos), 45, 0.55f); p.frames(2); p.shot("19d_drones_carrying");
        g.camera().lookAt(toMetres(home), 45, 0.55f);
        p.wait(20, [&] { const Work& k = sim.find(who[0])->work; return k.phase == Phase::Unload && k.timer > 0; }); p.frames(25); p.shot("19e_drones_unloading");
        p.check(p.wait(40, [&] { return sim.colony(0).whole(Metals) > had; }), "and bring it home");
        p.check(p.wait(200, [&] { return sim.storm(); }), "a storm comes");
        p.frames(3); const bool told = g.told("drones stay down");
        p.wait(16, never);
        int down = 0; for (UnitId i : who) down += sim.find(i)->grounded && dist(sim.find(i)->pos, sim.find(i)->rest) < kMetre / 2;
        p.check(down == 4 && told, "it keeps them on the ground");
        g.camera().lookAt(toMetres(sim.find(who[0])->pos), 45, 0.55f); g.selection().set({who[0]}); p.frames(12); p.shot("19f_drones_in_storm");
        p.tap(SDL_SCANCODE_ESCAPE);
        p.wait(40, [&] { return !sim.storm(); });
        const i32 then = sim.colony(0).whole(Metals);
        p.check(p.wait(90, [&] { return sim.colony(0).whole(Metals) > then; }), "afterwards they go on by themselves");
        p.check(p.wait(420, [&] { return sim.night() && !sim.storm(); }), "night falls");
        p.wait(20, never);
        p.wait(60, [&] { return loading() >= 2; }); p.wait(3, never);
        g.camera().lookAt(toMetres(pile), 38, 0.55f); p.frames(12); p.shot("19g_drones_at_night");
    }
    first.checks += p.checks; first.failures += p.failures;
}

// Meteors, the first steps for new players, the reactor, and what the ages change in the look of a colony.
// The made-up green Mars: everything can be drawn, and the red Mars comes back exactly as it was.
void livingPart(Player& first, const std::string& data, u64 seed, uint32_t w, uint32_t h, float density) {
    std::printf("Plants, water and weather\n");
    Renderer& r = first.r;
    Game g(data, seed, 0, Game::Mode::Sandbox, [](GameData& d) { d.sky.dayTicks = 0; });
    g.ownLiving = false; g.resize(w, h, density); g.edgePan = false; g.showHelp = false; g.start(r); g.demoBase(12);
    Player p{&g, r, first.dir};
    g.camera().lookAt(toMetres(g.sim().terrain().start()), 200, 0.55f); p.frames(60);
    const auto picture = [&](const std::string& name) { p.shot(name); std::ifstream f(p.dir + "/" + name + ".png", std::ios::binary); return std::string(std::istreambuf_iterator<char>(f), {}); };
    const auto green = [&] { greenWorld(r, g.sim().terrain(), g.sim().waterPlan(), 1000, 0.9f, {}); };
    const auto clear = [&] { r.setPlants({}); r.setWater({}, {}); r.climate = {}; r.snapClimate(); };
    clear(); // the game before had weather of its own
    const std::string red = picture("47_before_green");
    green();
    p.check(picture("47_green") != red && r.stats().plants > 300, "plants, water and rain are drawn");
    clear(); // the game has not moved on: only what the green Mars left behind could differ
    p.check(picture("47_red_again") == red, "without them the red Mars is exactly as before");
    green(); p.frames(30);
    p.check(r.stats().plants > 300 && r.climate.rain > 0.8f, "they stay until they are set again");
    clear();
    float most = 0, last = -9, near = 99;
    for (float t = 0; t < 600; t += 0.05f) { float since = 0; most = std::max(most, Renderer::lightning(t, 1, &since)); if (since < 0.05f) { if (t - last > 0.1f) near = std::min(near, t - last); last = t; } }
    p.check(most > 0.6f && most <= 1 && near > 2.3f && Renderer::lightning(3, 0) <= 0, "lightning never flashes twice within two seconds");
    first.checks += p.checks; first.failures += p.failures;
}

// Lakes and rivers of a real game: they fill while it rains, rovers ford, a pump stands on the shore.
void waterPart(Player& first, const std::string& data, u64 seed, uint32_t w, uint32_t h, float density) {
    std::printf("Lakes and rivers\n");
    Game g(data, seed, 0, Game::Mode::Sandbox, [](GameData& d) {
        d.sky.dayTicks = 4000 * 20; d.sky.sunTicks = 3900 * 20; d.sky.startTicks = 1200 * 20; d.sky.firstStorm = 1000000; d.sky.meteorGapMax = 0; d.colony.pipeRange = 300 * kMetre;
        ClimateParams& k = d.climate; k.at = {}; k.gapMin = k.gapMax = 10 * 20; k.rainMin = k.rainMax = 40 * 20; k.warning = 5 * 20; k.thunderPct = 0; k.water = 40;
    });
    g.resize(w, h, density); g.edgePan = false; g.showHelp = false; g.start(first.r); g.audio = &Player::ears(); g.setVolume(2);
    g.demoBase(9);
    Player p{&g, first.r, first.dir};
    const Sim& sim = g.sim();
    const auto never = [] { return false; };
    const WaterPlan& plan = sim.waterPlan();
    const Vec2i home = sim.buildings()[0].pos;
    p.check(plan.lakes().size() > 2 && plan.rivers().size() > 2, "the map has room for lakes and rivers");
    size_t near = 0;
    for (size_t l = 1; l < plan.lakes().size(); l++) if (dist2(plan.lakes()[l].deepest, home) < dist2(plan.lakes()[near].deepest, home)) near = l;
    const Vec2i lake = plan.lakes()[near].deepest;
    g.camera().lookAt(toMetres(lake), 170, 0.6f); p.frames(12); p.shot("60_dry_hollow");
    p.check(p.wait(40, [&] { return sim.wetAt(lake) == Wet::Lake; }), "the first rain gathers in the hollow");
    p.check(g.told("Lakes are filling") || g.told("first rivers"), "and that is announced");
    const auto rises = [&] { int n = 0; for (u8 v : sim.waterNow().lake) n += v; return n; };
    p.wait(3, never); p.shot("61_lake_begins");
    const int all = int(plan.lakes().size()) * plan.steps();
    p.check(p.wait(400, [&] { return rises() == all; }), "in the end every lake is full");
    p.wait(200, [&] { return !sim.raining(); }); p.wait(12, never);
    p.shot("62_lake_full");
    { // where a river begins: brooks, and no wide water out of nothing
        const Stream* thin = nullptr;
        for (size_t i = 0; i + plan.rivers().size() < g.streams().size(); i++) if (const Stream& k = g.streams()[i]; k.points.size() > 12 && (!thin || glm::length(glm::vec2(k.points[0].x, k.points[0].z) - toMetres(home)) < glm::length(glm::vec2(thin->points[0].x, thin->points[0].z) - toMetres(home)))) thin = &k;
        p.check(g.streams().size() > plan.rivers().size() + 5 && thin && thin->points[0].w < 1, "rivers begin as thin brooks");
        if (thin) { const glm::vec4 m = thin->points[thin->points.size() / 2]; g.camera().lookAt({m.x, m.z}, 90, 0.6f); p.frames(12); p.shot("62b_brook"); g.camera().lookAt(toMetres(lake), 170, 0.6f); p.frames(12); }
    }
    // A pump on the shore
    const u8 pump = typeId(g, "pump");
    Vec2i spot{-1, -1};
    for (i32 y = -75; y <= 75; y += 4) for (i32 x = -75; x <= 75; x += 4) { const Vec2i q{lake.x + x * kMetre, lake.y + y * kMetre}; if (sim.canPlace(0, pump, q, true) == Placing::Ok && (spot.x < 0 || dist2(q, lake) < dist2(spot, lake)) && sim.canPlace(0, pump, q) == Placing::Ok) spot = q; }
    p.check(spot.x >= 0, "there is room for a pump beside it");
    if (spot.x >= 0) {
        g.camera().lookAt(toMetres(spot), 70, 0.55f); p.frames(12);
        const i32 had = sim.colony(0).whole(Ice);
        p.click(g.buttonPoint(pump)); p.check(g.placing() == pump, "the pump is in the menu");
        const glm::vec2 q = g.screenPoint(g.sitePoint(sim.snap(pump, spot))); p.move(q); p.frames(20); p.shot("63_pump_placing"); p.click(q); p.frames(20);
        p.tap(SDL_SCANCODE_ESCAPE); p.tap(SDL_SCANCODE_ESCAPE);
        p.check(sim.buildings().back().type == pump, "it is built");
        p.check(p.wait(60, [&] { return sim.colony(0).whole(Ice) > had + 5 || sim.colony(0).whole(Ice) >= sim.colony(0).capacity; }), "and brings water");
        p.frames(30); p.shot("64_pump");
    }
    // Across a river. The nearest place where both banks can be driven on
    Vec2i from{}, to{}; i64 least = INT64_MAX; glm::vec2 mid(0);
    const auto open = [&](Vec2i q) { return q.x > 0 && q.y > 0 && q.x < kWorldSize && q.y < kWorldSize && sim.wetAt(q) == Wet::Dry && sim.terrain().region(Terrain::cellIndex(Terrain::cellOf(q).x, Terrain::cellOf(q).y)) == sim.terrain().mainRegion(); };
    for (size_t r = 0; r < plan.rivers().size(); r++) for (size_t i = 3; i + 3 < plan.rivers()[r].points.size(); i++) {
        const auto& pts = plan.rivers()[r].points; const Vec2i c = pts[i].pos, d = normalize(pts[i + 2].pos.x - pts[i - 2].pos.x, pts[i + 2].pos.y - pts[i - 2].pos.y);
        const auto off = [&](i32 m) { return Vec2i{c.x - i32(i64(d.y) * m * kMetre / kDirOne), c.y + i32(i64(d.x) * m * kMetre / kDirOne)}; };
        bool clear = sim.wetAt(c) == Wet::River && dist2(c, home) < least && pts[i].width > 5 * kMetre;
        for (i32 m = 0; m <= 24 && clear; m += 2) for (i32 s : {-1, 1}) { const Vec2i q = off(s * m); clear = clear && (m > 8 ? open(q) : sim.wetAt(q) != Wet::Lake && (sim.wetAt(q) == Wet::River || open(q))); }
        if (clear) { least = dist2(c, home); from = off(-20); to = off(20); mid = toMetres(c); }
    }
    p.check(least < INT64_MAX, "there is a ford");
    if (least < INT64_MAX) {
        g.selection().set({1, 2, 3}); g.camera().lookAt(mid, 60, 0.55f); p.frames(10);
        p.shot("65_river");
        p.click(g.screenPoint(g.sitePoint(from)), SDL_BUTTON_RIGHT);
        p.wait(150, [&] { return dist(sim.find(1)->pos, from) < 12 * kMetre && sim.find(1)->state == UnitState::Idle; });
        p.click(g.screenPoint(g.sitePoint(to)), SDL_BUTTON_RIGHT);
        const auto wet = [&] { int n = 0; for (UnitId i : {1u, 2u, 3u}) n += sim.wetAt(sim.find(i)->pos) == Wet::River; return n; };
        p.check(p.wait(30, [&] { return wet() > 0; }), "rovers drive into the river");
        p.wait(1, never); g.camera().lookAt(mid, 32, 0.5f); p.frames(3); p.shot("66_ford");
        p.check(p.wait(60, [&] { return wet() == 0 && dist(sim.find(1)->pos, to) < 14 * kMetre; }), "and come out on the other side");
        p.tap(SDL_SCANCODE_ESCAPE);
    }
    g.camera().lookAt({512, 512}, 700, 0.9f); p.frames(20); p.shot("67_wet_mars");
    first.checks += p.checks; first.failures += p.failures;
}

void marsPart(Player& first, const std::string& data, u64 seed, uint32_t w, uint32_t h, float density) {
    std::printf("Meteors, first steps and ages\n");
    const glm::vec2 view(float(w) / density, float(h) / density);
    const auto finish = [&](Player& p) { first.checks += p.checks; first.failures += p.failures; };
    const auto never = [] { return false; };
    {
        Game g(data, seed, 0, Game::Mode::Sandbox, [](GameData& d) { SkyParams& k = d.sky; k.dayTicks = 900 * 20; k.sunTicks = 800 * 20; k.startTicks = 150 * 20; k.firstStorm = 1000000; k.meteorFirst = 25 * 20; k.meteorGapMin = k.meteorGapMax = 40 * 20; k.meteorRadius = 13 * kMetre; });
        g.resize(w, h, density); g.edgePan = false; g.showHelp = false; g.start(first.r); g.audio = &Player::ears(); g.setVolume(2);
        g.demoBase(12);
        Player p{&g, first.r, first.dir};
        const Sim& sim = g.sim();
        const size_t falls = p.heard(Sound::Meteor), blows = p.heard(Sound::Impact);
        p.check(p.wait(40, [&] { return sim.meteorComing(); }), "a meteor is on its way");
        const Vec2i where = sim.meteor().where; const u32 at = sim.meteor().at;
        g.camera().lookAt(toMetres(where), 75, 0.55f); p.wait(2, never);
        p.check(g.told("Meteor!"), "its place is marked and announced");
        p.shot("50_meteor_warning");
        p.wait(20, [&] { return sim.tick() + 6 >= at; }); p.shot("51_meteor_falls");
        p.wait(5, [&] { return sim.tick() > at; }); p.frames(5); p.shot("52_meteor_flash");
        p.frames(35); p.shot("52b_meteor_strikes");
        std::printf("  heard %zu falling, %zu striking\n", p.heard(Sound::Meteor) - falls, p.heard(Sound::Impact) - blows);
        p.check(p.heard(Sound::Meteor) == falls + 1 && p.heard(Sound::Impact) == blows + 1, "it can be heard falling and striking");
        p.check(g.painted(3) > 60, "it leaves a burnt crater");
        const auto hurt = [&]() -> const Building* { for (const Building& b : sim.buildings()) if (b.hurt) return &b; return nullptr; };
        p.check(p.wait(500, [&] { return hurt() != nullptr; }) && g.told("A meteor has hit"), "sooner or later a building is damaged");
        if (const Building* b = hurt()) {
            const u32 id = b->id;
            g.camera().lookAt(toMetres(b->pos), 60, 0.55f); p.wait(4, never);
            p.shot("53_damaged");
            p.tap(SDL_SCANCODE_A, SDL_KMOD_LCTRL);
            p.click(g.screenPoint(g.sitePoint(b->pos) + glm::vec3(0, 1, 0)), SDL_BUTTON_RIGHT);
            p.check(p.wait(120, [&] { const Building* n = sim.findBuilding(id); return n && n->done && !n->hurt; }), "rovers repair it");
            p.tap(SDL_SCANCODE_ESCAPE); p.tap(SDL_SCANCODE_ESCAPE);
        }
        // The reactor
        const Vec2i home = sim.buildings()[0].pos; const u8 kind = typeId(g, "reactor");
        bool open = false; Vec2i spot{};
        for (i32 r = 4; r < 24 && !open; r++) for (i32 y = -r; y <= r && !open; y++) for (i32 x = -r; x <= r && !open; x += std::abs(y) == r ? 1 : 2 * r) { spot = {home.x + x * 4 * kMetre, home.y + y * 4 * kMetre}; open = sim.canPlace(0, kind, spot) == Placing::Ok; }
        g.camera().lookAt(toMetres(spot), 60, 0.55f); p.frames(12);
        const i32 had = sim.colony(0).powerMake;
        p.tap(SDL_SCANCODE_B); p.tap(SDL_SCANCODE_RIGHTBRACKET); p.check(g.placing() == typeId(g, "atmosphere"), "B then ] chooses the last building"); p.tap(SDL_SCANCODE_ESCAPE);
        p.tap(SDL_SCANCODE_B); p.tap(SDL_SCANCODE_BACKSLASH); p.check(g.placing() == kind, "B then \\ chooses the nuclear reactor");
        const glm::vec2 q = g.screenPoint(g.sitePoint(spot)); p.move(q); p.frames(20); p.click(q); p.frames(10);
        p.tap(SDL_SCANCODE_ESCAPE);
        p.check(p.wait(60, [&] { return sim.colony(0).powerMake >= had + 100; }), "it makes power");
        p.frames(20); p.shot("54_reactor");
        finish(p);
    }
    {
        Game g(data, seed, 0, Game::Mode::Match, [](GameData& d) { d.sky.dayTicks = 0; }, {0, 1});
        g.resize(w, h, density); g.edgePan = false; g.guideOn = true; g.start(first.r);
        Player p{&g, first.r, first.dir};
        const Sim& sim = g.sim();
        p.frames(10); p.tap(SDL_SCANCODE_H); p.frames(6);
        p.check(g.goal() == 0, "a new player is told where to begin");
        p.shot("55_first_steps");
        p.tap(SDL_SCANCODE_A, SDL_KMOD_LCTRL); p.frames(4);
        p.check(g.goal() == 1, "with rovers selected comes the next step");
        const Deposit* near = nullptr;
        for (const Deposit& d : sim.deposits()) if (d.kind == Metals && (!near || dist2(d.pos, sim.buildings()[0].pos) < dist2(near->pos, sim.buildings()[0].pos))) near = &d;
        g.camera().lookAt(toMetres(near->pos), 60, 0.55f); p.frames(12);
        p.click(g.screenPoint(g.sitePoint(near->pos)), SDL_BUTTON_RIGHT); p.frames(10);
        p.check(g.goal() == 2, "once they dig, building comes next");
        p.shot("56_first_steps_build");
        p.click(g.buttonPoint(139)); p.frames(3);
        p.check(!g.settings.guide && g.buttonPoint(140).x > 0 && g.buttonPoint(139).x < 0, "a click on its corner folds the goal away");
        p.shot("56b_goal_folded");
        p.click(g.buttonPoint(140)); p.frames(3);
        p.check(g.settings.guide && g.goal() == 2, "and a click on what is left brings it back");
        p.click(g.buttonPoint(141)); p.frames(3); p.shot("56c_goal_list");
        p.check(g.panelsApart(), "all goals of the chapter fit beside everything else");
        p.click(g.buttonPoint(141)); p.frames(3);
        finish(p);
    }
    { // the computer plays for us, with quick ages
        Game g(data, seed, 0, Game::Mode::Match, [](GameData& d) { for (auto& a : d.ages) { a.ticks = 100; a.buildings = a.people = a.techs = 0; a.cost = {}; } d.sky.firstStorm = 1000000; d.sky.meteorGapMax = 0; d.match.siteAge = 9; d.match.terraform /= 6; d.match.people = 300; d.colony.start = {900, 900, 900}; d.buildings[0].store = 2500; }, {0, 2, false, true});
        g.resize(w, h, density); g.edgePan = false; g.showHelp = false; g.start(first.r);
        Player p{&g, first.r, first.dir};
        const Sim& sim = g.sim();
        const Vec2i home = sim.buildings()[0].pos;
        const auto at = [&](const char* id) { for (const Building& b : sim.buildings()) if (b.done && b.type == typeId(g, id)) return b.pos; return home; };
        const auto day = [&] { for (int i = 0; i < 40 && (sim.night() || sim.timeOfDay() < 60 * 20); i++) g.skip(15); };
        p.frames(6); p.check(g.painted(0) + g.painted(1) + g.painted(2) == 0, "at the landing the ground is untouched");
        g.skip(150); g.camera().lookAt(toMetres(home), 85, 0.55f); p.frames(12);
        p.check(sim.colony(0).age >= 1, "the ages go by");
        for (int i = 0; i < 40 && sim.colony(0).age < 3; i++) g.skip(30);
        day(); g.camera().lookAt(toMetres(home), 95, 0.55f); p.frames(20);
        p.check(sim.colony(0).age == 3 && g.painted(1) > 800, "a grown colony has paved streets");
        const float green = float(g.painted(2));
        for (int i = 0; i < 100 && sim.result().how == Win::None && (at("atmosphere") == home || g.greenShare() < 0.7f); i++) g.skip(30);
        day(); g.camera().lookAt(toMetres(at("greenhouse")), 80, 0.55f); p.wait(4, never);
        std::printf("  after %u min: planet %.0f%% breathable, %zu m2 paved, %zu m2 green\n", sim.tick() / 1200, double(g.greenShare() * g.greenShare() * 100), g.painted(1), g.painted(2));
        p.check(g.greenShare() > 0.3f && float(g.painted(2)) > green && g.painted(2) > 200, "and green spreads as the air thickens");
        p.shot("57_green_mars");
        finish(p);
    }
}

// Planting by hand, the air meter, the first rain, and playing on after a win.
void gardenPart(Player& first, const std::string& data, u64 seed, uint32_t w, uint32_t h, float density) {
    std::printf("Garden\n");
    using S = Game::Screen;
    const auto change = [](GameData& d) { // moss at once, the rest soon; a win by people after some minutes
        d.climate.at = {0, 30, 60, 10, 40, 1000}; d.climate.gapMin = d.climate.gapMax = 600; d.climate.warning = 200;
        d.sky.firstStorm = 1000000; d.sky.meteorGapMax = 0; d.sky.dayTicks = d.sky.sunTicks = 400000; d.sky.startTicks = 200000;
        d.colony.start = {900, 900, 900}; d.buildings[0].store = 2000; d.buildings[0].terraform = 1; d.match.terraform = 6;
    };
    Game g(data, seed, 0, Game::Mode::Match, change, {0, 1});
    g.folder = first.dir + "/garden_home"; std::filesystem::remove_all(g.folder);
    g.resize(w, h, density); g.edgePan = false; g.showHelp = false; g.guideOn = true; g.start(first.r); g.audio = &Player::ears(); g.setVolume(2);
    Player p{&g, first.r, first.dir};
    const Sim& sim = g.sim();
    const Vec2i home = sim.buildings()[0].pos;
    const auto count = [&](u8 kind) { int n = 0; for (const Plant& q : sim.plants()) n += q.kind == kind && q.owner == 0; return n; };
    const auto spot = [&](glm::vec2 q) { glm::vec3 hit; return g.camera().pickGround(q * density, g.ground(), hit) ? sim.canPlant(0, Moss, toSim({hit.x, hit.z})) : Placing::Outside; };
    const glm::vec2 view(float(w) / density, float(h) / density);
    p.frames(12); g.camera().lookAt(toMetres(home), 70, 0.55f); p.frames(12);
    p.check(sim.stage(SMoss) && !sim.stage(SBushes) && g.buttonPoint(161).x > 0, "thicker air opens a row for planting");
    p.click(g.buttonPoint(162)); p.frames(2);
    p.check(!g.planting(), "bushes still wait for more air");
    p.check(!g.grassShown().empty() && std::none_of(g.grassShown().begin(), g.grassShown().end(), [](u8 n) { return n > 0; }), "and so does the grass");
    p.click(g.buttonPoint(390)); p.frames(2);
    p.check(g.infoOpen() == 390, "the air has a card"); p.shot("58_card_air");
    p.tap(SDL_SCANCODE_ESCAPE); p.frames(2);
    p.frames(60); // the view has come to rest
    // An area of free ground: a rectangle between two corners
    glm::vec2 a(-1), b(-1);
    for (float y = view.y * 0.2f; y < view.y * 0.6f && a.x < 0; y += 12) for (float x = view.x * 0.25f; x < view.x * 0.7f && a.x < 0; x += 12) {
        bool good = !g.onInterface({x, y}) && !g.onInterface({x + 144, y + 72}); for (int i = 0; i <= 8; i++) for (int k = 0; k <= 4; k++) good = good && spot({x + float(i) * 18, y + float(k) * 18}) == Placing::Ok;
        if (good) { a = {x, y}; b = {x + 144, y + 72}; }
    }
    p.check(a.x > 0, "there is room for plants near the lander");
    p.click(g.buttonPoint(161)); p.frames(2);
    p.check(g.planting() == Moss, "a click chooses moss");
    p.move(g.screenPoint(g.sitePoint(home))); p.frames(4);
    p.shot("59_cannot_plant");
    const i32 ice = sim.colony(0).whole(Ice);
    p.move(a); p.button(a, SDL_BUTTON_LEFT, true); p.move(b); p.frames(2); p.button(b, SDL_BUTTON_RIGHT, true); p.button(b, SDL_BUTTON_LEFT, false); p.frames(8);
    p.check(!count(Moss) && g.planting() == Moss, "a right-click takes the area back, and nothing is planted");
    p.drag(a, b, "60_planting"); p.frames(30);
    const int planted = count(Moss);
    p.check(planted >= 8 && sim.colony(0).whole(Ice) <= ice - planted * sim.data().climate.plants[Moss].cost[Ice] + 5, "dragging plants a whole area, each square paid for");
    p.check(!g.planting(), "and ends planting");
    p.tap(SDL_SCANCODE_V); p.check(g.planting() == Moss, "V plants too");
    p.click(g.screenPoint(g.sitePoint(home))); p.frames(6);
    p.check(count(Moss) == planted, "nothing grows on a building");
    p.tap(SDL_SCANCODE_ESCAPE); p.check(!g.planting() && g.screen() == S::None, "Escape cancels planting");
    // A big area, around the lander
    p.tap(SDL_SCANCODE_V); g.camera().lookAt(toMetres(home), 120, 0.55f); p.frames(12);
    const i32 left = sim.colony(0).whole(Ice), each = sim.data().climate.plants[Moss].cost[Ice];
    p.drag({view.x * 0.22f, view.y * 0.3f}, {view.x * 0.8f, view.y * 0.6f}, "60_planting_much");
    p.check(count(Moss) < planted + 25, "a big area is ordered bit by bit"); p.frames(60);
    const int more = count(Moss) - planted, spent = left - sim.colony(0).whole(Ice);
    std::printf("          %d squares more for %d ice\n", more, spent);
    p.check(more > 40 && std::abs(spent - more * each) <= 10 && sim.plantAt(Sim::squareOf(home)).kind == 0, "and all of it is planted, around the lander");
    g.camera().lookAt(toMetres(home), 70, 0.55f); p.frames(12);
    // The air thickens until it rains
    p.check(p.wait(200, [&] { return sim.raining() && sim.rain() > 500; }), "clouds come, and the first rain");
    p.frames(60); p.check(first.r.climate.rain > 0.5f && first.r.climate.cloud > 0.5f, "and they can be seen"); p.shot("61_first_rain");
    p.wait(60, [&] { return false; });
    p.check(first.r.stats().plants > 0 && count(Moss) >= planted, "what was planted can be seen growing");
    p.check(std::any_of(g.grassShown().begin(), g.grassShown().end(), [](u8 n) { return n > 0; }), "grass comes up by itself as the air thickens");
    p.shot("62_green_ground");
    for (int i = 0; i < 40 && sim.result().how == Win::None; i++) g.skip(20);
    p.check(g.screen() == S::None && sim.result().winner == 0 && sim.result().how == Win::Terraform && !g.chapterCard().empty(), "alone, a full share of the air is a milestone, and the game goes on");
    p.frames(4); p.shot("63_milestone_air");
    p.click(g.buttonPoint(151)); p.frames(4); p.check(g.chapterCard().empty(), "its card closes with a click");
    const i64 water = sim.waterFallen(); const u32 won = sim.result().tick;
    g.skip(120); p.frames(4);
    p.check(g.screen() == S::None && sim.waterFallen() > water && sim.result().tick == won, "Mars goes on changing, and the result stands");
    p.check(g.saveGame(SaveKind::Own) && g.loadGame(listSaves(g.folder + "/saves")[0].file) && (p.frames(4), g.screen() == S::None), "loading such a game does not bring the end screen back");
    std::filesystem::remove_all(g.folder);
    first.failures += p.failures; first.checks += p.checks;
}

// The air can be breathed: no more space suits, and houses where the domes stood.
void cityPart(Player& first, const std::string& data, u64 seed, uint32_t w, uint32_t h, float density) {
    std::printf("City\n");
    using S = Game::Screen;
    const auto change = [](GameData& d) { // breathable after two minutes
        d.sky.firstStorm = 1000000; d.sky.meteorGapMax = 0; d.sky.dayTicks = d.sky.sunTicks = 400000; d.sky.startTicks = 200000;
        d.colony.start = {900, 900, 900}; d.buildings[0].store = 2000; d.buildings[0].terraform = 1; d.match.terraform = 2;
        d.climate.gapMin = d.climate.gapMax = 1000000;
        for (BuildingType& t : d.buildings) if (t.id == "dome") { t.age = 0; t.buildTicks = 100; }
    };
    Game g(data, seed, 0, Game::Mode::Match, change, {0, 1});
    g.folder = first.dir + "/city_home"; std::filesystem::remove_all(g.folder);
    g.resize(w, h, density); g.edgePan = false; g.showHelp = false; g.start(first.r); g.audio = &Player::ears(); g.setVolume(2);
    Player p{&g, first.r, first.dir};
    const Sim& sim = g.sim();
    const Vec2i home = sim.buildings()[0].pos;
    const u8 dome = typeId(g, "dome");
    std::vector<UnitId> all; for (const Unit& u : sim.units()) all.push_back(u.id);
    for (int n = 0; n < 2; n++) { // two domes side by side
        Command c; c.type = CommandType::Place; c.building = dome; c.units = all;
        for (i32 r = 4; r < 20 && !c.target.x; r++) for (i32 y = -r; y <= r && !c.target.x; y++) for (i32 x = -r; x <= r; x++)
            if (const Vec2i q = sim.snap(dome, {home.x + x * 4 * kMetre, home.y + y * 4 * kMetre}); sim.canPlace(0, dome, q) == Placing::Ok) { c.target = q; break; }
        g.issue(c); p.frames(6);
    }
    const auto done = [&] { int n = 0; for (const Building& b : sim.buildings()) n += b.type == dome && b.done; return n; };
    p.check(p.wait(60, [&] { return done() == 2; }) && !g.homesShown() && !g.city().open(), "two domes stand while the air is thin");
    const auto dig = [&] {
        Command c; c.type = CommandType::Gather; c.units = all; const Deposit* near = nullptr;
        for (const Deposit& d : sim.deposits()) if (d.amount > 0 && (!near || dist2(d.pos, home) < dist2(near->pos, home))) near = &d;
        c.object = near->id; g.issue(c);
        return near->pos;
    };
    const i32 housing = sim.colony(0).housing;
    const Vec2i pile = dig();
    p.check(p.wait(50, [&] { return g.peopleOut() >= 2; }) && g.suitsOut() == g.peopleOut(), "whoever goes out wears a space suit");
    g.camera().lookAt(toMetres(home), 75, 0.55f); p.frames(12); p.shot("63a_domes");
    for (int i = 0; i < 200 && sim.result().how == Win::None; i++) g.skip(1);
    p.check(g.screen() == S::None && sim.air() == 1000 && g.city().open() && g.told("can be breathed"), "the air can be breathed, and the game says so");
    p.check(!g.homesShown() && !g.trucksShown() && !g.modernShown(), "nothing changes all at once");
    const i32 tanks = sim.colony(0).wholeOxygen();
    p.frames(4);
    const int out = g.suitsOut(); int before = out; bool fewer = true;
    p.check(g.screen() == S::None, "the match goes on");
    p.check(p.wait(City::kSpread + City::kDown + City::kUp + 2, [&] { fewer = fewer && g.suitsOut() <= before; before = g.suitsOut(); return g.homesShown() == 2; }) && done() == 2, "houses replace both domes");
    p.check(g.trucksShown() == int(all.size()) && g.modernShown() == 1, "every rover is a truck now, and a town hall stands where they landed");
    p.check(sim.colony(0).housing == housing, "and just as many people live there");
    g.camera().lookAt(toMetres(home), 75, 0.55f); p.frames(60); p.shot("63b_houses");
    p.check(!g.pipesDrawn(), "the pipes are under the ground");
    p.check(p.wait(60, [&] { return g.residentsOut().size() >= 2; }), "residents go out");
    bool clear = true, moved = false; size_t most = 0; std::vector<glm::vec2> last;
    p.wait(40, [&] {
        const auto now = g.residentsOut(); most = std::max(most, now.size());
        for (const glm::vec2& q : now) { const glm::vec2 c = glm::abs(q - toMetres(home)); clear = clear && std::max(c.x, c.y) > float(sim.typeOf(sim.buildings()[0]).size) - 0.5f; } // a cell is 2 m
        if (now.size() == last.size() && !now.empty()) moved = moved || glm::length(now[0] - last[0]) > 0.01f;
        last = now; return false;
    });
    p.check(clear && moved && most <= 6, "they walk round the lander, not through it");
    p.wait(40, [&] { return g.residentsOut().size() >= 3; });
    if (!g.residentsOut().empty()) { g.camera().lookAt(g.residentsOut()[0], 28, 0.55f); p.frames(12); } p.shot("63f_residents");
    dig();
    p.check(p.wait(90, [&] { fewer = fewer && g.suitsOut() <= before; before = g.suitsOut(); return g.peopleOut() >= 2 && !g.suitsOut(); }) && fewer, "nobody puts on a space suit any more");
    g.camera().lookAt(toMetres(pile), 16, 0.9f); p.frames(12); p.shot("63c_everyday_clothes");
    p.check(first.r.stats().people > 0, "people in everyday clothes can be seen");
    p.check(sim.breathable() && sim.colony(0).oxygenUse == 0 && sim.colony(0).wholeOxygen() >= tanks, "and oxygen is free");
    p.click(g.buttonPoint(384)); p.frames(2); p.shot("63e_oxygen_free"); p.tap(SDL_SCANCODE_ESCAPE); p.frames(2);
    const Building* b = nullptr; for (const Building& q : sim.buildings()) if (q.type == dome) b = &q;
    g.camera().lookAt(toMetres(b->pos), 45, 0.55f); p.frames(12); p.click(g.screenPoint(g.sitePoint(b->pos) + glm::vec3(0, 2, 0))); p.frames(2);
    p.check(g.selectedBuilding() == b->id, "a click chooses the houses"); p.shot("63d_homes_card");
    p.check(g.saveGame(SaveKind::Own) && g.loadGame(listSaves(g.folder + "/saves")[0].file) && (p.frames(4), g.homesShown() == 2 && g.modernShown() == 1 && g.trucksShown() == int(all.size())), "a saved game opens with its houses");
    std::filesystem::remove_all(g.folder);
    first.failures += p.failures; first.checks += p.checks;
}

// Everything an airless base had, refitted: what stands there, what drives there, and what it is called.
void cityWorks(Player& first, const std::string& data, u64 seed, uint32_t w, uint32_t h, float density) {
    std::printf("City works\n");
    static const char* const kinds[] = {"greenhouse", "storage", "battery", "refinery", "garage", "lab", "solar", "dome", "reactor"};
    const auto change = [](GameData& d) {
        d.sky.firstStorm = 100000000; d.sky.meteorGapMax = 0; d.sky.dayTicks = 600 * 20; d.sky.sunTicks = 300 * 20; d.sky.startTicks = 0;
        d.colony.startPeople = 18; d.colony.foodUse = d.colony.waterUse = 0; d.colony.start = {900, 900, 900}; d.buildings[0].housing = 18; d.buildings[0].powerMake = 400; d.buildings[0].store = 2000;
        d.buildings[0].terraform = 2; d.match.terraform = 10; // breathable after five minutes
        d.climate.gapMin = d.climate.gapMax = 1000000000;
        for (BuildingType& t : d.buildings) { t.age = 0; t.buildTicks = 20; t.cost = {}; }
    };
    Game g(data, seed, 0, Game::Mode::Match, change, {0, 1});
    g.resize(w, h, density); g.edgePan = false; g.showHelp = false; g.start(first.r);
    Player p{&g, first.r, first.dir};
    const Sim& sim = g.sim();
    const Vec2i home = sim.buildings()[0].pos;
    std::vector<UnitId> all; for (const Unit& u : sim.units()) all.push_back(u.id);
    for (const char* kind : kinds) {
        Command c; c.type = CommandType::Place; c.building = typeId(g, kind); c.units = all;
        for (i32 r = 4; r < 24 && !c.target.x; r++) for (i32 y = -r; y <= r && !c.target.x; y++) for (i32 x = -r; x <= r; x++)
            if (const Vec2i q = sim.snap(c.building, {home.x + x * 4 * kMetre, home.y + y * 4 * kMetre}); sim.canPlace(0, c.building, q) == Placing::Ok) { c.target = q; break; }
        g.issue(c); p.frames(6); g.skip(20);
    }
    const auto stands = [&](const char* kind) { for (const Building& b : sim.buildings()) if (b.type == typeId(g, kind) && b.done) return &b; return static_cast<const Building*>(nullptr); };
    bool every = true; for (const char* k : kinds) every = every && stands(k);
    p.check(every && !g.city().open() && !g.modernShown() && !g.trucksShown() && g.cardText(300 + typeId(g, "garage")).find("Rover garage") == 0, "a whole base stands, with its old names");
    for (int i = 0; i < 400 && sim.result().how == Win::None; i++) g.skip(1);
    p.frames(34);
    g.skip(int(City::kSpread + City::kDown + City::kUp) + 2); p.frames(4);
    p.check(g.modernShown() == 7 && g.homesShown() == 1 && g.trucksShown() == int(all.size()), "town hall, farm, warehouse, substation, factory, depot and university have replaced it");
    // No card may speak of what is gone, nor lose its text or run over the edge
    std::string old, bad;
    for (int t = 300; t < 395; t++) {
        const std::string text = g.cardText(t);
        for (const char* word : {"over", "reenhouse", "efiner", "Storage", "Lander", "garage", "esearch lab", " labs"}) if (const size_t at = text.find(word); at != std::string::npos && (std::string(word) != "over" || (at && std::tolower(text[at - 1]) == 'r'))) { old += text.substr(0, text.find('|')) + " (" + word + ") "; break; }
        (void)g.cardFits(t, bad);
    }
    p.check(old.empty(), "no card speaks of rovers or greenhouses any more" + (old.empty() ? "" : ": " + old));
    p.check(bad.empty(), "and every card fits" + (bad.empty() ? "" : ": " + bad));
    g.camera().lookAt(toMetres(home), 95, 0.55f); p.frames(30); p.shot("64a_city_works");
    // Trucks fetch, tip and go again
    Command c; c.type = CommandType::Gather; c.units = all; const Deposit* near = nullptr;
    for (const Deposit& d : sim.deposits()) if (d.amount > 0 && d.kind == Regolith && (!near || dist2(d.pos, home) < dist2(near->pos, home))) near = &d;
    c.object = near->id; g.issue(c);
    const auto tipping = [&] { for (const Unit& u : sim.units()) if (u.work.phase == Phase::Unload && u.work.timer > 0 && u.work.cargo) return &u; return static_cast<const Unit*>(nullptr); };
    p.check(g.mostTipped() == 0, "a truck on the road keeps its bed down");
    p.check(p.wait(150, [&] { return tipping() && g.mostTipped() > 0.6f; }), "trucks tip their load out");
    if (const Unit* u = tipping()) { g.camera().lookAt(toMetres(u->pos), 26, 1.2f); p.frames(12); p.shot("64b_truck_tips"); }
    p.check(p.wait(20, [&] { return g.mostTipped() == 0; }) || tipping(), "and lower the bed again");
    p.drag(g.screenPoint(g.sitePoint(sim.units()[0].pos)) - glm::vec2(50, 50), g.screenPoint(g.sitePoint(sim.units()[0].pos)) + glm::vec2(50, 50)); p.frames(4);
    g.camera().lookAt(toMetres(sim.units()[0].pos), 40, 0.55f); p.frames(10); p.shot("64c_trucks");
    p.tap(SDL_SCANCODE_ESCAPE);
    for (const char* kind : {"garage", "greenhouse", "refinery", "lab"}) {
        const Building* b = stands(kind);
        g.camera().lookAt(toMetres(b->pos), 45, 0.55f); p.frames(12); p.click(g.screenPoint(g.sitePoint(b->pos) + glm::vec3(0, 1.5f, 0))); p.frames(2);
        p.check(g.selectedBuilding() == b->id, std::string("a click chooses what was the ") + kind); p.shot(std::string("64d_") + kind);
    }
    for (int i = 0; i < 1500 && !(sim.night() && sim.timeOfDay() > 420 * 20 && sim.timeOfDay() < 520 * 20); i++) g.skip(1);
    g.camera().lookAt(toMetres(home), 80, 0.55f); p.frames(20); p.shot("64e_city_night");
    first.failures += p.failures; first.checks += p.checks;
}

// The age after the last one: at 100% air the atmosphere plant stops, the City age opens, and there is more to study.
void cityAge(Player& first, const std::string& data, u64 seed, uint32_t w, uint32_t h, float density) {
    std::printf("City age\n");
    static const char* const kinds[] = {"atmosphere", "lab", "garage", "greenhouse", "storage", "refinery", "solar", "dome", "dome", "battery"};
    const auto change = [](GameData& d) {
        d.sky.firstStorm = 100000000; d.sky.meteorGapMax = 0; d.sky.dayTicks = d.sky.sunTicks = 400000; d.sky.startTicks = 200000;
        d.colony.startPeople = 26; d.colony.foodUse = d.colony.waterUse = 0; d.colony.start = {3000, 3000, 3000};
        d.buildings[0].housing = 26; d.buildings[0].powerMake = 400; d.buildings[0].store = 5000;
        d.match.terraform = 5; d.climate.gapMin = d.climate.gapMax = 1000000000; // breathable after five minutes
        for (BuildingType& t : d.buildings) { t.age = 0; t.buildTicks = 20; t.cost = {}; }
        for (size_t i = 1; i < 4; i++) { AgeType& a = d.ages[i]; a.cost = {}; a.ticks = 20; a.buildings = a.people = a.techs = 0; }
        d.ages[4].buildings = 10; d.ages[4].techs = 1; d.ages[4].ticks = 100;
        for (TechType& t : d.techs) t.ticks = 60;
    };
    Game g(data, seed, 0, Game::Mode::Match, change, {0, 1});
    g.resize(w, h, density); g.edgePan = false; g.showHelp = false; g.guideOn = true; g.start(first.r);
    Player p{&g, first.r, first.dir};
    const Sim& sim = g.sim();
    const Vec2i home = sim.buildings()[0].pos;
    std::vector<UnitId> all; for (const Unit& u : sim.units()) all.push_back(u.id);
    for (const char* kind : kinds) {
        Command c; c.type = CommandType::Place; c.building = typeId(g, kind); c.units = all;
        for (i32 r = 4; r < 24 && !c.target.x; r++) for (i32 y = -r; y <= r && !c.target.x; y++) for (i32 x = -r; x <= r; x++)
            if (const Vec2i q = sim.snap(c.building, {home.x + x * 4 * kMetre, home.y + y * 4 * kMetre}); sim.canPlace(0, c.building, q) == Placing::Ok) { c.target = q; break; }
        g.issue(c); p.frames(6); g.skip(20);
    }
    p.check(sim.colony(0).buildings == int(std::size(kinds)), "a base with an atmosphere plant stands");
    const auto id = [&](const char* n) { for (size_t i = 0; i < sim.data().techs.size(); i++) if (sim.data().techs[i].id == n) return int(i); return -1; };
    p.tap(SDL_SCANCODE_T); p.frames(3);
    for (int age = 1; age < 4; age++) { p.click(g.buttonPoint(103)); p.frames(4); p.wait(5, [&] { return sim.colony(0).age == age; }); p.frames(3); }
    p.check(sim.colony(0).age == 3, "three ages go by");
    p.click(g.buttonPoint(200 + id("crops"))); p.frames(4); p.wait(10, [&] { return sim.colony(0).has(size_t(id("crops"))); }); p.frames(2);
    p.check(g.buttonPoint(200 + id("tall")).x < 0 && g.buttonPoint(200 + id("panels")).x > 0, "the city's studies stay out of the way until then");
    p.shot("66a_city_locked");
    p.click(g.buttonPoint(103)); p.frames(4);
    p.check(!sim.colony(0).advancing && sim.canAdvance(0) == Sim::Blocked::Air, "in thin air the City age cannot begin");
    const Building* plant = nullptr; for (const Building& b : sim.buildings()) if (b.type == typeId(g, "atmosphere")) plant = &b;
    const u32 plantId = plant->id;
    p.check(plant->running == Running::Working && g.buttonPoint(typeId(g, "atmosphere")).x < 0, "the plant is at work, under the panel");
    p.tap(SDL_SCANCODE_T); p.frames(2);
    p.check(g.buttonPoint(typeId(g, "atmosphere")).x > 0, "and on offer in the bar");
    const int crew = sim.colony(0).crew;
    for (int i = 0; i < 500 && sim.result().how == Win::None; i++) g.skip(1);
    p.frames(30); p.shot("66b_breathable"); p.check(g.screen() == Game::Screen::None && !g.chapterCard().empty() && g.panelsApart(), "a card tells that the air can be breathed, clear of everything else"); p.click(g.buttonPoint(151)); p.frames(4);
    p.check(g.told("shuts down") && sim.findBuilding(plantId)->running == Running::Resting && sim.colony(0).crew < crew, "at 100% the plant shuts down, and the game says so");
    p.check(g.buttonPoint(typeId(g, "atmosphere")).x < 0 && g.buttonPoint(typeId(g, "dome")).x > 0, "nobody can order another one");
    g.skip(int(City::kSpread + City::kDown + City::kUp) + 2); p.frames(4);
    g.camera().lookAt(toMetres(sim.findBuilding(plantId)->pos), 60, 0.55f); p.frames(12);
    p.click(g.screenPoint(g.sitePoint(sim.findBuilding(plantId)->pos) + glm::vec3(0, 2, 0))); p.frames(3);
    p.check(g.selectedBuilding() == plantId, "a click chooses the silent plant"); p.shot("66c_plant_at_rest");
    std::string bad; for (int t = 300; t < 395; t++) (void)g.cardFits(t, bad);
    p.check(bad.empty(), "every card fits" + (bad.empty() ? "" : ": " + bad));
    p.check(g.cardText(300 + typeId(g, "atmosphere")).find("stands still") != std::string::npos, "its card tells what became of it");
    p.tap(SDL_SCANCODE_ESCAPE); p.tap(SDL_SCANCODE_T); p.frames(3); p.shot("66d_city_ready");
    p.check(g.buttonPoint(200 + id("seals")).y > 0 && g.buttonPoint(200 + id("seals")).y < float(h) / density - 8, "the last study is inside the window");
    p.check(g.buttonPoint(200 + id("tall")).x > 0 && g.buttonPoint(200 + id("scrubbers")).x < 0 && g.buttonPoint(200 + id("crops")).x < 0, "its studies show now; what is done or no use is gone");
    p.click(g.buttonPoint(103)); p.frames(4);
    p.check(sim.colony(0).advancing > 0 && p.wait(20, [&] { return sim.colony(0).age == 4; }), "a click starts the City age"); p.frames(3);
    const int homes = sim.colony(0).housing;
    p.click(g.buttonPoint(200 + id("tall"))); p.frames(4);
    p.check(p.wait(15, [&] { return sim.colony(0).has(size_t(id("tall"))); }), "tall houses are studied"); p.frames(4);
    p.check(sim.colony(0).housing > homes, "and give more homes"); p.shot("66e_city_age");
    p.tap(SDL_SCANCODE_T);
    p.frames(4); p.shot("66f_chapter_city");
    p.check(g.chapterCard().find("City") != std::string::npos && g.panelsApart(), "a card opens the chapter of the city");
    p.click(g.buttonPoint(151)); p.frames(3);
    p.check(g.chapterCard().empty() && g.goal() == 0 && g.goalText().find("school") != std::string::npos, "and in the city there is something to do: a school");
    p.click(g.buttonPoint(141)); p.frames(3); p.shot("66g_city_goals"); p.check(g.panelsApart(), "with all its goals in a list");
    first.failures += p.failures; first.checks += p.checks;
}

// An airport in the green city: it needs a long, level place, planes bring people and cargo by themselves, and wait while it storms.
void airportPart(Player& first, const std::string& data, u64 seed, uint32_t w, uint32_t h, float density) {
    std::printf("Airport\n");
    const auto change = [](GameData& d) {
        d.sky.firstStorm = 1400 * 20; d.sky.stormMin = d.sky.stormMax = 80 * 20; d.sky.meteorGapMax = 0; d.sky.dayTicks = 100000 * 20; d.sky.sunTicks = 90000 * 20; d.sky.startTicks = 30000 * 20;
        d.colony.startPeople = 18; d.colony.foodUse = d.colony.waterUse = 0; d.colony.pipeRange = 400 * kMetre; d.colony.startFood = 1000; d.colony.start = {3000, 3000, 3000};
        BuildingType& lander = d.buildings[0]; lander.housing = 70; lander.powerMake = 400; lander.store = 5000; lander.sight = 300 * kMetre; lander.terraform = d.match.terraform * 4; lander.foodStore = 3000;
        d.climate.gapMin = d.climate.gapMax = 1 << 28; d.climate.thunderPct = 0;
        for (BuildingType& t : d.buildings) if (t.id == "pad" || t.id == "airport" || t.id == "dome") { t.age = 0; t.buildTicks = 20; if (t.id == "dome") t.cost = {}; }
    };
    Game g(data, seed, 0, Game::Mode::Match, change, {0, 1});
    g.resize(w, h, density); g.edgePan = false; g.showHelp = false; g.start(first.r);
    Player p{&g, first.r, first.dir};
    const Sim& sim = g.sim();
    const auto never = [] { return false; };
    const auto leave = [&] { first.failures += p.failures; first.checks += p.checks; };
    const u8 airport = typeId(g, "airport"), pad = typeId(g, "pad");
    const Vec2i home = sim.buildings()[0].pos;
    for (int i = 0; i < 60 && sim.result().how == Win::None; i++) g.skip(1);
    p.frames(34);
    for (int i = 0; i < 300 && !sim.breathable(); i++) g.skip(1);
    g.skip(80); // the domes have turned into houses
    const auto find = [&](u8 type, i32 turn, Placing want, i32 from) {
        for (i32 r = from; r < 60; r++) for (i32 y = -r; y <= r; y++) for (i32 x = -r; x <= r; x += std::abs(y) == r ? 1 : 2 * r) {
            const Vec2i q = sim.snap(type, {home.x + x * 4 * kMetre, home.y + y * 4 * kMetre});
            if (q.x < 60 * kMetre || q.y < 60 * kMetre || q.x > 960 * kMetre || q.y > 960 * kMetre) continue;
            if (sim.canPlace(0, type, q, true, turn) == want && (want != Placing::Ok || sim.canPlace(0, type, q, false, turn) == want)) return q;
        }
        return Vec2i{-1, -1};
    };
    const auto put = [&](u8 type) {
        Command c; c.type = CommandType::Place; c.building = type; c.target = find(type, 0, Placing::Ok, 3);
        for (const Unit& u : sim.units()) c.units.push_back(u.id);
        g.issue(c); g.skip(1);
        for (int i = 0; i < 200 && !sim.buildings().back().done; i++) g.skip(1);
        return sim.buildings().back().id;
    };
    const u32 old = put(pad); put(typeId(g, "dome"));
    const i32 across = 1;                               // turned once with R
    const Vec2i spot = find(airport, across, Placing::Ok, 6), rough = find(airport, across, Placing::Uneven, 6);
    p.check(sim.breathable() && spot.x >= 0 && rough.x >= 0, "there is a long, level place within reach");
    if (spot.x < 0 || rough.x < 0) { leave(); return; }
    const auto point = [&](Vec2i q) { return g.screenPoint(g.sitePoint(q)); };
    const auto at = [&](Vec2i q, float dist) { g.camera().lookAt(toMetres(q), dist, 0.55f); p.frames(12); };
    at(rough, 110);
    p.click(g.buttonPoint(airport)); p.check(g.placing() == airport, "the airport is in the bar");
    p.tap(SDL_SCANCODE_R); p.move(point(rough)); p.frames(12); p.shot("68a_airport_uneven");
    p.click(point(rough)); p.frames(6); p.check(sim.airfields().empty(), "on rough ground it cannot stand");
    at(spot, 110); p.wait(1, never); p.move(point(spot)); p.frames(12); p.shot("68b_airport_placing");
    p.click(point(spot)); p.frames(6); p.tap(SDL_SCANCODE_ESCAPE); p.tap(SDL_SCANCODE_ESCAPE);
    p.check(sim.airfields().size() == 1, "on level ground it can");
    if (sim.airfields().empty()) { leave(); return; }
    const u32 id = sim.airfields()[0].building;
    p.check(sim.findBuilding(id)->turn == across, "R has turned it");
    for (int i = 0; i < 300 && !sim.findBuilding(id)->done; i++) g.skip(1);
    g.skip(1); p.frames(12);
    p.check(sim.findBuilding(old)->running == Running::Resting && sim.canPlace(0, pad, home) == Placing::PadOver, "the landing pad rests, and no other is needed");
    const auto field = [&] { return *sim.airfield(id); };
    // Its far end answers to a click as well as its middle
    const Vec2i end{spot.x, spot.y + 30 * kMetre};
    p.click(g.screenPoint(g.sitePoint(end) + glm::vec3(0, 1, 0))); p.frames(3);
    p.check(g.selectedBuilding() == id && g.buttonPoint(170).x > 0 && g.buttonPoint(172).x > 0, "a click on its end opens its card, with a button for each supply");
    p.click(g.buttonPoint(170)); p.frames(8); p.check(field().cargo == Ice, "ice is chosen"); p.shot("68c_airport_card");
    const auto until = [&](u8 kind, int left) { for (int i = 0; i < 300 && !(field().coming == kind && field().left(sim.data().colony.flightTicks) < (left + 1) * kTicksPerSecond); i++) g.skip(1); return field().coming == kind; };
    p.check(until(PeopleFlight, 20) && !g.planesAt().empty(), "a plane with people comes into sight");
    p.wait(8, never); g.camera().lookAt({g.planesAt().back().first.x, g.planesAt().back().first.z}, 60, 0.55f); p.frames(8); p.shot("68d_plane_coming");
    at(spot, 95);
    const i32 people = sim.colony(0).people;
    p.check(p.wait(20, [&] { return sim.colony(0).people > people; }) && sim.colony(0).people >= people + 2, "it lands, and a group of people gets out"); p.check(g.told("arrived by plane"), "which is told");
    p.check(!g.planesAt().empty() && g.planesAt()[0].second == PeopleFlight, "the plane stands at the terminal");
    p.wait(1, never); p.shot("68e_airport"); g.camera().lookAt(toMetres(spot), 38, 0.9f); p.frames(12); p.shot("68f_terminal"); at(spot, 95);
    p.wait(18, never); p.shot("68g_takeoff");
    p.check(p.wait(14, [&] { for (const auto& [q, kind] : g.planesAt()) if (kind == PeopleFlight) return false; return true; }), "and it flies away again");
    const i32 ice = sim.colony(0).whole(Ice);
    p.check(until(CargoFlight, 6), "a cargo plane comes in between"); p.wait(9, never);
    p.check(sim.colony(0).whole(Ice) == ice + 80, "it brings 80 ice, free"); p.shot("68h_cargo");
    std::string bad; for (int t = 300; t < 395; t++) (void)g.cardFits(t, bad);
    p.check(bad.empty(), "every card fits" + (bad.empty() ? "" : ": " + bad));
    until(PeopleFlight, 12); g.setSky(1.5f, false); p.wait(7, never); p.shot("68i_airport_night"); p.wait(9, never); g.camera().lookAt(toMetres(spot), 42, 0.9f); p.frames(12); p.shot("68j_terminal_night"); g.setSky(-1, false); at(spot, 95);
    for (int i = 0; i < 1500 && !sim.storm(); i++) g.skip(1);
    g.skip(30); at(spot, 95); p.wait(6, never);
    p.check(sim.storm() && !field().coming && field().since > 30 * 20 - 1 && g.planesAt().empty(), "in a dust storm no plane comes"); p.click(g.screenPoint(g.sitePoint(spot) + glm::vec3(0, 1, 0))); p.frames(6); p.shot("68k_airport_storm");
    while (sim.storm()) g.skip(1);
    p.check(until(PeopleFlight, 20) || until(CargoFlight, 20), "and afterwards they fly again");
    leave();
}

// What a city needs before more people come: a school with children in its yard, a clinic, a second kind of food; and the end of the chapter.
void needsPart(Player& first, const std::string& data, u64 seed, uint32_t w, uint32_t h, float density) {
    std::printf("What a city needs\n");
    const auto change = [](GameData& d) {
        d.sky.firstStorm = 1 << 28; d.sky.meteorGapMax = 0; d.sky.dayTicks = 100000 * 20; d.sky.sunTicks = 90000 * 20; d.sky.startTicks = 30000 * 20;
        d.climate.gapMin = d.climate.gapMax = 1 << 28; d.climate.thunderPct = 0;
        for (size_t i = 0; i < 5; i++) { AgeType& a = d.ages[i]; a.ticks = 20; a.buildings = a.people = a.techs = a.air = 0; a.cost = {}; }
        d.colony.startPeople = 20; d.colony.waterUse = 0; d.colony.pipeRange = 400 * kMetre; d.colony.startFood = 20000; d.colony.start = {5000, 5000, 5000}; d.colony.arriveTicks = 20;
        BuildingType& lander = d.buildings[0]; lander.housing = 170; lander.powerMake = 500; lander.store = 9000; lander.sight = 300 * kMetre; lander.terraform = d.match.terraform * 4; lander.foodStore = 30000;
        for (BuildingType& t : d.buildings) { t.buildTicks = t.buildTicks ? 20 : 0; if (t.id == "dome") t.cost = {}; }
    };
    Game g(data, seed, 0, Game::Mode::Match, change, {0, 1});
    g.resize(w, h, density); g.edgePan = false; g.showHelp = false; g.guideOn = true; g.start(first.r);
    Player p{&g, first.r, first.dir};
    const Sim& sim = g.sim();
    const Colony& c = sim.colony(0);
    const Vec2i home = sim.buildings()[0].pos;
    const auto never = [] { return false; };
    for (int k = 0; k < 4; k++) { Command o; o.type = CommandType::Advance; g.issue(o); g.skip(3); }
    for (int i = 0; i < 300 && !sim.breathable(); i++) g.skip(1);
    g.skip(80); p.frames(20);
    const auto close = [&] { for (int i = 0; i < 8; i++) if (const glm::vec2 q = g.buttonPoint(151); q.x > 0) { p.click(q); p.frames(4); } };
    close();
    p.check(c.age == 4 && c.people == 40 && c.waits == CSchool, "in the city 40 people live without a school, then nobody comes");
    g.camera().lookAt(toMetres(home), 95, 0.55f); p.frames(12); p.shot("71a_waiting_for_a_school");
    p.check(g.panelsApart(), "the reason is on screen, beside everything else");
    const auto put = [&](const char* id, bool shot) { // the way a player does it: a picture in the bar, then the ground
        const u8 type = typeId(g, id);
        Vec2i spot{-1, -1};
        for (i32 r = 4; r < 60 && spot.x < 0; r++) for (i32 y = -r; y <= r && spot.x < 0; y++) for (i32 x = -r; x <= r; x += std::abs(y) == r ? 1 : 2 * r) {
            const Vec2i q = sim.snap(type, {home.x + x * 4 * kMetre, home.y + y * 4 * kMetre});
            if (q.x < 60 * kMetre || q.y < 60 * kMetre || q.x > 960 * kMetre || q.y > 960 * kMetre || sim.canPlace(0, type, q, true) != Placing::Ok || sim.canPlace(0, type, q, false) != Placing::Ok) continue;
            spot = q; break;
        }
        g.camera().lookAt(toMetres(spot), 70, 0.55f); p.frames(12);
        p.click(g.buttonPoint(type)); p.frames(3);
        p.check(spot.x >= 0 && g.placing() == type, std::string("the bar offers ") + id);
        const size_t had = sim.buildings().size();
        p.move(g.screenPoint(g.sitePoint(spot))); p.frames(8); p.click(g.screenPoint(g.sitePoint(spot))); p.frames(6); p.tap(SDL_SCANCODE_ESCAPE); p.tap(SDL_SCANCODE_ESCAPE);
        p.check(sim.buildings().size() == had + 1 && sim.buildings().back().type == type, "and it is placed");
        for (int i = 0; i < 300 && !sim.buildings().back().done; i++) g.skip(1);
        if (shot) { p.move({4, float(h) / 2}); p.wait(3, never); }
        return spot;
    };
    std::vector<Vec2i> homes; for (int i = 0; i < 5; i++) homes.push_back(put("dome", false));
    g.skip(80);
    const Vec2i school = put("school", true); close(); g.camera().lookAt(toMetres(school), 40, 0.55f + glm::pi<float>()); p.wait(2, never); p.shot("71b_school");
    p.check(g.childrenOut() >= 8, "children play in the yard"); g.camera().lookAt(toMetres(school) + glm::vec2(3.5f, 0), 15, 0.2f + glm::pi<float>()); p.wait(2, never); p.shot("71c_children");
    p.click(g.screenPoint(g.sitePoint(school) + glm::vec3(-3, 6, 0))); p.frames(6); p.check(g.selectedBuilding() && sim.typeOf(*sim.findBuilding(g.selectedBuilding())).teach, "a click opens its card"); p.shot("71d_school_card"); p.tap(SDL_SCANCODE_ESCAPE);
    for (int i = 0; i < 90; i++) g.skip(1); close();
    p.check(c.people == 60 && c.waits == CClinic, "at 60 people it is a clinic they wait for");
    const Vec2i clinic = put("clinic", true); close(); g.camera().lookAt(toMetres(clinic), 34, 0.55f + 0.7f * glm::pi<float>()); p.frames(12); p.shot("71e_clinic");
    for (int i = 0; i < 90; i++) g.skip(1); close();
    p.check(c.people == 80 && c.waits == CFood, "at 80 a second kind of food");
    p.click(g.buttonPoint(386)); p.frames(8); p.shot("71f_people_card"); p.tap(SDL_SCANCODE_ESCAPE);
    for (int i = 0; i < 5; i++) put("greenhouse", false);
    const Vec2i orchard = put("orchard", true); close(); g.camera().lookAt(toMetres(orchard), 40, 0.55f + glm::pi<float>()); p.frames(12); p.shot("71g_orchard");
    for (int i = 0; i < 3; i++) put("orchard", false);
    for (int i = 0; i < 90; i++) g.skip(1); close();
    p.check(c.people == 100 && c.waits == CSchool, "one school is enough for 100"); p.frames(6); p.shot("71h_one_more_school");
    put("school", false); put("clinic", false); put("airport", false);
    std::string bad; for (int t = 300; t < 395; t++) (void)g.cardFits(t, bad);
    p.check(bad.empty(), "every card fits" + (bad.empty() ? "" : ": " + bad));
    p.tap(SDL_SCANCODE_B); p.frames(4); p.shot("71i_all_keys"); p.tap(SDL_SCANCODE_LEFTBRACKET); p.check(g.placing() == typeId(g, "school") || g.placing() == typeId(g, "clinic") || g.placing() == typeId(g, "airport"), "the [ key chooses one of the last buildings"); p.tap(SDL_SCANCODE_ESCAPE); p.tap(SDL_SCANCODE_ESCAPE);
    g.camera().lookAt(toMetres(school), 110, 0.55f);
    for (int i = 0; i < 900 && c.people < 200; i++) { g.skip(1); if (i % 60 == 0) p.frames(2); }
    p.frames(4); p.check(g.buttonPoint(151).x > 0, "and a card says that the city stands");
    std::printf("          %d people of %d, limit %d, %zu buildings\n", c.people, c.housing, c.limit, sim.buildings().size());
    p.check(c.people >= 200, "the city grows to 200");
    p.shot("71j_two_hundred");
    g.setSky(1.5f, false); g.camera().lookAt(toMetres(school), 60, 0.55f); p.wait(3, never); p.shot("71k_school_night");
    first.failures += p.failures; first.checks += p.checks;
}

// The space age: a launch site, and a ship that grows on it with what the stores give, until four people are on board.
void launchPart(Player& first, const std::string& data, u64 seed, uint32_t w, uint32_t h, float density) {
    std::printf("Space age\n");
    const auto change = [](GameData& d) {
        d.sky.firstStorm = 1 << 28; d.sky.meteorGapMax = 0; d.sky.dayTicks = 100000 * 20; d.sky.sunTicks = 90000 * 20; d.sky.startTicks = 30000 * 20;
        d.climate.gapMin = d.climate.gapMax = 1 << 28; d.climate.thunderPct = 0;
        for (auto& a : d.ages) { a.ticks = 20; a.buildings = a.people = a.techs = a.air = 0; a.cost = {}; }
        d.ages[5].people = 40; d.ages[5].cost = {1000, 1000, 1000}; d.ages[5].buildings = 1;
        d.colony.startPeople = 40; d.colony.waterUse = d.colony.foodUse = 0; d.colony.pipeRange = 400 * kMetre; d.colony.startFood = 20000; d.colony.start = {9000, 9000, 9000}; d.colony.arriveTicks = 1 << 28;
        for (auto& f : d.colony.ship.rate) f *= 5;
        BuildingType& lander = d.buildings[0]; lander.housing = 170; lander.powerMake = 500; lander.store = 9000; lander.sight = 300 * kMetre; lander.terraform = d.match.terraform * 4; lander.foodStore = 30000;
        for (BuildingType& t : d.buildings) t.buildTicks = t.launch ? 1200 : t.buildTicks ? 20 : 0;
    };
    Game g(data, seed, 0, Game::Mode::Match, change, {0, 1});
    g.resize(w, h, density); g.edgePan = false; g.showHelp = false; g.guideOn = true; g.start(first.r);
    Player p{&g, first.r, first.dir};
    const Sim& sim = g.sim();
    const Colony& c = sim.colony(0);
    const Vec2i home = sim.buildings()[0].pos;
    const auto never = [] { return false; };
    const auto close = [&] { for (int i = 0; i < 8; i++) if (const glm::vec2 q = g.buttonPoint(151); q.x > 0) { p.click(q); p.frames(4); } };
    const u8 type = typeId(g, "launchsite");
    for (int k = 0; k < 4; k++) { Command o; o.type = CommandType::Advance; g.issue(o); g.skip(3); }
    for (int i = 0; i < 300 && !sim.breathable(); i++) g.skip(1);
    g.skip(80); p.frames(20);
    close();
    const auto nearest = [&](const char* id) {
        const u8 k = typeId(g, id);
        for (i32 r = 4; r < 90; r++) for (i32 y = -r; y <= r; y++) for (i32 x = -r; x <= r; x += std::abs(y) == r ? 1 : 2 * r) {
            const Vec2i q = sim.snap(k, {home.x + x * 4 * kMetre, home.y + y * 4 * kMetre});
            if (q.x < 60 * kMetre || q.y < 60 * kMetre || q.x > 960 * kMetre || q.y > 960 * kMetre) continue;
            if (sim.canPlace(0, k, q, true) == Placing::Ok && sim.canPlace(0, k, q, false) == Placing::Ok) return q;
        }
        return Vec2i{-1, -1};
    };
    { Command o; o.type = CommandType::Place; o.building = typeId(g, "solar"); o.target = nearest("solar"); for (const Unit& u : sim.units()) o.units.push_back(u.id); g.issue(o); for (int i = 0; i < 90 && c.buildings < 1; i++) g.skip(1); }
    p.check(g.buttonPoint(type).x < 0, "no launch site is on offer yet");
    p.tap(SDL_SCANCODE_T); p.frames(8); p.shot("90b_what_the_space_age_needs"); p.click(g.buttonPoint(103)); p.tap(SDL_SCANCODE_ESCAPE); g.skip(3); p.frames(8);
    p.check(c.age == 5 && g.chapterCard().find("Space age") != std::string::npos, "the sixth chapter begins"); p.shot("90c_space_age"); p.check(g.panelsApart(), "its card covers nothing"); close();
    const Vec2i spot = nearest("launchsite");
    p.check(spot.x >= 0 && g.goalText().find("launch site") != std::string::npos, "the next goal is a launch site");
    g.camera().lookAt(toMetres(spot), 120, 0.55f); p.frames(12); p.click(g.buttonPoint(type)); p.frames(3); p.check(g.placing() == type, "the bar offers it");
    p.move(g.screenPoint(g.sitePoint(spot))); p.frames(16); p.shot("90d_where_it_stands"); p.click(g.screenPoint(g.sitePoint(spot))); p.frames(6); p.tap(SDL_SCANCODE_ESCAPE);
    p.check(sim.launchSite(0) != nullptr, "and it is placed"); if (!sim.launchSite(0)) { first.failures += p.failures; first.checks += p.checks; return; }
    const u32 id = sim.launchSite(0)->id;
    for (int i = 0; i < 300 && sim.findBuilding(id)->progress < sim.typeOf(*sim.findBuilding(id)).buildTicks * 45; i++) g.skip(1);
    p.frames(12); p.check(!sim.findBuilding(id)->done && g.goalText().find("Finish") == 0, "it takes a while to build"); p.shot("90e_being_built");
    for (int i = 0; i < 300 && !sim.findBuilding(id)->done; i++) g.skip(1);
    p.check(sim.canPlace(0, type, spot, true) == Placing::OneSite, "one is enough");
    const auto stage = [&](ShipStage s, int part, i64 least) { for (int i = 0; i < 600 && (sim.shipStage(0) < s || (sim.shipStage(0) == s && c.given[part] < least * kSupply)); i++) g.skip(1); return sim.shipStage(0) == s; };
    p.check(stage(ShipHull, ShipMetals, 1900), "metals flow to the hull by themselves"); g.camera().lookAt(toMetres(spot), 150, 0.55f); p.frames(12); p.shot("90f_the_hull_grows");
    p.click(g.screenPoint(g.sitePoint(spot) + glm::vec3(5, 1, 5))); p.frames(6); p.check(g.selectedBuilding() == id && g.buttonPoint(178).x > 0, "a click opens its card"); p.shot("90g_card"); p.check(g.panelsApart(), "beside everything else");
    p.click(g.buttonPoint(178)); p.wait(0.5f, never); const i64 held = c.given[ShipMetals]; p.wait(5, never);
    p.check(c.shipRest && c.given[ShipMetals] == held, "Pause keeps the supplies at home"); p.shot("90h_paused");
    p.click(g.buttonPoint(178)); p.wait(3, never); p.check(!c.shipRest && c.given[ShipMetals] > held, "and another click lets them flow again"); p.tap(SDL_SCANCODE_ESCAPE);
    p.check(stage(ShipFuel, ShipIce, 2300), "ice fills the tanks"); g.camera().lookAt(toMetres(spot), 90, 0.3f); p.wait(5, never); p.shot("90i_fuel");
    p.check(stage(ShipProvisions, ShipFood, 60), "food follows");
    g.camera().lookAt(toMetres(spot) + glm::vec2(6, 4), 60, -0.5f); int trucks = 0; for (int i = 0; i < 60 && sim.shipStage(0) == ShipProvisions; i++) { p.wait(0.5f, never); if (++trucks == 14) p.shot("90j_food_by_truck"); }
    p.check(stage(ShipCrew, ShipFood, sim.data().colony.ship.need[ShipFood]), "then the crew"); const i32 people = c.people;
    p.wait(11, never); g.camera().lookAt(toMetres(spot) + glm::vec2(-3, 3), 46, 0.3f); p.frames(12); p.shot("90k_the_crew_walks");
    for (int i = 0; i < 200 && sim.shipStage(0) != ShipReady; i++) g.skip(1);
    p.frames(8); p.check(sim.shipStage(0) == ShipReady && c.people >= people - 4 && c.people < people && sim.shipCrew(0) == 4, "four people are on board");
    p.check(g.chapterCard() == "The ship is ready", "and a card says so"); g.camera().lookAt(toMetres(spot), 150, 0.55f); p.frames(12); p.shot("90l_ready"); close();
    std::string bad; for (int t = 300; t < 396; t++) (void)g.cardFits(t, bad);
    p.check(bad.empty(), "every card fits" + (bad.empty() ? "" : ": " + bad));
    p.click(g.screenPoint(g.sitePoint(spot) + glm::vec3(5, 1, 5))); p.frames(6); p.check(g.selectedBuilding() == id && g.buttonPoint(178).x < 0, "nothing is left to pause"); p.tap(SDL_SCANCODE_ESCAPE);
    g.setSky(1.5f, false); p.wait(3, never); p.shot("90m_ready_at_night");
    // The launch: a click on the card, then the player flies
    p.click(g.screenPoint(g.sitePoint(spot) + glm::vec3(5, 1, 5))); p.frames(6); p.check(g.buttonPoint(179).x > 0, "the card offers the launch"); p.shot("91a_launch_the_ship"); p.check(g.panelsApart(), "beside everything else");
    p.click(g.buttonPoint(179)); p.wait(1, [&] { return g.leaving(); });
    const u32 left = sim.tick();
    p.check(g.leaving() && g.voyagePart() == 1 && sim.shipGone(0), "a click, and the player sits in the rocket"); p.frames(60); p.shot("91b_on_the_pad_in_the_city");
    p.check(sim.tick() == left, "the city waits meanwhile");
    p.tap(SDL_SCANCODE_ESCAPE); p.frames(3); p.check(g.flightPaused(), "Escape stops the count"); p.shot("91c_paused"); p.click(g.buttonPoint(144)); p.frames(3); p.check(!g.flightPaused(), "and Go on goes on");
    p.key(SDL_SCANCODE_SPACE, true); p.frames(2); p.key(SDL_SCANCODE_SPACE, false);
    p.wait(3.2f, never); p.key(SDL_SCANCODE_D, true);
    p.check(p.wait(40, [&] { return g.launching() && g.launching()->end == rf::Launch::End::Lost; }), "who strays too far loses the path"); p.key(SDL_SCANCODE_D, false);
    p.wait(2.2f, never); p.shot("91d_off_the_path"); p.check(sim.shipGone(0) && g.buttonPoint(143).x > 0, "nothing is lost: it is flown again"); p.click(g.buttonPoint(143)); p.frames(3);
    p.check(g.leaving() && g.launching() && g.launching()->part == rf::Launch::Part::Ready, "from the start");
    g.autoFly = true;
    const auto high = [&](float metres, const char* name) { p.wait(60, [&] { return !g.launching() || g.launching()->pos.y >= metres; }); p.shot(name); };
    high(4, "91e_lift_off"); high(90, "91f_over_the_tower"); high(420, "91g_above_the_city"); high(1000, "91h_into_the_cloud"); high(2300, "91i_green_mars_below"); high(9000, "91j_higher"); high(32000, "91k_the_second_stage"); high(88000, "91l_the_edge_of_space");
    p.check(p.wait(20, [&] { return g.leaving() && g.voyagePart() == 0; }), "and the closing pictures begin");
    static const char* const pages[] = {"92a_green_mars", "92b_what_they_leave", "92c_earth_grows_green", "92d_saturn_ahead", "92e_four_go_on"};
    for (int i = 0; i < 5; i++) { p.check(g.voyagePage() == i, "picture " + std::to_string(i + 1)); p.wait(i == 4 ? 5.f : 3.5f, never); p.shot(pages[i]); p.tap(SDL_SCANCODE_SPACE); p.frames(3); }
    p.check(!g.leaving() && g.playing() && g.screen() == Game::Screen::None && g.chapterCard() == "On the way to Titan", "then Mars goes on"); p.frames(30); p.shot("92f_back_in_the_city"); p.check(g.panelsApart(), "the card covers nothing"); close();
    p.wait(3, never); p.check(sim.tick() > left + 40, "and time with it");
    g.camera().lookAt(toMetres(spot), 120, 0.55f); p.frames(12); p.click(g.screenPoint(g.sitePoint(spot) + glm::vec3(5, 1, 5))); p.frames(6); p.shot("92g_the_empty_pad");
    p.check(g.buttonPoint(179).x < 0 && g.buttonPoint(180).x > 0, "it can be flown once more"); p.click(g.buttonPoint(180)); p.frames(4); p.check(g.leaving(), "from the card");
    p.click(g.buttonPoint(150)); p.frames(3); p.check(g.leaving() && g.voyagePart() == 0, "the launch can be skipped"); p.click(g.buttonPoint(150)); p.frames(3); p.check(!g.leaving() && g.playing(), "and the pictures too");
    first.failures += p.failures; first.checks += p.checks;
}

// A marina in the green city: it needs a lake, its boats sail out by themselves, and come home when it thunders.
void marinaPart(Player& first, const std::string& data, u64 seed, uint32_t w, uint32_t h, float density) {
    std::printf("Marina\n");
    const auto change = [](GameData& d) {
        d.sky.firstStorm = 100000000; d.sky.meteorGapMax = 0; d.sky.dayTicks = 1200 * 20; d.sky.sunTicks = 1100 * 20; d.sky.startTicks = 0;
        d.colony.startPeople = 18; d.colony.foodUse = d.colony.waterUse = 0; d.colony.pipeRange = 400 * kMetre; d.colony.startFood = 0; d.colony.start = {3000, 3000, 3000};
        BuildingType& lander = d.buildings[0]; lander.housing = 18; lander.powerMake = 400; lander.store = 5000; lander.sight = 300 * kMetre; lander.terraform = d.match.terraform * 4; lander.foodStore = 3000;
        ClimateParams& k = d.climate; k.gapMin = k.gapMax = 150 * 20; k.rainMin = k.rainMax = 70 * 20; k.thunderPct = 100; k.water = 40;
        for (BuildingType& t : d.buildings) if (t.id == "dome" || t.id == "marina") { t.age = 0; t.buildTicks = 20; if (t.id == "dome") t.cost = {}; }
        d.colony.boatTicks = 10 * 20;
    };
    Game g(data, seed, 0, Game::Mode::Match, change, {0, 1});
    g.resize(w, h, density); g.edgePan = false; g.showHelp = false; g.start(first.r);
    Player p{&g, first.r, first.dir};
    const Sim& sim = g.sim();
    const auto never = [] { return false; };
    const u8 marina = typeId(g, "marina");
    const Vec2i home = sim.buildings()[0].pos;
    for (int i = 0; i < 60 && sim.result().how == Win::None; i++) g.skip(1);
    p.frames(34);
    const auto rises = [&] { int n = 0; for (u8 v : sim.waterNow().lake) n += v; return n; };
    for (int i = 0; i < 900 && rises() < int(sim.waterPlan().lakes().size()) * sim.waterPlan().steps(); i++) g.skip(1);
    for (int i = 0; i < 200 && (sim.raining() || sim.shower().from - sim.tick() < 60 * 20); i++) g.skip(1);
    // The nearest shore, and dry land well away from any
    Vec2i spot{-1, -1}, dry{-1, -1};
    for (i32 r = 4; r < 90; r++) for (i32 y = -r; y <= r; y++) for (i32 x = -r; x <= r; x += std::abs(y) == r ? 1 : 2 * r) {
        const Vec2i q = sim.snap(marina, {home.x + x * 4 * kMetre, home.y + y * 4 * kMetre});
        if (q.x < 30 * kMetre || q.y < 30 * kMetre || q.x > 990 * kMetre || q.y > 990 * kMetre) continue;
        const Placing ok = sim.canPlace(0, marina, q, true);
        if (spot.x < 0 && ok == Placing::Ok && sim.canPlace(0, marina, q) == Placing::Ok) spot = q;
        if (dry.x < 0 && ok == Placing::NeedsLake) dry = q;
    }
    p.check(sim.breathable() && spot.x >= 0 && dry.x >= 0, "there is a shore within reach");
    if (spot.x < 0 || dry.x < 0) { first.failures += p.failures; first.checks += p.checks; return; }
    const auto point = [&](Vec2i q) { return g.screenPoint(g.sitePoint(q)); };
    g.camera().lookAt(toMetres(dry), 70, 0.55f); p.frames(12);
    p.click(g.buttonPoint(marina)); p.check(g.placing() == marina, "the marina is in the bar");
    p.move(point(dry)); p.frames(4); p.click(point(dry)); p.frames(6);
    p.check(sim.harbours().empty(), "on dry land it cannot stand"); p.shot("67a_marina_dry");
    g.camera().lookAt(toMetres(spot), 75, 0.55f); p.frames(12);
    p.wait(3, never); p.move(point(spot)); p.frames(6); p.shot("67b_marina_placing");
    p.click(point(spot)); p.frames(6); p.tap(SDL_SCANCODE_ESCAPE); p.tap(SDL_SCANCODE_ESCAPE);
    p.check(sim.harbours().size() == 1, "by the lake it can");
    if (sim.harbours().empty()) { first.failures += p.failures; first.checks += p.checks; return; }
    const u32 id = sim.harbours()[0].building;
    for (int i = 0; i < 300 && !sim.findBuilding(id)->done; i++) g.skip(1);
    p.frames(12);
    p.click(g.screenPoint(g.sitePoint(sim.findBuilding(id)->pos) + glm::vec3(0, 1.5f, 0))); p.frames(3);
    p.check(g.selectedBuilding() == id && g.buttonPoint(104).x > 0, "a click opens its card, with a button for boats");
    const i32 metals = sim.colony(0).whole(Metals);
    for (int i = 0; i < 4; i++) { p.click(g.buttonPoint(104)); p.frames(4); }
    p.check(sim.findBuilding(id)->queue + sim.harbour(id)->boats == std::min(3, sim.lakeFeeds(sim.harbour(id)->lake)) && sim.colony(0).whole(Metals) == metals - 80 * (sim.findBuilding(id)->queue + sim.harbour(id)->boats), "three boats are ordered and paid for, not a fourth");
    p.shot("67c_boats_ordered");
    p.wait(40, [&] { return sim.harbour(id)->boats >= 1; }); p.check(g.told("goes fishing"), "a new boat is announced");
    while (sim.findBuilding(id)->queue) g.skip(1);
    const auto calm = [&] { for (int i = 0; i < 400 && (sim.raining() || sim.shower().from - sim.tick() < 85 * 20); i++) g.skip(1); };
    const int boats = sim.harbour(id)->boats;
    calm();
    p.check(p.wait(75, [&] { return g.boatsOut() >= std::min(2, boats); }), "they sail out by themselves");
    const auto wet = [&] { for (glm::vec2 b : g.boatsAt()) if (sim.wetAt(toSim(b)) != Wet::Lake) return false; return true; };
    g.skip(1);
    p.check(wet() && sim.colony(0).foodMake == boats * 8, "on the water, and bring in fish");
    glm::vec2 mid = toMetres(spot); for (glm::vec2 b : g.boatsAt()) mid += b; mid /= float(boats + 1);
    g.camera().lookAt(mid, 95, 0.55f); p.wait(9, never); p.shot("67d_marina");
    g.camera().lookAt(g.boatsAt()[0], 26, 0.45f); p.frames(12); p.shot("67e_boat");
    std::string bad; for (int t = 300; t < 395; t++) (void)g.cardFits(t, bad);
    p.check(bad.empty(), "every card fits" + (bad.empty() ? "" : ": " + bad));
    calm(); p.wait(35, never);
    g.setSky(1.5f, false); g.camera().lookAt(mid, 80, 0.55f); p.wait(8, never); p.shot("67f_marina_night");
    g.setSky(-1, false);
    for (int i = 0; i < 300 && !sim.thunder(); i++) g.skip(1);
    p.check(p.wait(68, [&] { return g.boatsOut() == 0; }), "when it thunders they come home");
    p.check(sim.thunder() && g.boatsOut() == 0 && sim.colony(0).foodMake == 0 && wet(), "and wait at the jetty"); p.shot("67g_marina_storm");
    while (sim.thunder()) g.skip(1);
    p.check(p.wait(60, [&] { return g.boatsOut() > 0; }), "then they go out again");
    // Roads: laid by hand, square by square, with the mouse
    const auto middle = [](Vec2i q) { return Vec2i{q.x * Sim::kFogCell + Sim::kFogCell / 2, q.y * Sim::kFogCell + Sim::kFogCell / 2}; };
    const auto laid = [&] { int n = 0; for (u8 v : sim.roads()) n += v == 1; return n; };
    const Vec2i at = sim.findBuilding(id)->pos, near{at.x / Sim::kFogCell, at.y / Sim::kFogCell};
    Vec2i from{-1, -1}, to{-1, -1}; int best = 1 << 30; // five squares across and three down, all of them free, and a branch from the middle
    for (i32 y = near.y - 9; y <= near.y + 9; y++) for (i32 x = near.x - 9; x <= near.x + 9; x++) for (int dx : {-1, 1}) for (int dy : {-1, 1}) {
        bool free = true;
        for (int i = 0; i <= 5; i++) free = free && sim.canRoad(0, true, middle({x + i * dx, y})) == Placing::Ok;
        for (int i = 1; i <= 3; i++) free = free && sim.canRoad(0, true, middle({x + 5 * dx, y + i * dy})) == Placing::Ok && sim.canRoad(0, true, middle({x + 2 * dx, y - i * dy})) == Placing::Ok;
        const int away = std::abs(x + 2 * dx - near.x) + std::abs(y - near.y);
        if (free && away < best) best = away, from = {x, y}, to = {x + 5 * dx, y + 3 * dy};
    }
    p.check(from.x >= 0, "there is room for roads by the marina");
    if (from.x >= 0) {
        const Vec2i mid2{from.x + (to.x > from.x ? 2 : -2), from.y}, end{mid2.x, from.y - (to.y - from.y)};
        g.camera().lookAt((toMetres(middle(from)) + toMetres(middle(to))) / 2.f, 85, 0.55f); p.wait(2, never);
        p.check(g.buttonPoint(164).x > 0 && g.buttonPoint(165).x > 0, "a city has buttons for roads");
        const i32 had = sim.colony(0).whole(Regolith);
        p.click(g.buttonPoint(164)); p.check(g.planting() == kLayRoad, "a click takes up the road tool");
        p.drag(point(middle(from)), point(middle(to)), "67h_road_drag"); p.frames(20);
        p.check(laid() == 9 && sim.colony(0).whole(Regolith) == had - 9 * 5, "dragging lays a road round a corner, each square paid for");
        p.tap(SDL_SCANCODE_L); p.drag(point(middle(mid2)), point(middle(end)), "67i_road_branch"); p.frames(20);
        p.check(laid() == 12 && !g.planting(), "L lays roads too, and a branch joins on");
        p.wait(1, never); p.shot("67j_roads");
        const auto view = [&] { g.camera().lookAt((toMetres(middle(from)) + toMetres(middle(to))) / 2.f, 85, 0.55f); p.wait(2, never); };
        g.camera().lookAt(toMetres(at), 75, 0.55f); p.wait(2, never); // in small windows a panel may have been over it
        p.tap(SDL_SCANCODE_L); p.move(point(at)); p.frames(4); p.shot("67k_road_refused"); p.click(point(at)); p.frames(6);
        p.check(laid() == 12 && sim.canRoad(0, true, at) == Placing::Occupied, "never through a building"); p.tap(SDL_SCANCODE_ESCAPE); view();
        p.click(g.buttonPoint(165)); p.drag(point(middle(to)), point(middle({to.x, from.y})), "67l_road_lift"); p.frames(20);
        p.check(laid() == 8, "they can be taken up again");
        // A home on a road takes its place
        const u8 dome = typeId(g, "dome");
        Vec2i on{-1, -1};
        for (i32 i = 0; i < i32(sim.roads().size()); i++) if (const Vec2i q = middle({i % Sim::kFog, i / Sim::kFog}); sim.roads()[size_t(i)] && on.x < 0 && sim.canPlace(0, dome, q) == Placing::Ok) on = q;
        p.check(on.x >= 0, "there is room for a home on a road");
        if (on.x >= 0) {
            Command c; c.type = CommandType::Place; c.building = dome; c.target = on; for (const Unit& u : sim.units()) if (u.owner == 0) c.units.push_back(u.id);
            g.issue(c); p.frames(4);
            p.check(laid() < 8 && !sim.roadAt(Sim::squareOf(on)), "a building takes the place of a road");
            const u32 house = sim.buildings().back().id;
            for (int i = 0; i < 200 && !sim.findBuilding(house)->done; i++) g.skip(1);
            g.skip(3); p.frames(20); p.shot("67m_road_house");
        }
    }
    std::printf("          the ground is %.2f m below the deck of the jetty, at least\n", double(-g.jettyBuried()));
    p.check(g.jettyBuried() < 0, "the jetty is nowhere under the ground");
    first.failures += p.failures; first.checks += p.checks;
}

// A small city by day, at night, in rain and in a thunderstorm; and where the pipes run while one builds.
void cityWeather(Player& first, const std::string& data, u64 seed, uint32_t w, uint32_t h, float density) {
    std::printf("City weather\n");
    const auto change = [](GameData& d) {
        d.sky.firstStorm = 100000000; d.sky.meteorGapMax = 0; d.sky.dayTicks = 600 * 20; d.sky.sunTicks = 300 * 20; d.sky.startTicks = 0;
        d.colony.startPeople = 18; d.colony.foodUse = d.colony.waterUse = 0; d.buildings[0].housing = 18; d.buildings[0].powerMake = 400; // nothing to look after
        d.buildings[0].terraform = d.match.terraform * 4;
        d.climate.gapMin = d.climate.gapMax = 60 * 20; d.climate.rainMin = d.climate.rainMax = 110 * 20; d.climate.thunderPct = 40;
        for (BuildingType& t : d.buildings) if (t.id == "dome" || t.id == "solar") { t.age = 0; t.buildTicks = 20; t.cost = {}; }
    };
    Game g(data, seed, 0, Game::Mode::Match, change, {0, 1});
    g.resize(w, h, density); g.edgePan = false; g.showHelp = false; g.start(first.r);
    Player p{&g, first.r, first.dir};
    const Sim& sim = g.sim();
    const Vec2i home = sim.buildings()[0].pos;
    std::vector<UnitId> all; for (const Unit& u : sim.units()) all.push_back(u.id);
    for (int n = 0; n < 8; n++) {
        Command c; c.type = CommandType::Place; c.building = typeId(g, n == 3 || n == 6 ? "solar" : "dome"); c.units = all;
        for (i32 r = 4; r < 20 && !c.target.x; r++) for (i32 y = -r; y <= r && !c.target.x; y++) for (i32 x = -r; x <= r; x++)
            if (const Vec2i q = sim.snap(c.building, {home.x + x * 4 * kMetre, home.y + y * 4 * kMetre}); sim.canPlace(0, c.building, q) == Placing::Ok) { c.target = q; break; }
        g.issue(c); p.frames(6); g.skip(20);
    }
    for (int i = 0; i < 60 && sim.result().how == Win::None; i++) g.skip(1);
    p.frames(34);
    g.skip(int(City::kSpread) + 40);
    p.check(g.homesShown() == 6 && sim.breathable(), "a small city stands");
    // How many are out, second by second
    double sum[4] = {}; int n[4] = {}; size_t late = 0; int lates = 0;
    const auto kind = [&] { return sim.thunder() ? 3 : sim.raining() ? 2 : sim.night() ? 1 : 0; };
    for (int i = 0, since = 0, was = 0; i < 2400; i++) {
        g.skip(1);
        const int now = kind(); since = now == was ? since + 1 : 0; was = now;
        if (since < 40) continue; // whoever is out already goes on walking
        sum[now] += double(g.residentsOut().size()); n[now]++;
        if (now == 3 && since > 95) late = std::max(late, g.residentsOut().size()), lates++;
    }
    double mean[4]; for (int i = 0; i < 4; i++) mean[i] = n[i] ? sum[i] / n[i] : -1;
    std::printf("          of 18 residents are out: day %.1f, dry night %.1f, rain %.1f, thunderstorm %.1f\n", mean[0], mean[1], mean[2], mean[3]);
    p.check(n[0] && n[1] && n[2] && n[3] && mean[0] > 6 && mean[1] > 1 && mean[1] < mean[0] * 0.8 && mean[2] > 0.5 && mean[2] < mean[0] * 0.8, "fewer go out at night and in rain");
    p.check(lates > 0 && !late, "nobody is left in the streets when a thunderstorm lasts");
    const auto look = [&](const std::function<bool()>& when, const char* shot, float far) {
        for (int i = 0; i < 1500 && !when(); i++) g.skip(1);
        const auto out = g.residentsOut();
        p.check(when() && !out.empty(), std::string("there are residents to look at: ") + shot);
        // Whoever is farthest from any building, so that none is in the way
        glm::vec2 best(0); float room = -1;
        for (const glm::vec2& q : out) { float d = 1e9f; for (const Building& b : sim.buildings()) d = std::min(d, glm::length(q + glm::vec2(4, 6) - toMetres(b.pos))); if (d > room) room = d, best = q; }
        if (!out.empty()) g.camera().lookAt(best, far, 0.55f);
        p.frames(20); p.shot(shot);
    };
    look([&] { return kind() == 0 && g.residentsOut().size() >= 4; }, "63g_city_day", 80);
    look([&] { return kind() == 1 && g.residentsOut().size() >= 3 && sim.timeOfDay() > 420 * 20 && sim.timeOfDay() < 520 * 20; }, "63h_city_night", 80);
    look([&] { return kind() == 1 && g.residentsOut().size() >= 2 && sim.timeOfDay() > 420 * 20 && sim.timeOfDay() < 520 * 20; }, "63i_resident_night", 24);
    look([&] { return kind() == 2 && !sim.night() && sim.rain() > 900 && g.residentsOut().size() >= 2; }, "63j_city_rain", 60);
    look([&] { return kind() == 2 && !sim.night() && sim.rain() > 900 && g.residentsOut().size() >= 1; }, "63k_resident_rain", 24);
    // Placing a building shows where the pipes run
    for (int i = 0; i < 1500 && !(kind() == 0 && sim.timeOfDay() > 60 * 20 && sim.timeOfDay() < 240 * 20); i++) g.skip(1);
    g.camera().lookAt(toMetres(home), 90, 0.55f); p.frames(20);
    const glm::vec2 view(float(w) / density, float(h) / density);
    p.click(g.buttonPoint(typeId(g, "solar"))); p.move({view.x * 0.62f, view.y * 0.45f}); p.frames(6);
    p.shot("63l_pipe_lines");
    // The same with a colony that dies out
    Game dead(data, seed, 0, Game::Mode::Match, [&](GameData& d) { change(d); d.colony.foodUse = 600; d.colony.startFood = 0; d.colony.lossTicks = 20; d.colony.grace[NFood] = 160 * 20; d.match.relief = 0; }, {0, 1});
    dead.resize(w, h, density); dead.edgePan = false; dead.showHelp = false; dead.start(first.r);
    Command c; c.type = CommandType::Place; c.building = typeId(g, "dome"); c.units = all;
    for (const Building& b : sim.buildings()) if (b.type == c.building) { c.target = b.pos; break; }
    dead.issue(c);
    bool lived = false;
    for (int i = 0; i < 300 && dead.sim().colony(0).people; i++) { dead.skip(1); lived = lived || !dead.residentsOut().empty(); }
    dead.skip(2);
    p.check(lived && !dead.sim().colony(0).people && dead.residentsOut().empty(), "nobody walks through a city that has died out");
    first.failures += p.failures; first.checks += p.checks;
}

// Rivals, fog, the small map, key sites, winning and losing; again only with clicks and keys.
void matchPart(Player& first, const std::string& data, u64 seed, uint32_t w, uint32_t h, float density) {
    std::printf("Match\n");
    using S = Game::Screen;
    const glm::vec2 view(float(w) / density, float(h) / density);
    const auto finish = [&](Player& p) { first.checks += p.checks; first.failures += p.failures; };
    {
        Game g(data, seed, 0, Game::Mode::Match, [](GameData& d) { d.sky.dayTicks = 0; d.match.siteAge = 0; }, {1, 1, true});
        g.resize(w, h, density); g.edgePan = false; g.start(first.r);
        Player p{&g, first.r, first.dir};
        const Sim& sim = g.sim();
        p.frames(20);
        p.check(g.screen() == S::Start && sim.tick() == 0, "the game asks for rivals and difficulty, and waits");
        p.click(g.buttonPoint(113)); p.frames(2); p.click(g.buttonPoint(122)); p.frames(2);
        p.shot("19_choose");
        p.click(g.buttonPoint(130)); p.frames(6);
        p.check(g.screen() == S::None && sim.players() == 4 && g.setup().level == 2 && sim.tick() > 0, "three hard rivals are chosen with the mouse");
        p.tap(SDL_SCANCODE_H);
        const Vec2i home = sim.buildings()[0].pos;
        p.check(g.shownBuildings().size() == 1 && g.roversShown() == 6 && sim.buildings().size() >= 4, "rivals have landed, but out of sight");
        g.camera().lookAt(toMetres(home), 260, 0.55f); p.frames(30);
        p.shot("20_fog");
        // The small map: look somewhere, then send rovers with a right-click
        const Building* rival = nullptr;
        for (const Building& b : sim.buildings()) if (b.owner && b.type == 0 && (!rival || dist2(b.pos, home) < dist2(rival->pos, home))) rival = &b;
        const Vec2i there = rival->pos; const u32 lander = rival->id;
        p.click(g.mapPoint(there)); p.frames(90);
        p.check(glm::length(g.camera().focus - toMetres(there)) < 25, "a click on the small map moves the view there");
        p.click(g.screenPoint(g.sitePoint(there))); p.frames(2);
        p.check(g.selectedBuilding() == 0, "nothing can be picked in the dark");
        g.camera().lookAt(toMetres(sim.find(1)->pos), 45, 0.55f); p.frames(12);
        p.click(p.at(1)); p.click(g.mapPoint(there), SDL_BUTTON_RIGHT); p.frames(8);
        p.check(sim.find(1)->state == UnitState::Moving, "a right-click on the small map sends a rover");
        const auto known = [&] { for (const Building& b : g.shownBuildings()) if (b.id == lander) return true; return false; };
        p.check(p.wait(150, known), "it finds a rival colony");
        p.wait(4, [] { return false; });
        p.tap(SDL_SCANCODE_ESCAPE);
        g.camera().lookAt(toMetres(there), 85, 0.55f); p.frames(20);
        p.shot("21_rival_colony");
        p.click(g.screenPoint(g.sitePoint(there) + glm::vec3(0, 3, 0))); p.frames(3);
        const size_t had = g.commandsSent;
        p.check(g.selectedBuilding() == lander && g.buttonPoint(100).x < 0, "its lander can be looked at, but has no buttons");
        p.tap(SDL_SCANCODE_DELETE); p.frames(4);
        p.check(g.commandsSent == had && sim.findBuilding(lander), "and cannot be taken down");
        p.shot("21b_rival_panel");
        g.camera().lookAt(toMetres(sim.find(1)->pos), 60, 0.55f); p.frames(12);
        p.click(p.at(1)); p.click(g.mapPoint(home), SDL_BUTTON_RIGHT);
        p.check(p.wait(120, [&] { return !sim.visible(0, there); }) && known(), "once out of sight it stays on the map as it was");
        g.camera().lookAt(toMetres(there), 85, 0.55f); p.wait(2, [] { return false; });
        p.tap(SDL_SCANCODE_ESCAPE);
        p.shot("22_remembered");
        // A key site
        size_t near = 0;
        for (size_t i = 0; i < sim.sites().size(); i++) if (dist2(sim.sites()[i].pos, home) < dist2(sim.sites()[near].pos, home)) near = i;
        const Vec2i site = sim.sites()[near].pos;
        p.tap(SDL_SCANCODE_A, SDL_KMOD_LCTRL); p.click(g.mapPoint(site), SDL_BUTTON_RIGHT); p.tap(SDL_SCANCODE_ESCAPE);
        p.check(p.wait(200, [&] { return sim.sites()[near].owner == 0; }), "rovers parked at a key site claim it");
        g.camera().lookAt(toMetres(site), 62, 0.55f); p.frames(20);
        p.shot("23_key_site");
        p.click(g.buttonPoint(389)); p.frames(2);
        p.check(g.infoOpen() == 389, "the i on a key site opens its card");
        p.tap(SDL_SCANCODE_M); p.tap(SDL_SCANCODE_M); p.frames(130);
        p.shot("23b_card_key_site");
        p.click(g.buttonPoint(300 + typeId(g, "greenhouse"))); p.frames(2);
        p.shot("23c_card_in_match");
        std::string bad;
        for (int t = 300; t < 395; t++) (void)g.cardFits(t, bad);
        p.check(bad.empty(), "every card fits beside the small map: " + bad);
        p.tap(SDL_SCANCODE_ESCAPE);
        finish(p);
    }
    { // a grown match, with the computer playing for us too
        Game g(data, seed, 0, Game::Mode::Match, [](GameData& d) { d.match.people = 300; d.match.terraform = 900; }, {2, 2, false, true});
        g.resize(w, h, density); g.edgePan = false; g.showHelp = false; g.start(first.r);
        Player p{&g, first.r, first.dir};
        const Sim& sim = g.sim();
        g.skip(35 * 60);
        bool grown = true;
        for (u8 c = 0; c < 3; c++) grown = grown && sim.colony(c).age >= 1 && sim.colony(c).buildings >= 8;
        p.check(grown, "after 35 minutes every colony has grown");
        g.camera().lookAt(toMetres(sim.buildings()[0].pos), 300, 0.55f); p.frames(30);
        p.shot("24_grown_match");
        finish(p);
    }
    for (int end = 0; end < 3; end++) { // a win, a defeat and a lost colony, with nearer goals
        Game g(data, seed, 0, Game::Mode::Match, [&](GameData& d) {
            d.sky.dayTicks = 0;
            if (end == 0) d.match.siteAge = 0, d.match.sites = 1, d.match.claimTicks = 60, d.match.holdTicks = 200;
            if (end == 1) d.match.people = 6;
            if (end == 2) d.match.relief = 0, d.colony.startOxygen = 1, d.colony.grace = {20, 20, 20, 20}, d.colony.lossTicks = 10;
        }, {end == 2 ? 0 : 1, 2});
        g.resize(w, h, density); g.edgePan = false; g.showHelp = false; g.start(first.r); g.audio = &Player::ears(); g.setVolume(2);
        Player p{&g, first.r, first.dir};
        const Sim& sim = g.sim();
        p.frames(6);
        if (end == 1) { // the real rule: too early to claim, and the mast says so
            const Vec2i site = sim.sites()[0].pos;
            p.tap(SDL_SCANCODE_A, SDL_KMOD_LCTRL); p.click(g.mapPoint(site), SDL_BUTTON_RIGHT); p.tap(SDL_SCANCODE_ESCAPE);
            const auto there = [&] { for (const Unit& u : sim.units()) if (u.owner == 0 && dist(u.pos, site) < sim.data().match.siteRadius) return true; return false; };
            p.check(p.wait(200, there) && !p.wait(25, [&] { return sim.sites()[0].owner == 0; }), "a key site cannot be claimed in the first age");
            g.camera().lookAt(toMetres(site), 62, 0.55f); p.frames(12);
            p.shot("26b_too_early");
        }
        if (end == 0) {
            p.tap(SDL_SCANCODE_A, SDL_KMOD_LCTRL); p.click(g.mapPoint(sim.sites()[0].pos), SDL_BUTTON_RIGHT);
            p.check(p.wait(200, [&] { return sim.colony(0).holding > 20; }), "every key site is held");
            p.shot("25_holding");
            p.check(p.wait(20, [&] { return g.screen() == S::End; }) && sim.result().winner == 0, "holding them long enough wins");
            p.shot("26_victory"); p.check(g.endFits(), "the words of the victory stay inside their panel");
            p.check(p.heard(Sound::Win) == 1, "with a fanfare");
            const u32 t = sim.tick();
            p.frames(30);
            p.check(sim.tick() == t, "the game waits behind the result");
            p.click(g.buttonPoint(131)); p.frames(30);
            p.check(g.screen() == S::None && sim.tick() > t, "Keep playing goes on");
        } else if (end == 1) {
            if (!p.wait(1, [&] { return g.screen() == S::End; })) { for (int i = 0; i < 40 && g.screen() == S::None; i++) g.skip(60); }
            p.check(g.screen() == S::End && sim.result().winner == 1, "a rival that reaches a goal first wins");
            p.frames(4);
            p.shot("27_defeat");
            p.click(g.buttonPoint(132)); p.frames(4);
            p.check(g.screen() == S::Start && sim.tick() == 0, "Play again returns to the first choice");
            p.tap(SDL_SCANCODE_RETURN); p.frames(10);
            p.check(g.screen() == S::None && sim.tick() > 0 && sim.result().how == Win::None, "and a new match begins");
        } else {
            p.check(p.wait(60, [&] { return g.screen() == S::End; }) && sim.colony(0).out, "a colony without air is lost");
            p.shot("28_lost");
            p.check(p.heard(Sound::Lose) == 1, "and it sounds like it");
            p.click(g.buttonPoint(133));
            p.check(g.quit, "Quit quits");
        }
        finish(p);
    }
}

struct FakeUpdates final : Updates { // the real ones exist only in the app for players
    bool on = false; int asked = 0;
    void check() override { asked++; }
    bool automatic() const override { return on; }
    void setAutomatic(bool v) override { on = v; }
    void atMenu(bool) override {}
};
// The menus, saving and loading, with clicks and keys.
void menuPart(Player& first, const std::string& data, u64 seed, uint32_t w, uint32_t h, float density) {
    std::printf("Menus and saved games\n");
    using S = Game::Screen;
    { // a ready-made base to look around in (--base) has the menu too
        Game g(data, seed, 0, Game::Mode::Sandbox);
        g.resize(w, h, density); g.edgePan = false; g.start(first.r); g.escMenu = true; g.showHelp = false; g.demoBase(12);
        Player p{&g, first.r, first.dir};
        p.frames(10);
        p.click(g.buttonPoint(500)); p.frames(2);
        const bool bars = g.screen() == S::Pause;
        p.shot("30_base_menu");
        p.tap(SDL_SCANCODE_F10); p.frames(2);
        const bool shut = g.screen() == S::None;
        p.tap(SDL_SCANCODE_F10); p.frames(2);
        const bool f10 = g.screen() == S::Pause;
        p.check(bars && shut && f10, "the three bars and F10 open the menu in a ready-made base");
        p.check(g.buttonPoint(507).x < 0 && g.buttonPoint(504).x < 0 && g.buttonPoint(509).x < 0, "which cannot be saved");
        const u32 tick = g.sim().tick(); p.frames(20);
        p.check(g.sim().tick() == tick, "and it waits meanwhile");
        p.click(g.buttonPoint(505)); p.frames(2); p.click(g.buttonPoint(538)); p.frames(2);
        p.check(g.screen() == S::Settings && g.settings.low, "the graphics can be changed there");
        p.click(g.buttonPoint(537)); p.click(g.buttonPoint(135)); p.frames(2); p.click(g.buttonPoint(506)); p.frames(2);
        p.check(g.playing() && g.screen() == S::None, "and the base goes on");
        p.tap(SDL_SCANCODE_ESCAPE); p.frames(2);
        p.check(g.screen() == S::Pause, "Escape opens it as well");
        first.checks += p.checks; first.failures += p.failures;
    }
    const std::string folder = first.dir + "/saved";
    std::filesystem::remove_all(folder); // from the last playtest
    Game g(data, seed, 0, Game::Mode::Match, {}, {1, 1, false, false, true});
    g.resize(w, h, density); g.edgePan = false; g.start(first.r); g.useHome(folder); g.edgePan = false; g.escMenu = true; g.showHelp = false;
    Player p{&g, first.r, first.dir};
    const Sim& sim = g.sim();
    p.frames(30);
    p.check(g.screen() == S::Main && !g.playing() && sim.tick() == 0, "the main menu comes first, and nothing runs behind it");
    p.check(g.buttonPoint(502).x < 0, "there is nothing to continue yet");
    p.shot("30_main_menu");
    p.check(g.buttonPoint(520).x < 0, "a copy that cannot update itself does not offer it");
    FakeUpdates updates; g.updates = &updates; p.frames(3);
    p.click(g.buttonPoint(520)); p.frames(2);
    p.check(updates.asked == 1 && g.screen() == S::Main, "new versions can be looked for");
    p.shot("30b_main_menu_updates");
    p.click(g.buttonPoint(505)); p.frames(2);
    p.click(g.buttonPoint(521)); p.frames(2);
    p.check(updates.on, "looking by itself can be turned on");
    p.shot("30c_settings_updates");
    p.click(g.buttonPoint(521)); p.frames(2);
    p.check(!updates.on, "and off again");
    p.click(g.buttonPoint(135)); p.frames(2);
    g.updates = nullptr; p.frames(2);
    p.click(g.buttonPoint(505)); p.frames(3);
    p.click(g.buttonPoint(531)); p.click(g.buttonPoint(517)); p.frames(2);
    p.check(g.screen() == S::Settings && g.volume() == 1 && g.edgePan, "settings: sound and scrolling at the edge");
    p.click(g.buttonPoint(536)); p.frames(3);
    p.shot("31_settings_large");
    p.check(g.settings.large, "the interface can be made larger");
    Settings kept; kept.load(folder + "/settings.ini");
    p.check(kept.volume == 1 && kept.large && kept.edgeScroll, "settings are kept on disk");
    p.click(g.buttonPoint(535)); p.frames(2);
    const auto changed = std::chrono::steady_clock::now();
    p.click(g.buttonPoint(538)); p.frames(1);
    std::printf("  the graphics change in %.0f ms\n", std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - changed).count());
    p.frames(2); p.shot("31b_settings_low");
    kept.load(folder + "/settings.ini");
    p.check(g.settings.low && kept.low, "the graphics can be set to low");
    p.click(g.buttonPoint(537)); p.frames(2); kept.load(folder + "/settings.ini");
    p.check(!g.settings.low && !kept.low, "and back to high");
    p.click(g.buttonPoint(517)); p.click(g.buttonPoint(135)); p.frames(2);
    p.check(g.screen() == S::Main, "Back returns to the main menu");
    p.click(g.buttonPoint(501)); p.frames(2);
    p.click(g.buttonPoint(137)); p.click(g.buttonPoint(137)); p.click(g.buttonPoint(136)); p.frames(2);
    p.shot("32_new_game");
    const u64 heights = sim.terrain().hash();
    const auto t0 = std::chrono::steady_clock::now();
    p.tap(SDL_SCANCODE_RETURN);
    std::printf("  another map is ready after %.0f ms\n", std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count());
    p.frames(20);
    p.check(g.playing() && g.screen() == S::None && sim.seed() == seed + 1 && sim.terrain().hash() != heights && sim.tick() > 0, "another map can be chosen and played");
    p.shot("33_another_map");
    // Something to remember: rovers at work, a group, a rival seen and left again
    p.tap(SDL_SCANCODE_A, SDL_KMOD_LCTRL); p.tap(SDL_SCANCODE_3, SDL_KMOD_LCTRL);
    const Building* rival = nullptr;
    for (const Building& b : sim.buildings()) if (b.owner == 1 && b.type == 0) rival = &b;
    const Vec2i there = rival->pos, start = sim.buildings()[0].pos; const u32 lander = rival->id;
    const auto known = [&] { for (const Building& b : g.shownBuildings()) if (b.id == lander) return true; return false; };
    p.click(g.mapPoint(there), SDL_BUTTON_RIGHT);
    p.check(p.wait(200, known), "rovers find the rival");
    p.click(g.mapPoint(start), SDL_BUTTON_RIGHT);
    p.check(p.wait(200, [&] { return !sim.visible(0, there); }), "and drive away again");
    p.tap(SDL_SCANCODE_ESCAPE); p.check(g.screen() == S::None && g.selection().ids().empty(), "Escape first lets go of the rovers");
    p.tap(SDL_SCANCODE_ESCAPE); p.frames(3);
    const u32 tick = sim.tick();
    p.frames(30);
    p.check(g.screen() == S::Pause && sim.tick() == tick, "Escape again opens the menu, and the game waits");
    p.click(g.buttonPoint(507)); p.frames(2);
    p.shot("34_pause_menu");
    const u64 hash = sim.hash();
    const glm::vec2 look = g.camera().focus;
    p.click(g.buttonPoint(506)); p.wait(30, [] { return false; });
    p.check(sim.tick() > tick + 500 && sim.hash() != hash, "the match goes on");
    p.tap(SDL_SCANCODE_F5); p.frames(3);
    p.click(g.buttonPoint(500)); p.frames(2); p.click(g.buttonPoint(509)); p.frames(3);
    p.check(g.screen() == S::Main && !g.playing() && listSaves(folder + "/saves").size() == 2, "a match saved by hand and with F5, then back to the main menu");
    p.click(g.buttonPoint(504)); p.frames(3);
    p.shot("35_load_game");
    p.click(g.buttonPoint(551)); p.frames(1);
    p.check(g.playing() && sim.tick() <= tick + 1 && sim.tick() >= tick && glm::length(g.camera().focus - look) < 1, "the older one is loaded, with the same view");
    p.check(known() && !sim.visible(0, there), "the rival's base is still remembered");
    p.tap(SDL_SCANCODE_3); p.check(g.selection().ids().size() == 6, "and so is the group of rovers");
    p.shot("36_loaded");
    p.wait(25, [] { return false; });
    p.tap(SDL_SCANCODE_ESCAPE); p.tap(SDL_SCANCODE_ESCAPE); p.frames(2); p.click(g.buttonPoint(509)); p.frames(2);
    p.check(listSaves(folder + "/saves").size() == 3 && listSaves(folder + "/saves")[0].kind == SaveKind::Automatic, "leaving keeps an automatic copy");
    p.click(g.buttonPoint(504)); p.frames(2); p.click(g.buttonPoint(560)); p.frames(2);
    p.shot("37_delete");
    p.click(g.buttonPoint(519)); p.frames(2); p.check(listSaves(folder + "/saves").size() == 3, "Keep keeps it");
    p.click(g.buttonPoint(560)); p.frames(2); p.click(g.buttonPoint(570)); p.frames(2);
    p.check(listSaves(folder + "/saves").size() == 2, "Delete deletes it after asking");
    p.check(!g.loadGame(folder + "/none.rfsave") && !g.note().empty() && g.screen() == S::Load, "a missing file is only a message");
    p.tap(SDL_SCANCODE_ESCAPE); p.frames(2); p.click(g.buttonPoint(502)); p.frames(2);
    p.check(g.playing() && sim.tick() > tick, "Continue takes up the newest");
    first.checks += p.checks; first.failures += p.failures;
}

// The forks: two ways for each age, chosen in the lab, and what each side lets the player do. Two games, one for each side.
void forkPart(Player& first, const std::string& data, u64 seed, uint32_t w, uint32_t h, float density) {
    std::printf("Two ways\n");
    const auto change = [](GameData& d) { // plenty of everything, quick ages and studies, calm weather
        d.window.days = 0; d.sky.firstStorm = d.sky.meteorFirst = 1 << 29; d.sky.startTicks = 60 * kTicksPerSecond;
        BuildingType& l = d.buildings[0]; l.store = 9000; l.foodStore = l.oxygenStore = 4000; l.housing = 60; l.powerMake = 1500;
        d.colony.start = {6000, 6000, 6000}; d.colony.startFood = d.colony.startOxygen = 3500; d.colony.startPeople = 40; d.colony.arriveTicks = 1 << 24;
        for (AgeType& a : d.ages) { a.cost = {}; a.ticks = 5; a.buildings = a.people = a.techs = 0; a.team = 0; }
        for (TechType& t : d.techs) t.ticks = 40;
        for (BuildingType& t : d.buildings) t.buildTicks = std::min(t.buildTicks, 120);
        d.climate.gapMin = d.climate.gapMax = 1 << 28; d.climate.at[STrees] = 1; d.climate.at[SMoss] = 0; d.climate.plants[Trees].growTicks = 100;
    };
    const auto techId = [](const Game& g, const char* id) { const auto& t = g.sim().data().techs; for (size_t i = 0; i < t.size(); i++) if (t[i].id == id) return int(i); return 0; };
    const auto spotFor = [](const Game& g, u8 type, Vec2i by, i32 from = 3) {
        for (i32 r = from; r < 30; r++) for (i32 y = -r; y <= r; y++) for (i32 x = -r; x <= r; x++) if (std::max(std::abs(x), std::abs(y)) == r) { const Vec2i p = g.sim().snap(type, {by.x + x * 4 * kMetre, by.y + y * 4 * kMetre}); if (g.sim().canPlace(0, type, p) == Placing::Ok) return p; }
        return Vec2i{};
    };
    const auto put = [&](Player& p, Game& g, const char* id, Vec2i at) { // as a command; the clicks are tested elsewhere
        Command c; c.type = CommandType::Place; c.building = typeId(g, id); c.target = at;
        for (const Unit& u : g.sim().units()) if (!g.sim().flies(u)) c.units.push_back(u.id);
        g.issue(c); p.frames(5);
        const u32 b = g.sim().buildings().back().id;
        p.wait(90, [&] { return g.sim().findBuilding(b)->done; });
        return b;
    };
    const auto learn = [&](Player& p, Game& g, const char* id) { // through the panel
        const int i = techId(g, id);
        if (!g.panelOpen()) p.tap(SDL_SCANCODE_T);
        p.frames(5); g.render(first.r, false);
        p.click(g.buttonPoint(int(Game::Study) + i));
        const bool ok = p.wait(20, [&] { return g.sim().colony(0).has(size_t(i)); });
        p.frames(5); return ok;
    };
    const auto next = [&](Player& p, Game& g) { const u8 was = g.sim().colony(0).age; Command c; c.type = CommandType::Advance; g.issue(c); p.wait(5, [&] { return g.sim().colony(0).age > was; }); };

    { // Field camps, open pits, overdrive, garden town
        Game g(data, seed, 0, Game::Mode::Match, change, {0, 1, false, false, false});
        g.resize(w, h, density); g.edgePan = false; g.showHelp = false; g.guideOn = false; g.start(first.r); g.audio = &Player::ears();
        Player p{&g, first.r, first.dir};
        const Sim& sim = g.sim();
        const Vec2i home = sim.buildings()[0].pos;
        g.camera().lookAt(toMetres(home), 80, 0.55f); next(p, g); put(p, g, "lab", spotFor(g, typeId(g, "lab"), home));
        p.tap(SDL_SCANCODE_T); p.frames(5); g.render(first.r, false);
        const int camps = techId(g, "camps"), flyers = techId(g, "flyers");
        const glm::vec2 a = g.buttonPoint(int(Game::Study) + camps), b = g.buttonPoint(int(Game::Study) + flyers);
        p.check(a.x > 0 && b.x > a.x && std::abs(a.y - b.y) < 1, "the two ways of an age stand side by side");
        p.check(g.buttonPoint(int(Game::Study) + techId(g, "tippers")).x < 0, "what was withdrawn is not on offer");
        p.move(a); p.frames(8); p.shot("70a_two_ways");
        p.check(learn(p, g, "camps"), "one click takes a way");
        g.render(first.r, false);
        p.check(sim.canResearch(0, size_t(flyers)) == Sim::Blocked::Closed && g.buttonPoint(int(Game::Study) + flyers).x < 0, "the other is closed and gone from the panel");
        p.shot("70b_way_taken"); p.tap(SDL_SCANCODE_T);
        // A camp beside a deposit that no pipe reaches: seen by a rover, then a click
        const Deposit* far = nullptr;
        for (const Deposit& d : sim.deposits()) if (d.kind == Metals && dist(d.pos, home) > 130 * kMetre && (!far || dist2(d.pos, home) < dist2(far->pos, home))) far = &d;
        const u32 rich = far->id; const Vec2i there = far->pos;
        Command go; go.type = CommandType::Move; go.target = there; go.units = {sim.units()[0].id}; g.issue(go);
        p.check(p.wait(200, [&] { return dist(sim.units()[0].pos, there) < 25 * kMetre; }), "a rover looks round far away");
        const u8 store = typeId(g, "storage"); const Vec2i spot = spotFor(g, store, there);
        g.camera().lookAt(toMetres(spot), 70, 0.55f); p.frames(5); g.render(first.r, false);
        p.click(g.buttonPoint(store)); p.move(g.screenPoint(g.sitePoint(spot))); p.frames(12); p.shot("70c_camp_anywhere");
        p.click(g.screenPoint(g.sitePoint(spot))); p.frames(5);
        const u32 camp = sim.buildings().back().id;
        p.check(sim.typeOf(*sim.findBuilding(camp)).dropOff && dist(sim.findBuilding(camp)->pos, home) > sim.data().colony.pipeRange, "a storage goes up where no pipe leads");
        p.wait(200, [&] { return sim.findBuilding(camp)->done; }); p.frames(10);
        p.check(sim.findBuilding(camp)->camp(), "it works as a field camp"); g.render(first.r, false);
        Command dig; dig.type = CommandType::Gather; dig.object = rich; for (size_t i = 0; i < 4; i++) dig.units.push_back(sim.units()[i].id); g.issue(dig);
        p.wait(45, [&] { return false; }); p.tap(SDL_SCANCODE_ESCAPE); p.frames(2);
        p.click(g.screenPoint(g.sitePoint(sim.findBuilding(camp)->pos) + glm::vec3(0, 1, 0))); p.move({40, 300}); p.frames(8); p.shot("70d_camp");
        // Open pits
        next(p, g); p.check(learn(p, g, "pits"), "the next age, the next choice: open pits"); p.shot("70e_next_way"); p.tap(SDL_SCANCODE_T);
        const u8 digger = typeId(g, "extractor"); const Deposit* ore = nullptr;
        for (const Deposit& d : sim.deposits()) if (d.kind != Ice && sim.canPlace(0, digger, d.pos) == Placing::Ok) ore = &d;
        if (!ore) { const Deposit* n = nullptr; for (const Deposit& d : sim.deposits()) if (d.kind == Metals && (!n || dist2(d.pos, home) < dist2(n->pos, home))) n = &d; put(p, g, "solar", spotFor(g, typeId(g, "solar"), {(home.x + n->pos.x) / 2, (home.y + n->pos.y) / 2}, 0)); if (sim.canPlace(0, digger, n->pos) == Placing::Ok) ore = n; }
        p.check(ore != nullptr, "a deposit of metals or regolith within reach of a pipe");
        if (ore) {
            const u32 pit = put(p, g, "extractor", ore->pos); g.camera().lookAt(toMetres(ore->pos), 45, 0.5f); p.frames(5);
            p.click(g.screenPoint(g.sitePoint(ore->pos) + glm::vec3(0, 1, 0))); p.move({40, 300}); p.frames(8);
            p.check(sim.findBuilding(pit)->running == Running::Working && !sim.makes(*sim.findBuilding(pit))[Ice], "it digs there"); p.shot("70f_pit");
        }
        // Overdrive
        next(p, g); p.tap(SDL_SCANCODE_ESCAPE); p.frames(2); p.check(learn(p, g, "overdrive"), "overdrive"); p.tap(SDL_SCANCODE_T);
        const u32 plant = put(p, g, "atmosphere", spotFor(g, typeId(g, "atmosphere"), home, 5));
        g.camera().lookAt(toMetres(sim.findBuilding(plant)->pos), 70, 0.55f); p.frames(5); p.click(g.screenPoint(g.sitePoint(sim.findBuilding(plant)->pos) + glm::vec3(0, 2, 0))); p.frames(5); g.render(first.r, false);
        p.check(g.buttonPoint(Game::Boost).x > 0, "the card of an atmosphere plant has a switch");
        const i32 power = sim.colony(0).powerUse; p.click(g.buttonPoint(Game::Boost)); p.frames(20);
        p.check(sim.findBuilding(plant)->boost && sim.colony(0).powerUse == power + sim.data().buildings[typeId(g, "atmosphere")].powerUse, "one click: twice the power"); p.shot("70g_overdrive");
        g.render(first.r, false); p.click(g.buttonPoint(Game::Boost)); p.frames(10); p.check(!sim.findBuilding(plant)->boost, "and off again");
        first.checks += p.checks; first.failures += p.failures;
    }
    { // The trade charter, in a small window: six offers, three orders
        Game g(data, seed, 0, Game::Mode::Match, [&](GameData& d) {
            change(d); d.window.days = 2; d.window.fromAge = d.window.roomAge = 0; d.window.each = 5; for (auto& o : d.window.offers) o.age = 0; for (auto& f : d.window.forecasts) f.age = 99;
            for (TechType& t : d.techs) if (t.effect == PCharter) t.age = 0, t.cost = {};
            d.buildings[0].lab = true; d.sky.dayTicks = 40 * kTicksPerSecond; d.sky.sunTicks = 28 * kTicksPerSecond; d.sky.startTicks = 6 * kTicksPerSecond; d.climate.at[SMoss] = 0;
        }, {0, 1, false, false, false});
        g.resize(uint32_t(1280 * density), uint32_t(720 * density), density); g.edgePan = g.showHelp = false; g.guideOn = g.shipStops = true; g.start(first.r);
        Player p{&g, first.r, first.dir};
        const Sim& sim = g.sim();
        p.frames(5); g.render(first.r, false); if (g.waits()) p.click(g.buttonPoint(Game::WindowGo));
        p.frames(3); Command c; c.type = CommandType::Research; c.object = u32(techId(g, "charter")); g.issue(c);
        p.check(p.wait(10, [&] { return sim.colony(0).has(size_t(techId(g, "charter"))); }) && sim.shipRoom(0) == 3, "with the trade charter a ship takes one more order");
        p.check(p.wait(120, [&] { return g.waits() && sim.window().number == 2; }), "the next dawn"); p.frames(5);
        const auto offers = sim.colony(0).offers;
        for (size_t i = 0, n = 0; i < offers.size() && n < 3; i++) if (offers[i]) {
            if (!g.dawnCard()) { g.render(first.r, false); p.click(g.buttonPoint(Game::WindowCard)); p.frames(5); }
            g.render(first.r, false); p.click(g.buttonPoint(int(Game::Offer0) + int(offers[i]) - 1)); p.frames(8); n++;
            if (n == 2) { if (!g.dawnCard()) { g.render(first.r, false); p.click(g.buttonPoint(Game::WindowCard)); p.frames(5); } p.check(g.panelsApart(), "the card fits"); p.shot("70l_three_orders"); }
        }
        p.check(sim.colony(0).ordered[2] != 0, "three clicks, three orders"); p.move({640, 600}); p.frames(20);
        p.check(g.panelsApart(), "and the line that names them covers nothing"); p.shot("70m_three_in_a_line");
        first.checks += p.checks; first.failures += p.failures;
    }
    { // The City: garden town. And flying crews, wild planting
        Game g(data, seed, 0, Game::Mode::Match, [&](GameData& d) { change(d); d.buildings[0].terraform = 4000; }, {0, 1, false, false, false});
        g.resize(w, h, density); g.edgePan = false; g.showHelp = false; g.guideOn = false; g.start(first.r); g.audio = &Player::ears();
        Player p{&g, first.r, first.dir};
        const Sim& sim = g.sim();
        const Vec2i home = sim.buildings()[0].pos;
        g.camera().lookAt(toMetres(home), 80, 0.55f); next(p, g); put(p, g, "lab", spotFor(g, typeId(g, "lab"), home));
        const u32 pad = put(p, g, "dronepad", spotFor(g, typeId(g, "dronepad"), home, 5));
        p.check(learn(p, g, "flyers"), "flying crews"); p.tap(SDL_SCANCODE_T);
        for (int i = 0; i < 3; i++) { Command c; c.type = CommandType::Train; c.object = pad; g.issue(c); p.frames(3); }
        p.check(p.wait(200, [&] { return sim.fleet(0, true) == 3 && !sim.findBuilding(pad)->queue; }), "three drones");
        Command c; c.type = CommandType::Place; c.building = typeId(g, "refinery"); c.target = spotFor(g, c.building, home, 8); for (const Unit& u : sim.units()) if (sim.flies(u)) c.units.push_back(u.id);
        p.frames(80); g.issue(c); p.frames(5); const u32 site = sim.buildings().back().id;
        g.camera().lookAt(toMetres(c.target), 42, 0.5f);
        p.check(p.wait(60, [&] { return sim.findBuilding(site)->progress > 0; }), "they build without a rover"); p.frames(20); p.shot("70h_flying_crews");
        p.check(p.wait(60, [&] { return sim.findBuilding(site)->done; }), "and finish it");
        for (int i = 0; i < 3; i++) next(p, g);
        p.check(sim.breathable() && sim.colony(0).age == 4, "the City age");
        g.resize(uint32_t(750 * density), uint32_t(470 * density), density); // a tiny window, with most to choose from
        p.tap(SDL_SCANCODE_T); p.frames(5); p.move({700, 440}); p.frames(3); p.check(g.panelsApart(), "nothing covers anything else in a tiny window"); p.shot("70i_tiny"); p.tap(SDL_SCANCODE_T);
        g.resize(w, h, density); p.frames(3);
        const u32 house = put(p, g, "dome", spotFor(g, typeId(g, "dome"), home, 5));
        p.check(learn(p, g, "garden") , "garden town"); p.shot("70j_city_ways"); p.tap(SDL_SCANCODE_T);
        const Block f = sim.footprint(*sim.findBuilding(house));
        for (i32 y = -4; y < f.h + 4; y += 4) for (i32 x = -4; x < f.w + 4; x += 4) if (const Vec2i q{(f.x + x) * kCellSize, (f.y + y) * kCellSize}; sim.canPlant(0, Trees, q) == Placing::Ok) { Command t; t.type = CommandType::Plant; t.building = Trees; t.target = q; g.issue(t); p.frames(1); }
        p.check(p.wait(60, [&] { return sim.findBuilding(house)->green; }) && sim.homesIn(*sim.findBuilding(house)) == sim.typeOf(*sim.findBuilding(house)).housing * 3 / 2, "trees beside a home make room for half as many again");
        g.camera().lookAt(toMetres(sim.findBuilding(house)->pos), 60, 0.55f); p.frames(5); p.click(g.screenPoint(g.sitePoint(sim.findBuilding(house)->pos) + glm::vec3(0, 2, 0))); p.move({40, 300}); p.frames(10); p.shot("70k_garden_town");
        first.checks += p.checks; first.failures += p.failures;
    }
}

// Placing alone: what suits whom is seen and heard before the click, and practice has nothing else in it.
// The supply ship from Earth: its card at dawn, orders, what comes, and the line in between. With one more match, for two.
// The settler ship: told on the card, the line and among the goals; what is missing; and the report. Then the fullest card in a small window
void regionPart(Player& first, const std::string& data, u64 seed, uint32_t w, uint32_t h, float density) {
    std::printf("The regions of Mars\n");
    using S = Game::Screen;
    const std::string folder = first.dir + "/regions";
    std::filesystem::remove_all(folder);
    Game g(data, seed, 0, Game::Mode::Match, [](GameData& d) {
        d.sky.meteorWarning = kTicksPerSecond; d.sky.meteorFirst = d.sky.meteorGapMin = d.sky.meteorGapMax = 30 * kTicksPerSecond;
        d.colony.startOxygen = d.colony.startFood = 2000; d.buildings[0].oxygenStore = d.buildings[0].foodStore = 3000;
    }, {0, 1, false, false, true});
    g.resize(w, h, density); g.edgePan = false; g.start(first.r); g.useHome(folder); g.edgePan = false; g.escMenu = true; g.showHelp = false; g.guideOn = g.shipStops = true; g.settings.beginning = 0; g.audio = &Player::ears();
    Player p{&g, first.r, first.dir};
    const Sim& sim = g.sim();
    const auto region = [&](int i) { g.render(first.r, false); p.click(g.buttonPoint(Game::Region0 + i)); p.frames(3); };
    const auto toStart = [&] { if (g.screen() == S::None) { p.tap(SDL_SCANCODE_F10); p.frames(3); g.render(first.r, false); p.click(g.buttonPoint(Game::ToMain)); p.frames(3); } g.render(first.r, false); p.click(g.buttonPoint(501)); p.frames(3); };
    p.frames(5); p.click(g.buttonPoint(501)); p.frames(3);
    p.check(g.screen() == S::Start && g.settings.counted && g.settings.toOpen() == 0 && g.buttonPoint(Game::Region0 + 1).x < 0, "at first only the usual Mars can be chosen"); p.shot("62a_regions_shut");
    g.settings.reach(0, false); p.frames(3);
    p.check(g.buttonPoint(Game::Region0 + 1).x > 0 && g.buttonPoint(Game::Region0 + 3).x > 0, "a first city lets the player open one, whichever they like"); p.shot("62b_region_to_open");
    region(2);
    p.check(g.settings.open(2) && g.settings.toOpen() == 0 && g.buttonPoint(Game::Region0 + 1).x < 0 && g.buttonPoint(Game::Region0 + 2).x > 0, "a click opens the Ice Cap, and the others stay shut"); p.shot("62c_ice_chosen");
    Settings kept; kept.load(folder + "/settings.ini"); p.check(kept.open(2) && kept.toOpen() == 0, "that is kept");
    p.tap(SDL_SCANCODE_RETURN); p.frames(20);
    p.check(g.playing() && sim.region() == 2 && sim.window().number == 1, "the match is at the Ice Cap, and Earth calls at once");
    if (!g.chapterCard().empty()) { g.render(first.r, false); p.click(g.buttonPoint(151)); p.frames(3); }
    if (!g.dawnCard()) { g.render(first.r, false); p.click(g.buttonPoint(Game::WindowCard)); p.frames(5); }
    p.check(g.dawnCard() && g.panelsApart() && g.buttonPoint(Game::Offer0 + OMetals).x > 0, "metals are on offer"); p.shot("62d_ice_offers");
    g.render(first.r, false); p.click(g.buttonPoint(Game::WindowGo)); p.frames(20); p.shot("62e_ice");
    p.check(g.saveGame(SaveKind::Own), "saved");
    g.settings.regions = 7; g.settings.reached = 255;
    toStart(); region(3); p.shot("62f_craters_chosen"); p.tap(SDL_SCANCODE_RETURN); p.frames(10);
    p.check(sim.region() == 3, "the next match is in the Crater Field");
    const size_t had = sim.deposits().size();
    p.check(p.wait(60, [&] { return sim.deposits().size() > had; }), "a meteor leaves metals");
    const Deposit pile = sim.deposits().back();
    g.camera().lookAt(toMetres(pile.pos), 45, 0.55f); p.frames(60); p.shot("62g_meteor_pile");
    p.check(pile.kind == Metals && sim.loadPct(pile) > 100, "they are quick to fetch");
    toStart(); region(1); p.tap(SDL_SCANCODE_RETURN); p.frames(30); p.shot("62h_dust"); p.check(sim.region() == 1, "and one in the Dust Belt");
    const auto saves = listSaves(folder + "/saves");
    std::string own; for (const SaveInfo& i : saves) if (i.kind == SaveKind::Own) own = i.file;
    p.check(g.loadGame(own) && sim.region() == 2, "the saved game goes on at the Ice Cap");
    toStart(); p.check(g.buttonPoint(Game::Region0 + 2).x > 0, "back at the start screen");
    p.click(g.buttonPoint(Game::Back)); p.frames(3); g.host(0, true); p.frames(5);
    region(1); p.check(g.screen() == S::Lobby && g.net() && g.net()->setup().region == 1, "the host of a shared game chooses the region"); p.shot("62i_lobby");
    {
        Game b(data, 5, 0, Game::Mode::Match, [&](GameData& d) { d.sky = sim.data().usual ? sim.data().usual->sky : sim.data().sky; d.colony.startOxygen = d.colony.startFood = 2000; d.buildings[0].oxygenStore = d.buildings[0].foodStore = 3000; }, {0, 1, false, false, true});
        b.resize(w, h, density); b.settings.name = "Bob"; b.join("127.0.0.1:" + std::to_string(g.port()));
        const auto both = [&](float seconds, const std::function<bool()>& done) { for (int i = 0; i < int(seconds * 60) && !done(); i++) { g.update(1.f / 60); b.update(1.f / 60); SDL_Delay(1); } return done(); };
        both(5, [&] { return g.net() && g.net()->people().size() == 2; });
        p.tap(SDL_SCANCODE_RETURN);
        p.check(both(10, [&] { return g.playing() && b.playing(); }) && sim.region() == 1 && b.sim().region() == 1, "both land in the Dust Belt");
        both(8, [] { return false; });
        both(3, [&] { return sim.tick() == b.sim().tick(); });
        p.check(sim.tick() > 60 && sim.tick() == b.sim().tick() && sim.hash() == b.sim().hash(), "and both games are equal");
    }
    p.frames(3); toStart(); p.click(g.buttonPoint(Game::Back)); p.frames(3);
    g.resize(uint32_t(900 * density), uint32_t(560 * density), density); toStart(); p.frames(3); p.shot("62j_small_window");
    p.check(g.buttonPoint(Game::Region0 + 3).x > 0 && g.buttonPoint(Game::Begin).y < 560 * density, "it all fits a small window");
    first.checks += p.checks; first.failures += p.failures;
}
void crowdPart(Player& first, const std::string& data, u64 seed, uint32_t w, uint32_t h, float density) {
    std::printf("The settler ship\n");
    for (const bool small : {false, true}) {
        Game g(data, seed, 0, Game::Mode::Match, [&](GameData& d) {
            d.window.fromAge = d.window.twoAge = d.window.roomAge = 0; d.window.twoPct = 100; d.window.each = 6;
            for (auto& o : d.window.offers) o.age = 0;
            for (auto& f : d.window.forecasts) f.age = 99;
            d.window.forecasts[FMeteors].age = d.window.forecasts[FDust].age = 0; d.window.forecasts[FDust].amount = 5;
            d.sky.dayTicks = 40 * kTicksPerSecond; d.sky.sunTicks = 28 * kTicksPerSecond; d.sky.startTicks = 6 * kTicksPerSecond; d.sky.firstStorm = d.sky.meteorFirst = 1 << 29;
            d.window.crowd.age = 0; d.window.crowd.notice = 20 * kTicksPerSecond; d.colony.cityAge = 0;
            BuildingType& l = d.buildings[0]; l.store = l.foodStore = l.oxygenStore = 3000; l.housing = 30; l.powerMake = 900; l.terraform = d.match.terraform * 4;
            d.colony.start = {2500, 2500, 2500}; d.colony.startFood = 2500; d.colony.startOxygen = 2000; d.colony.arriveTicks = 1 << 24; d.colony.startPeople = 12;
            for (BuildingType& t : d.buildings) if (t.id == "dome") t.age = 0, t.buildTicks = 20, t.housing = 40;
        }, {0, 1, false, false, false});
        const float sw = small ? 1280.f : float(w) / density, sh = small ? 720.f : float(h) / density;
        g.resize(uint32_t(sw * density), uint32_t(sh * density), density); g.edgePan = false; g.showHelp = false; g.guideOn = g.shipStops = true; g.start(first.r); g.audio = &Player::ears();
        Player p{&g, first.r, first.dir};
        const Sim& sim = g.sim();
        const auto go = [&] { g.render(first.r, false); p.click(g.buttonPoint(Game::WindowGo)); p.frames(10); };
        const auto dawn = [&](u16 n) { return p.wait(120, [&] { return g.waits() && sim.window().number == n; }); };
        p.frames(5); if (g.waits()) go();
        p.check(p.wait(90, [&] { return sim.crowdComes(); }), "a settler ship is announced once the air is good");
        if (g.waits()) go();
        p.wait(5, [&] { return !g.chapterCard().empty(); }); if (!g.chapterCard().empty()) { g.render(first.r, false); p.click(g.buttonPoint(151)); }
        p.frames(10); const std::string lack = g.crowdText();
        p.check(sim.crowdRoom(0) == 18 && lack == "build homes" && g.panelsApart(), "it says that homes are missing"); p.shot(small ? "61e_small_line" : "61a_line");
        p.click(g.buttonPoint(Game::WindowCard)); p.frames(10);
        p.check(g.dawnCard() && g.panelsApart(), "the card tells of it too"); p.shot(small ? "61f_small_card" : "61b_card");
        p.click(g.buttonPoint(Game::WindowCard)); p.frames(5); if (g.dawnCard()) { p.tap(SDL_SCANCODE_ESCAPE); p.frames(3); }
        const u8 dome = typeId(g, "dome"); const Vec2i home = sim.buildings()[0].pos;
        for (int k = 0; k < 2; k++) { // homes, as a player would who has read it
            Command c; c.type = CommandType::Place; c.building = dome; for (const Unit& u : sim.units()) c.units.push_back(u.id);
            for (i32 q = 5; q < 16 && !c.target.x; q++) for (i32 x = -q; x <= q; x++) if (const Vec2i z = sim.snap(dome, {home.x + x * 4 * kMetre, home.y + q * 4 * kMetre}); sim.canPlace(0, dome, z) == Placing::Ok) { c.target = z; break; }
            g.issue(c); p.frames(20);
        }
        const u16 now = sim.window().number;
        p.wait(60, [&] { return sim.colony(0).housing >= 100 || g.waits(); });
        p.frames(5); const i32 room = sim.crowdRoom(0), had = sim.colony(0).people;
        std::printf("          %d of %d homes, room for %d, now: %s\n", had, sim.colony(0).housing, room, g.crowdText().c_str());
        p.check(room == 28 && g.crowdText() == "build a school", "with homes enough, it asks for a school"); p.shot(small ? "61g_small_school" : "61c_school");
        p.check(dawn(u16(now + 1)) && sim.colony(0).people == had + room && sim.colony(0).report.settled == room, "as many as there is room for settle"); p.frames(5);
        p.check(g.panelsApart() && g.buttonPoint(Game::WindowGo).y > 0 && g.buttonPoint(Game::WindowGo).y < sh, "the report fits"); p.shot(small ? "61h_small_report" : "61d_report");
        go(); p.frames(10); p.check(!sim.crowdComes() && g.crowdText() == "build a school", "the next ship is an ordinary one");
        if (small) { // no room at all
            p.check(dawn(u16(now + 2)) && sim.crowdComes(), "then a settler ship again"); p.frames(5); p.shot("61i_small_fullest");
            p.check(g.panelsApart() && g.buttonPoint(Game::WindowGo).y > 0 && g.buttonPoint(Game::WindowGo).y < sh, "the fullest card fits into a small window"); go();
            const i32 people = sim.colony(0).people;
            p.check(dawn(u16(now + 3)) && sim.colony(0).people == people && sim.colony(0).report.settled == 0, "without a school everybody flies back"); p.frames(5); p.shot("61j_small_none");
        }
        first.checks += p.checks; first.failures += p.failures;
    }
}
void windowPart(Player& first, const std::string& data, u64 seed, uint32_t w, uint32_t h, float density) {
    std::printf("The supply ship\n");
    const auto change = [](GameData& d) { // short days, and everybody begins in the second age
        d.window.fromAge = 0; for (auto& o : d.window.offers) o.age = 0;
        for (auto& f : d.window.forecasts) f.age = 99;
        d.window.forecasts[FMeteors].age = d.window.forecasts[FDust].age = 0; d.window.forecasts[FDust].amount = 20;
        d.sky.dayTicks = 60 * kTicksPerSecond; d.sky.sunTicks = 40 * kTicksPerSecond; d.sky.startTicks = 12 * kTicksPerSecond; d.sky.firstStorm = d.sky.meteorFirst = 1 << 29;
        d.window.each = 4;
        BuildingType& l = d.buildings[0]; l.store = 1000; l.foodStore = 1000; l.oxygenStore = 2000; l.housing = 30; l.powerMake = 400;
        d.colony.start = {600, 600, 600}; d.colony.startFood = 800; d.colony.startOxygen = 1500; d.colony.arriveTicks = 1 << 24;
        for (BuildingType& t : d.buildings) if (t.id == "reactor") t.buildTicks = 40;
    };
    const std::string own = first.dir + "/home_window";
    std::filesystem::remove_all(own); std::filesystem::create_directories(own + "/saves");
    Game g(data, seed, 0, Game::Mode::Match, change, {0, 1, false, false, false});
    g.resize(w, h, density); g.edgePan = false; g.showHelp = false; g.guideOn = g.shipStops = g.escMenu = true; g.folder = own; g.start(first.r); g.audio = &Player::ears();
    Player p{&g, first.r, first.dir};
    const Sim& sim = g.sim();
    const auto offer = [&](Offer o) { g.render(first.r, false); return g.buttonPoint(int(Game::Offer0) + int(o)); };
    p.frames(5);
    p.check(g.dawnCard() && g.waits() && sim.window().number == 1, "Earth calls: the card opens and the game waits");
    p.shot("60a_earth_calls");
    u32 at = sim.tick(); p.frames(60);
    p.check(sim.tick() == at && g.panelsApart(), "it goes on waiting, and nothing covers anything else");
    p.check(offer(OReactor).x > 0 && offer(OSettlers).x > 0, "reactor kit and settlers are on offer");
    const i64 food = sim.colony(0).food;
    p.click(offer(OReactor)); p.frames(20);
    p.check(!g.dawnCard() && sim.tick() > at && sim.colony(0).coming(OReactor) && sim.colony(0).food < food - 100 * kSupply, "one click orders it, pays, and the game goes on");
    p.shot("60b_line");
    p.check(g.buttonPoint(Game::WindowCard).x > 0 && g.panelsApart(), "one line says when the ship comes and what it brings");
    p.click(g.buttonPoint(Game::WindowCard)); p.frames(10);
    at = sim.tick(); p.frames(30);
    p.check(g.dawnCard() && !g.waits() && sim.tick() > at, "a click on it opens the card again, without stopping the game"); p.shot("60c_changing");
    p.click(offer(OSettlers)); p.frames(10);
    p.check(sim.colony(0).coming(OSettlers) && !sim.colony(0).coming(OReactor), "another choice takes its place");
    p.click(offer(OSettlers)); p.frames(10); p.check(!sim.colony(0).coming(OSettlers), "and can be taken back");
    p.click(offer(OReactor)); p.frames(10);
    p.tap(SDL_SCANCODE_ESCAPE); p.frames(3); p.check(!g.dawnCard() && g.screen() == Game::Screen::None, "Escape closes the card");
    const Vec2i home = sim.buildings()[0].pos;
    g.camera().lookAt(toMetres(home), 95, 0.55f);
    p.check(p.wait(140, [&] { return sim.window().next - sim.tick() < 3 * kTicksPerSecond; }), "the days go by");
    p.frames(6); p.check(g.supplyHere(), "the ship comes down before dawn"); p.shot("60d_coming_down");
    p.wait(10, [&] { return g.waits(); }); p.frames(30);
    p.check(g.waits() && sim.window().number == 2 && g.supplyHere() && sim.colony(0).kits[KReactor] == 1, "it lands, the game waits, and the kit is here"); p.shot("60e_landed");
    p.check(g.panelsApart() && g.buttonPoint(Game::WindowStop).x > 0, "stopping here is offered");
    g.refreshSaves(); p.check(listSaves(own + "/saves").size() == 1, "and the game has been saved");
    p.click(g.buttonPoint(Game::WindowGo)); p.frames(20);
    p.check(!g.waits(), "it goes on without an order too");
    const u8 reactor = typeId(g, "reactor");
    const auto stock = sim.colony(0).stock;
    p.check(g.buttonPoint(reactor).x > 0, "the reactor stands in the row of buildings before its age"); p.move(g.buttonPoint(reactor)); p.frames(12); p.shot("60f_free_kit");
    p.click(g.buttonPoint(reactor)); p.frames(5);
    Vec2i spot{};
    for (i32 r = 5; r < 14 && !spot.x; r++) for (i32 y = -r; y <= r && !spot.x; y++) for (i32 x = -r; x <= r; x++) {
        const Vec2i q = sim.snap(reactor, {home.x + x * 4 * kMetre, home.y + y * 4 * kMetre});
        if (glm::length(toMetres(q) - glm::vec2(g.supplyAt().x, g.supplyAt().z)) > 24 && sim.canPlace(0, reactor, q) == Placing::Ok) { spot = q; break; }
    }
    g.camera().lookAt(toMetres(spot) + glm::vec2(12, 0), 80, 0.55f); p.move({float(w) / density / 2, 200}); p.frames(60);
    p.click(g.screenPoint(g.sitePoint(spot))); p.frames(10);
    p.check(sim.buildings().back().type == reactor && !sim.colony(0).kits[KReactor] && sim.colony(0).stock[Metals] == stock[Metals], "it is placed without cost");
    g.camera().lookAt(toMetres(home), 95, 0.55f);
    p.wait(60, [&] { return sim.tick() - sim.window().from > 47 * u32(kTicksPerSecond); }); p.frames(2); p.shot("60g_leaving");
    p.wait(12, [&] { return !g.supplyHere(); }); p.check(!g.supplyHere(), "the ship leaves again");
    p.check(p.wait(60, [&] { return sim.window().struck; }), "the forecast comes true"); p.frames(30); p.shot("60h_forecast");
    p.check(p.wait(140, [&] { return g.waits(); }) && sim.window().number == 3, "the next dawn"); p.frames(5); p.shot("60i_report");
    p.click(g.buttonPoint(Game::WindowStop)); p.frames(20);
    p.check(g.screen() == Game::Screen::Main, "save and stop goes to the main menu"); p.shot("60j_continue");
    p.click(g.buttonPoint(Game::Continue)); p.frames(20);
    p.check(g.playing() && !g.waits() && sim.window().number == 3, "and from there it goes on"); p.shot("60k_goes_on");
    first.checks += p.checks; first.failures += p.failures;

    { // The fullest card there can be, in a small window: six offers, two forecasts, two orders. And seedlings from Earth
        Game t(data, seed, 0, Game::Mode::Match, [&](GameData& d) {
            change(d); d.window.twoAge = d.window.roomAge = 0; d.window.twoPct = 100; d.window.each = 6; d.sky.dayTicks = 24 * kTicksPerSecond; d.sky.sunTicks = 16 * kTicksPerSecond; d.sky.startTicks = 4 * kTicksPerSecond;
            d.window.forecasts[FDust].amount = 5; d.climate.at[SMoss] = 0; // a lab, and warm enough for moss
            for (BuildingType& b : d.buildings) if (b.lab) { b.age = 0; b.buildTicks = 20; }
        }, {0, 1, false, false, false});
        const float sw = 1280, sh = 720;
        t.resize(uint32_t(sw * density), uint32_t(sh * density), density); t.edgePan = false; t.showHelp = false; t.guideOn = t.shipStops = true; t.start(first.r);
        Player m{&t, first.r, first.dir};
        const auto pick = [&](Offer o) { t.render(first.r, false); m.click(t.buttonPoint(int(Game::Offer0) + int(o))); m.frames(8); };
        m.frames(5); pick(OSeeds); if (!t.dawnCard()) { t.render(first.r, false); m.click(t.buttonPoint(Game::WindowCard)); m.frames(5); }
        pick(OSettlers);
        m.check(t.sim().colony(0).coming(OSeeds) && t.sim().colony(0).coming(OSettlers), "from the City age on the ship takes two orders");
        m.check(m.wait(90, [&] { return t.waits() && t.sim().window().number == 2; }) && t.sim().colony(0).kits[KSeeds] > 0, "seedlings have come");
        if (const u8 lab = typeId(t, "lab"); true) { // so that guest scientists are of use too
            Command c; c.type = CommandType::Place; c.building = lab; const Vec2i o = t.sim().buildings()[0].pos;
            for (const Unit& u : t.sim().units()) c.units.push_back(u.id);
            for (i32 q = 5; q < 14 && !c.target.x; q++) for (i32 x = -q; x <= q; x++) if (const Vec2i z = t.sim().snap(lab, {o.x + x * 4 * kMetre, o.y + q * 4 * kMetre}); t.sim().canPlace(0, lab, z) == Placing::Ok) { c.target = z; break; }
            t.render(first.r, false); m.click(t.buttonPoint(Game::WindowGo)); m.frames(5); t.issue(c);
        }
        const i32 free = t.sim().colony(0).kits[KSeeds];
        t.camera().lookAt(toMetres(t.sim().buildings()[0].pos), 90, 0.55f); m.frames(5); m.tap(SDL_SCANCODE_V); m.move({500, 300}); m.frames(5);
        const i32 ice = t.sim().colony(0).whole(Ice);
        m.button({480, 240}, SDL_BUTTON_LEFT, true); m.move({560, 330}); m.frames(5); m.shot("60n_free_seedlings"); m.button({560, 330}, SDL_BUTTON_LEFT, false); m.frames(20);
        const i32 left = t.sim().colony(0).kits[KSeeds]; int squares = 0; for (const Plant& q : t.sim().plants()) squares += q.kind != 0;
        std::printf("          %d squares, %d seedlings left, ice %d then %d\n", squares, left, ice, t.sim().colony(0).whole(Ice));
        m.check(squares >= 5 && squares <= free && left == free - squares && t.sim().colony(0).whole(Ice) >= ice - 5, "they are planted without cost");
        m.tap(SDL_SCANCODE_ESCAPE);
        m.check(m.wait(90, [&] { return t.waits() && t.sim().window().number == 3; }), "the third ship");
        m.frames(3); m.shot("60m_fullest_card");
        m.check(t.panelsApart() && t.buttonPoint(Game::WindowGo).y > 0 && t.buttonPoint(Game::WindowGo).y < sh, "the fullest card fits into a small window");
        m.click(t.buttonPoint(Game::WindowGo)); m.frames(10); m.shot("60o_small_line"); m.check(t.panelsApart(), "and so does the line");
        first.checks += m.checks; first.failures += m.failures;
    }

    { // A new chapter and the first call at once: first one card, then the other
        Game t(data, seed, 0, Game::Mode::Match, [&](GameData& d) { change(d); d.window.fromAge = 1; for (auto& x : d.ages) { x.ticks = 20; x.people = x.buildings = x.techs = 0; } }, {0, 1, false, false, false});
        t.resize(w, h, density); t.edgePan = false; t.showHelp = false; t.guideOn = t.shipStops = true; t.start(first.r);
        Player m{&t, first.r, first.dir};
        m.frames(20); m.check(!t.dawnCard() && !t.sim().window().number, "no ship in the first chapter");
        Command c; c.type = CommandType::Advance; t.issue(c);
        m.check(m.wait(20, [&] { return t.dawnCard(); }) && !t.chapterCard().empty() && t.waits(), "with the second chapter Earth calls");
        t.render(first.r, false); m.check(t.buttonPoint(Game::WindowGo).x <= 0 && t.panelsApart(), "first the card of the chapter"); m.shot("60p_chapter_first");
        m.click(t.buttonPoint(151)); m.frames(3); t.render(first.r, false);
        m.check(t.buttonPoint(Game::WindowGo).x > 0 && t.panelsApart(), "then that of the ship"); m.shot("60q_then_ship");
        m.tap(SDL_SCANCODE_ESCAPE); m.frames(3); m.check(!t.dawnCard() && !t.waits(), "and then the game goes on");
        first.checks += m.checks; first.failures += m.failures;
    }

    // Two people: nobody has to wait
    std::unique_ptr<Game> two[2]; std::vector<Player> q;
    for (int i = 0; i < 2; i++) {
        two[i] = std::make_unique<Game>(data, seed, 0, Game::Mode::Match, change, Game::Setup{1, 1, false, false, true, seed});
        two[i]->resize(w, h, density); two[i]->edgePan = false; two[i]->showHelp = false; two[i]->guideOn = two[i]->shipStops = true; two[i]->start(first.r); two[i]->netHere = true; two[i]->settings.name = i ? "Bob" : "Ann";
        q.push_back({two[i].get(), first.r, first.dir});
    }
    Game &a = *two[0], &b = *two[1];
    std::map<u32, u64> seen; bool same = true; int compared = 0;
    const auto both = [&](float seconds, const std::function<bool()>& done) {
        for (int i = 0; i < int(seconds * 60); i++) {
            a.update(1.f / 60); if (a.playing()) seen[a.sim().tick()] = a.sim().hash();
            b.update(1.f / 60);
            if (const auto it = seen.find(b.sim().tick()); b.playing() && it != seen.end()) { compared++; same = same && it->second == b.sim().hash(); }
            if (done()) return true;
            SDL_Delay(1);
        }
        return done();
    };
    a.host(0, true); b.join("127.0.0.1:" + std::to_string(a.port()));
    both(10, [&] { return a.net()->people().size() == 2; });
    a.render(first.r, false); q[0].click(a.buttonPoint(514));
    q[0].check(both(30, [&] { return a.playing() && b.playing() && b.sim().window().number == 1 && b.dawnCard(); }), "two people: the card opens for both");
    const u32 then = b.sim().tick(); both(1, [] { return false; });
    q[0].check(a.playing() && b.sim().tick() > then && !a.waits() && !b.waits(), "and the game goes on meanwhile");
    b.render(first.r, false); q[1].click(b.buttonPoint(int(Game::Offer0) + OSettlers));
    q[1].check(both(5, [&] { return a.sim().colony(1).coming(OSettlers); }) && !a.sim().colony(0).ordered[0], "Bob's order is Bob's alone");
    b.render(first.r, false); q[1].shot("60l_together"); q[1].check(b.panelsApart(), "with the card at the side");
    q[0].check(same && compared > 20, "both computers agree in " + std::to_string(compared) + " steps");
    for (const Player& x : q) { first.checks += x.checks; first.failures += x.failures; }
}

void placingPart(Player& first, const std::string& data, u64 seed, uint32_t w, uint32_t h, float density) {
    std::printf("Neighbours and practice\n");
    using S = Game::Screen;
    Game g(data, seed, 0, Game::Mode::Match, {}, {1, 1, false, false, true});
    g.resize(w, h, density); g.edgePan = false; g.start(first.r); g.audio = &Player::ears(); g.escMenu = true; g.showHelp = false;
    Player p{&g, first.r, first.dir};
    const Sim& sim = g.sim();
    p.frames(5); p.shot("38_main_menu_practice");
    p.click(g.buttonPoint(Game::Practice)); p.frames(20);
    p.check(g.playing() && g.practising() && g.screen() == S::None && !sim.isMatch() && sim.colony(0).people == 0, "practice starts from the main menu");
    p.shot("39a_practice");
    const Vec2i home = sim.buildings()[0].pos;
    // Finds a place whose fit is as wanted, moves there and clicks
    const auto find = [&](const char* id, const std::function<bool(const Fit&)>& want, Vec2i& out) {
        const u8 t = typeId(g, id);
        for (i32 r = 4; r < 40; r++) for (i32 y = -r; y <= r; y++) for (i32 x = -r; x <= r; x += std::abs(y) == r ? 1 : 2 * r) {
            const Vec2i q = sim.snap(t, {home.x + x * 4 * kMetre, home.y + y * 4 * kMetre});
            if (sim.canPlace(0, t, q, false) == Placing::Ok && want(sim.fitAt(0, t, q, 0))) { out = q; return true; }
        }
        return false;
    };
    const auto aim = [&](const char* id, Vec2i at, float dist = 75) {
        if (g.placing() != typeId(g, id)) { if (g.placing()) p.tap(SDL_SCANCODE_ESCAPE); p.click(g.buttonPoint(typeId(g, id))); }
        g.camera().lookAt(toMetres(at) + glm::vec2(12, 0), dist, 0.55f); p.move({float(w) / density / 2, 200}); p.frames(60);
        p.move(g.screenPoint(g.sitePoint(at))); p.frames(12);
    };
    const auto place = [&](const char* id, Vec2i at) { const size_t had = sim.buildings().size(); aim(id, at); p.click(g.screenPoint(g.sitePoint(at))); p.frames(4); return sim.buildings().size() == had + 1 && sim.buildings().back().done; };
    Vec2i at{}, bad{};
    bool ok = find("extractor", [](const Fit&) { return true; }, at) && place("extractor", at);
    p.check(ok && p.heard(Sound::Place) > 0, "a building is free, stands at once and lands with a thud");
    ok = find("greenhouse", [](const Fit& f) { return f.score() == 0; }, bad); aim("greenhouse", bad);
    p.check(ok && g.fit().links.empty(), "away from everything nothing is promised"); p.shot("39b_nothing_near");
    const size_t ticks = p.heard(Sound::Fit);
    ok = find("greenhouse", [](const Fit& f) { return f.pct == 25; }, at); aim("greenhouse", at);
    p.check(ok && g.fit().pct == 25 && p.heard(Sound::Fit) == ticks + 1, "beside the ice extractor the gain is shown, with one soft tick"); p.shot("39c_food_gain");
    p.check(g.panelsApart(), "and nothing covers anything else");
    p.click(g.screenPoint(g.sitePoint(at))); p.frames(1);
    p.check(g.glows() > 0, "the click runs a line to the neighbour at once"); p.shot("39d_click"); p.frames(50); p.shot("39e_works_better");
    p.check(sim.buildings().back().fit == 25 && p.heard(Sound::Fit) > ticks + 1, "ready, the greenhouse makes a quarter more and says so");
    p.check(g.placing() != 0, "and the next one can follow at once"); p.tap(SDL_SCANCODE_ESCAPE);
    p.click(g.screenPoint(g.sitePoint(at) + glm::vec3(0, 2, 0))); p.frames(4); p.shot("39f_card");
    p.check(g.selectedBuilding() == sim.buildings().back().id && g.panelsApart(), "its card tells why");
    ok = find("dome", [](const Fit& f) { return f.pct == 25; }, at) && place("dome", at); p.frames(160);
    p.check(ok && sim.buildings().back().fit == 25, "homes beside the greenhouse have more room");
    const u32 dome = sim.buildings().back().id;
    ok = find("garage", [&](const Fit& f) { return f.others < 0; }, at); aim("garage", at);
    p.check(ok && g.fit().others == -25, "a noisy garage beside them warns before the click"); p.shot("39g_noise");
    p.tap(SDL_SCANCODE_ESCAPE); p.frames(2);
    p.check(sim.findBuilding(dome)->fit == 25 && !g.placing(), "and Escape leaves everything as it was");
    int placed = 0;
    for (int i = 0; i < 12; i++) { const char* const ids[] = {"solar", "storage", "refinery", "greenhouse", "dome", "extractor"}; const char* id = ids[i % 6]; if (find(id, [&](const Fit& f) { return f.score() >= (i % 6 > 1 ? 25 : 0); }, at) && place(id, at)) placed++; }
    p.check(placed >= 9, "a base grows with a gain nearly everywhere (" + std::to_string(placed) + " of 12)");
    if (g.placing()) p.tap(SDL_SCANCODE_ESCAPE);
    g.camera().lookAt(toMetres(home), 110, 0.55f); p.frames(10); p.shot("39h_practice_base");
    p.wait(60, [] { return false; });
    p.check(sim.colony(0).people == 0 && !sim.storm() && g.playing(), "nobody comes and nothing disturbs");
    p.tap(SDL_SCANCODE_F10); p.frames(3); p.shot("39i_practice_menu");
    p.check(g.screen() == S::Pause && g.buttonPoint(507).x < 0, "its menu has nothing to save");
    p.click(g.buttonPoint(509)); p.frames(5);
    p.check(g.screen() == S::Main && !g.practising() && sim.isMatch() && sim.data().buildings[typeId(g, "greenhouse")].crew > 0, "and leads back to the main menu and the real rules");
    p.click(g.buttonPoint(501)); p.frames(2); p.tap(SDL_SCANCODE_RETURN); p.frames(20);
    p.check(g.playing() && sim.isMatch() && sim.colony(0).people > 0, "where a real game can be started"); p.shot("39j_game_after_practice");
    first.checks += p.checks; first.failures += p.failures;
}

// The landing before a solo match: flown with the keys, crashed, tried again and skipped.
void landingPart(Player& first, const std::string& data, u64 seed, uint32_t w, uint32_t h, float density) {
    std::printf("The landing\n");
    using S = Game::Screen;
    using End = Landing::End;
    const std::string folder = first.dir + "/flown";
    std::filesystem::remove_all(folder);
    Game g(data, seed, 0, Game::Mode::Match, {}, {1, 1, false, false, true});
    g.resize(w, h, density); g.edgePan = false; g.start(first.r); g.useHome(folder); g.edgePan = false; g.escMenu = true; g.showHelp = false; g.landingOn = g.guideOn = true; g.settings.beginning = 1;
    g.audio = &Player::ears(); g.setVolume(2);
    Player p{&g, first.r, first.dir};
    const Sim& sim = g.sim();
    p.frames(10);
    p.click(g.buttonPoint(501)); p.frames(2);
    p.shot("60_start_with_landing");
    p.check(g.settings.beginning == 1 && g.buttonPoint(147).x > 0, "a match can begin with the landing");
    p.tap(SDL_SCANCODE_RETURN); p.frames(6);
    p.check(g.screen() == S::Landing && g.flying() && sim.tick() == 0, "Start begins high above the landing site, and the match waits");
    p.shot("61_high_above");
    for (SDL_Scancode k : {SDL_SCANCODE_F10, SDL_SCANCODE_H, SDL_SCANCODE_T, SDL_SCANCODE_B, SDL_SCANCODE_1, SDL_SCANCODE_I, SDL_SCANCODE_P, SDL_SCANCODE_F5, SDL_SCANCODE_DELETE, SDL_SCANCODE_X, SDL_SCANCODE_TAB, SDL_SCANCODE_RETURN}) p.tap(k);
    p.click({float(w) * 0.5f, float(h) * 0.4f}); p.frames(2);
    p.check(g.screen() == S::Landing && g.flying() && !g.showHelp && sim.tick() == 0 && listSaves(folder + "/saves").empty(), "the colony's keys do nothing up here");
    const auto menuAndBack = [&](const char* what) { // from a panel of the landing
        p.click(g.buttonPoint(509)); p.frames(2);
        const bool gone = !g.flying() && g.screen() == S::Main && g.settings.beginning == 1 && listSaves(folder + "/saves").empty();
        p.click(g.buttonPoint(501)); p.frames(2); p.tap(SDL_SCANCODE_RETURN); p.frames(3);
        p.check(gone && g.flying() && g.flying()->pos.y > 440 && g.screen() == S::Landing, what);
    };
    p.tap(SDL_SCANCODE_ESCAPE); p.frames(2);
    menuAndBack("from the pause to the main menu, and a new landing");
    p.tap(SDL_SCANCODE_ESCAPE); p.frames(2);
    const float at = g.flying()->pos.y; p.frames(40);
    p.check(g.flying()->pos.y == at, "Escape stops everything");
    p.shot("62_paused");
    p.tap(SDL_SCANCODE_RETURN); p.frames(20);
    p.check(g.flying()->pos.y < at, "and Return goes on");
    p.check(p.wait(60, [&] { return g.flying()->end != End::Flying; }) && g.flying()->end == End::Crash, "without braking the ship is lost");
    p.frames(8); p.shot("63_crash"); p.frames(110); p.shot("64_try_again");
    p.check(g.screen() == S::Landing && g.buttonPoint(143).x > 0 && g.settings.beginning == 1, "a crash only offers another try");
    menuAndBack("from the crash to the main menu, and a new landing");
    p.check(p.wait(60, [&] { return g.flying()->end != End::Flying; }), "lost again"); p.frames(110);
    p.click(g.buttonPoint(143)); p.frames(3);
    p.check(g.flying() && g.flying()->end == End::Flying && g.flying()->pos.y > 400, "the second try starts at the top again");
    // The computer decides, but only through the keys
    std::set<SDL_Scancode> held;
    const auto hold = [&](SDL_Scancode k, bool on) { if (on == bool(held.count(k))) return; p.key(k, on); if (on) held.insert(k); else held.erase(k); };
    bool mid = false, low = false, dusty = false;
    for (int i = 0; i < 90 * 60 && g.flying()->end == End::Flying; i++) {
        const Landing& l = *g.flying();
        const Stick s = autopilot(l, g.flightHeight());
        hold(SDL_SCANCODE_SPACE, s.burn); hold(SDL_SCANCODE_D, s.lean > 0.5f); hold(SDL_SCANCODE_A, s.lean < -0.5f);
        g.update(1.f / 60);
        if (i % 6 == 5) g.render(p.r, false);
        if (!mid && g.flightHeight() < 230 && l.engine > 0.9f) { mid = true; p.shot("65_braking"); }
        if (!low && g.flightHeight() < 70 && l.engine > 0.9f) { low = true; p.shot("66_near_the_site"); }
        if (!dusty && g.flightHeight() < 9 && l.engine > 0.6f) { dusty = true; p.shot("67_dust"); }
    }
    for (SDL_Scancode k : std::set<SDL_Scancode>(held)) hold(k, false);
    std::printf("  touched down after %.0f s with %.0f s of fuel, falling %.1f m/s\n", double(g.flying()->time), double(g.flying()->fuel), double(-g.flying()->vel.y));
    const End how = g.flying()->end;
    p.check(how == End::Clean, "flown with Space, A and D it lands cleanly");
    p.frames(50); p.shot("68_landed");
    p.check(p.wait(10, [&] { return !g.flying(); }), "the colony follows");
    const i32 metals = g.sim().data().colony.start[Metals];
    p.check(g.screen() == S::None && g.playing() && sim.colony(0).whole(Metals) == metals + (how == End::Clean ? 40 : 0) && sim.colony(1).whole(Metals) == metals, "a clean landing brings 40 extra metals, for you only");
    p.frames(5); p.shot("69_the_dust_settles"); p.frames(170); p.shot("70_the_colony_begins");
    p.check(sim.tick() > 40 && g.shownBuildings().size() == 1 && g.camera().dist > 50, "the match runs, seen from the usual height");
    Settings kept; kept.load(folder + "/settings.ini");
    p.check(g.settings.beginning == 0 && kept.beginning == 0, "from now on the landing is only flown when asked for");
    p.tap(SDL_SCANCODE_A, SDL_KMOD_LCTRL); p.check(g.selection().ids().size() == 6, "the keys belong to the colony again");
    p.tap(SDL_SCANCODE_ESCAPE); p.tap(SDL_SCANCODE_ESCAPE); p.frames(2); p.click(g.buttonPoint(509)); p.frames(2);
    p.click(g.buttonPoint(501)); p.frames(2); p.tap(SDL_SCANCODE_RETURN); p.frames(3);
    p.check(!g.flying() && g.playing() && sim.colony(0).whole(Metals) == metals, "the next match starts on the ground, without a reward");
    const u64 plain = sim.hash(); (void)plain;
    p.tap(SDL_SCANCODE_ESCAPE); p.frames(2); p.click(g.buttonPoint(509)); p.frames(2); p.click(g.buttonPoint(501)); p.frames(2);
    p.click(g.buttonPoint(147)); p.frames(2); p.tap(SDL_SCANCODE_RETURN); p.frames(3);
    p.check(g.flying(), "it can be asked for again");
    p.tap(SDL_SCANCODE_ESCAPE); p.frames(2); p.click(g.buttonPoint(142)); p.frames(3);
    p.check(!g.flying() && g.playing() && g.screen() == S::None && sim.colony(0).whole(Metals) == metals, "and skipped, with the usual supplies");
    p.check(Player::heard(Sound::Impact) > 0 && Player::ears().mixer().loopVolume(Sound::Rocket) == 0, "the engine is silent afterwards");
    first.checks += p.checks; first.failures += p.failures;
}

// From Earth to the landing: the story, the launch and the trip, with keys and buttons only.
void voyagePart(Player& first, const std::string& data, u64 seed, uint32_t w, uint32_t h, float density) {
    std::printf("From Earth\n");
    using S = Game::Screen;
    using End = rf::Launch::End;
    using Part = rf::Launch::Part;
    const std::string folder = first.dir + "/from_earth";
    std::filesystem::remove_all(folder);
    Game g(data, seed, 0, Game::Mode::Match, {}, {1, 1, false, false, true});
    g.resize(w, h, density); g.edgePan = false; g.start(first.r); g.useHome(folder); g.edgePan = false; g.escMenu = true; g.showHelp = false; g.landingOn = g.guideOn = true; // as somebody new has it
    g.audio = &Player::ears(); g.setVolume(2);
    Player p{&g, first.r, first.dir};
    const Sim& sim = g.sim();
    p.frames(5); p.click(g.buttonPoint(501)); p.frames(2);
    p.shot("80_where_to_begin");
    p.check(g.settings.beginning == 2 && g.buttonPoint(146).x > 0 && g.buttonPoint(147).x > 0 && g.buttonPoint(148).x > 0, "the first match begins on Earth, and there is a choice");
    p.tap(SDL_SCANCODE_RETURN); p.frames(2);
    p.check(g.voyagePart() == 0 && g.voyagePage() == 0 && g.screen() == S::Landing && sim.tick() == 0, "Start tells the story, and the match waits");
    for (SDL_Scancode k : {SDL_SCANCODE_F10, SDL_SCANCODE_H, SDL_SCANCODE_T, SDL_SCANCODE_B, SDL_SCANCODE_1, SDL_SCANCODE_I, SDL_SCANCODE_P, SDL_SCANCODE_F5, SDL_SCANCODE_DELETE, SDL_SCANCODE_X, SDL_SCANCODE_TAB}) p.tap(k);
    p.frames(2);
    p.check(g.voyagePart() == 0 && g.voyagePage() == 0 && !g.showHelp && listSaves(folder + "/saves").empty(), "the colony's keys do nothing on Earth");
    const char* const pages[] = {"81_story_earth", "82_story_city", "83_story_dry", "84_story_rocket", "85_story_people"};
    p.frames(170); p.shot(pages[0]);
    const auto& ear = Player::ears().mixer();
    p.check(ear.piece() == 0 && ear.musicAt(0) > 2.5, "with music");
    p.check(p.wait(8, [&] { return g.voyagePage() == 1; }), "the story goes on by itself");
    p.frames(30); p.check(ear.piece() == 1 && ear.musicAt(1) > 0.3 && ear.musicAt(1) < 0.7 && ear.musicAt(0) > 8.5, "the music changes with the picture, and the last tone rings on");
    p.frames(140); p.shot(pages[1]);
    p.tap(SDL_SCANCODE_ESCAPE); p.frames(60); p.shot("86_story_paused");
    const double waits = ear.musicAt(1); p.frames(30); p.check(waits > 0 && ear.musicAt(1) == waits, "the music waits too");
    p.tap(SDL_SCANCODE_RETURN); p.frames(2);
    p.check(g.voyagePage() == 1 && !g.flightPaused(), "Escape waits, and Return goes on");
    p.click(g.buttonPoint(149)); p.frames(170); p.shot(pages[2]);
    p.check(g.voyagePage() == 2, "a click shows the next picture");
    p.tap(SDL_SCANCODE_SPACE); p.frames(170); p.shot(pages[3]);
    p.tap(SDL_SCANCODE_RIGHT); p.frames(200); p.shot(pages[4]);
    p.check(ear.piece() == 4 && ear.musicAt(3) < 0, "a scene cut short takes its music along");
    p.key(SDL_SCANCODE_SPACE, true); p.frames(100);
    p.check(ear.piece() < 0 && ear.musicAt(4) < 0, "on the pad the music is over");
    p.check(g.launching() && g.launching()->part == Part::Ready, "a key still held from the story does not start the engines");
    p.key(SDL_SCANCODE_SPACE, false); p.frames(2); p.shot("87_on_the_pad");
    p.tap(SDL_SCANCODE_SPACE); p.frames(130); p.shot("88_countdown");
    p.check(g.launching()->part == Part::Countdown && g.launching()->engine > 0, "Space starts the count");
    p.key(SDL_SCANCODE_D, true);
    p.check(p.wait(40, [&] { return g.launching()->end == End::Lost; }), "turning right all the time loses the rocket");
    p.key(SDL_SCANCODE_D, false); p.frames(12); p.shot("89_lost"); p.frames(110); p.shot("90_try_again");
    p.check(g.voyagePart() == 1 && g.buttonPoint(143).x > 0 && g.settings.beginning == 2, "it only offers another try");
    p.click(g.buttonPoint(143)); p.frames(3);
    p.check(g.launching() && g.launching()->part == Part::Ready, "the second try starts on the pad again");
    std::set<SDL_Scancode> held;
    const auto hold = [&](SDL_Scancode k, bool on) { if (on == bool(held.count(k))) return; p.key(k, on); if (on) held.insert(k); else held.erase(k); };
    const auto letGo = [&] { for (SDL_Scancode k : std::set<SDL_Scancode>(held)) hold(k, false); };
    const struct { float at; const char* name; } moments[] = {{1.2f, "91_lift_off"}, {5, "92_away"}, {11, "93_climbing"}, {18, "94_above_the_clouds"}, {31, "95_second_stage"}, {42, "96_thin_air"}, {52, "97_black_sky"}};
    size_t m = 0; bool dropShown = false, staged = false;
    for (int i = 0; i < 120 * 60 && g.launching() && g.launching()->end == End::Flying; i++) {
        const Launch l = *g.launching();
        const Stick s = launchPilot(l);
        hold(SDL_SCANCODE_SPACE, s.burn); hold(SDL_SCANCODE_D, s.lean > 0.5f); hold(SDL_SCANCODE_A, s.lean < -0.5f);
        g.update(1.f / 60);
        if (i % 6 == 5) g.render(p.r, false);
        if (m < std::size(moments) && l.time > moments[m].at) p.shot(moments[m++].name);
        if (!dropShown && l.part == Part::Drop && l.waited > 0.1f) { dropShown = true; p.shot("98_empty_stage"); }
        if (!staged && l.part == Part::Second && l.fuel < 0.97f) { staged = true; p.shot("99_stage_dropped"); }
    }
    letGo();
    p.check(g.launching() && g.launching()->end == End::Space, "flown with A, D and Space it reaches space");
    if (g.launching()) std::printf("  in space after %.0f s, at %.1f km/s\n", double(g.launching()->time), double(g.launching()->speed / 1000));
    p.frames(30); p.shot("99a_in_space");
    p.check(p.wait(10, [&] { return g.voyagePart() == 2; }), "the trip follows");
    p.frames(70); p.shot("99b_good_bye_earth"); p.frames(190); p.shot("99c_towards_mars");
    bool near = false, mid = false;
    p.key(SDL_SCANCODE_D, true); p.frames(150); p.shot("99d_off_course"); p.key(SDL_SCANCODE_D, false);
    p.check(g.crossing() && !g.crossing()->onCourse(), "the ship can leave its course");
    for (int i = 0; i < 90 * 60 && g.crossing() && !g.crossing()->there(); i++) {
        const float s = tripPilot(*g.crossing());
        hold(SDL_SCANCODE_D, s > 0.5f); hold(SDL_SCANCODE_A, s < -0.5f);
        g.update(1.f / 60);
        if (i % 6 == 5) g.render(p.r, false);
        if (!mid && g.crossing()->way > 0.6f) { mid = true; p.shot("99e_half_way"); }
        if (!near && g.crossing()->way > 0.97f) { near = true; p.shot("99f_mars"); }
    }
    letGo();
    if (g.crossing()) std::printf("  at Mars after %.0f days\n", double(g.crossing()->days()));
    p.check(g.crossing() && g.crossing()->there() && g.crossing()->days() > 212 && g.crossing()->days() < 260, "off course it takes longer, but it arrives");
    p.frames(20); p.shot("99g_arrived");
    p.check(p.wait(10, [&] { return g.flying(); }) && g.flying()->pos.y > 430 && sim.tick() == 0, "and the landing begins");
    Settings kept; kept.load(folder + "/settings.ini");
    p.check(kept.beginning == 1, "next time the story is not told again");
    p.frames(70); p.shot("99h_the_landing");
    p.tap(SDL_SCANCODE_ESCAPE); p.frames(2); p.click(g.buttonPoint(142)); p.frames(200);
    const i32 metals = sim.data().colony.start[Metals];
    p.check(g.playing() && g.voyagePart() < 0 && sim.tick() > 40 && sim.colony(0).whole(Metals) >= metals - 1 && sim.colony(0).whole(Metals) < metals + 40, "then the colony, on Mars");
    p.shot("99i_the_colony");
    // Skipping
    const auto again = [&] { p.tap(SDL_SCANCODE_ESCAPE); p.frames(2); p.click(g.buttonPoint(509)); p.frames(2); p.click(g.buttonPoint(501)); p.frames(2); p.click(g.buttonPoint(146)); p.frames(2); p.tap(SDL_SCANCODE_RETURN); p.frames(2); };
    again();
    p.check(g.voyagePart() == 0 && g.settings.beginning == 2, "the story can be asked for again");
    bool each = true;
    for (int i = 1; i <= 3; i++) { p.click(g.buttonPoint(150)); p.frames(2); each = each && g.voyagePart() == i; }
    p.check(each, "each part can be skipped with one click");
    again();
    p.click(g.buttonPoint(150)); p.frames(3); p.tap(SDL_SCANCODE_ESCAPE); p.frames(2); p.shot("99j_launch_paused"); p.click(g.buttonPoint(509)); p.frames(2);
    p.check(g.screen() == S::Main && g.voyagePart() < 0 && g.settings.beginning == 2, "from the launch pad to the main menu");
    p.click(g.buttonPoint(501)); p.frames(2); p.tap(SDL_SCANCODE_RETURN); p.frames(2); p.tap(SDL_SCANCODE_ESCAPE); p.frames(2); p.click(g.buttonPoint(142)); p.frames(3);
    p.check(g.playing() && g.voyagePart() < 0 && g.screen() == S::None && g.settings.beginning == 0 && sim.colony(0).whole(Metals) == metals, "and everything can be skipped at once");
    p.frames(60);
    p.check(Player::ears().mixer().loopVolume(Sound::Rocket) == 0, "the engines are silent afterwards");
    first.checks += p.checks; first.failures += p.failures;
}

// Two people plant big areas in a shared match, at the same time and while one computer hangs: every square arrives.
void sharedGarden(Player& first, const std::string& data, u64 seed, uint32_t w, uint32_t h, float density) {
    std::printf("Shared garden\n");
    const glm::vec2 view(float(w) / density, float(h) / density);
    const auto change = [](GameData& d) { d.climate.at[SMoss] = d.climate.at[SBushes] = 0; d.climate.plants[Moss].spreadTicks = d.climate.plants[Bushes].spreadTicks = 1 << 28; d.sky = {}; d.colony.start = {4000, 4000, 900}; d.buildings[0].store = 4000; }; // nothing spreads: what grows was planted
    std::unique_ptr<Game> g[2]; std::vector<Player> p;
    for (int i = 0; i < 2; i++) {
        g[i] = std::make_unique<Game>(data, seed, 0, Game::Mode::Match, change, Game::Setup{1, 1, false, false, true, seed});
        g[i]->resize(w, h, density); g[i]->edgePan = false; g[i]->showHelp = false; g[i]->start(first.r); g[i]->netHere = true; g[i]->settings.name = i ? "Bob" : "Ann";
        p.push_back({g[i].get(), first.r, first.dir});
    }
    Game &a = *g[0], &b = *g[1];
    const auto both = [&](float seconds, const std::function<bool()>& done) { for (int i = 0; i < int(seconds * 60); i++) { a.update(1.f / 60); b.update(1.f / 60); if (done()) return true; SDL_Delay(1); } return done(); };
    a.host(0, true); b.join("127.0.0.1:" + std::to_string(a.port()));
    both(10, [&] { return a.net()->people().size() == 2; });
    a.render(first.r, false); p[0].click(a.buttonPoint(514));
    p[0].check(both(30, [&] { return a.playing() && b.playing() && b.sim().tick() > 40; }), "a match for two begins");
    if (!a.playing() || !b.playing()) { first.checks += p[0].checks; first.failures += p[0].failures; return; }
    const auto count = [&](const Game& in, u8 who) { int n = 0; for (const Plant& q : in.sim().plants()) n += q.kind && q.owner == who; return n; };
    const auto ice = [&](u8 who) { return a.sim().colony(who).whole(Ice); };
    // Drags a box around the lander; the squares that are to be planted
    const auto drag = [&](int i, glm::vec2 from, glm::vec2 to) {
        Player& q = p[size_t(i)]; const glm::vec2 l = from * view, r = to * view;
        q.tap(SDL_SCANCODE_V); q.move(l); q.button(l, SDL_BUTTON_LEFT, true); q.move(r); g[i]->update(1.f / 60);
        q.button(r, SDL_BUTTON_LEFT, false);
        return int(g[i]->toPlant());
    };
    for (int i = 0; i < 2; i++) for (const Building& o : g[i]->sim().buildings()) if (o.owner == i && o.type == 0) g[i]->camera().lookAt(toMetres(o.pos), 120, 0.55f);
    both(0.3f, [] { return false; }); a.render(first.r, false); b.render(first.r, false);
    const int ice0 = ice(0), ice1 = ice(1), wantA = drag(0, {0.22f, 0.2f}, {0.8f, 0.6f}), wantB = drag(1, {0.22f, 0.2f}, {0.8f, 0.6f}), each = a.sim().data().climate.plants[Moss].cost[Ice];
    both(4, [] { return false; });
    std::printf("          Ann %d of %d squares, Bob %d of %d\n", count(a, 0), wantA, count(a, 1), wantB);
    p[1].check(wantA > 45 && wantB > 45 && count(a, 0) == wantA && count(a, 1) == wantB, "both plant a big area at once, and every square arrives");
    p[1].check(ice0 - ice(0) >= wantA * each && ice0 - ice(0) <= wantA * each + 10 && ice1 - ice(1) >= wantB * each && ice1 - ice(1) <= wantB * each + 10, "each square is paid for once");
    b.render(first.r, false); p[1].shot("48_shared_garden");
    // Then bushes in place of the moss, while a computer hangs: orders pile up and arrive all at once
    const auto bushes = [&](const Game& in, u8 who) { int n = 0; for (const Plant& q : in.sim().plants()) n += q.kind == Bushes && q.owner == who; return n; };
    const auto lag = [&](int i, int other, const char* what) {
        p[size_t(i)].tap(SDL_SCANCODE_V); // moss; the next one is for bushes
        for (int n = 0; n < 150 && other != i; n++) { g[other]->update(1.f / 60); SDL_Delay(1); } // i has fallen behind
        const int more = drag(i, {0.1f, 0.15f}, {0.9f, 0.62f});
        for (int n = 0; n < 6; n++) { for (int k = 0; k < 12; k++) { g[i]->update(1.f / 60); SDL_Delay(1); } g[1 - i]->update(0.2f); } // and the other one stutters
        both(6, [] { return false; });
        std::printf("          %s: %d of %d squares\n", what, bushes(a, u8(i)), more);
        p[size_t(i)].check(more > 80 && bushes(a, u8(i)) == more && bushes(b, u8(i)) == more, std::string("nothing is lost when ") + what);
    };
    lag(1, 0, "the guest has fallen behind");
    lag(0, 1, "the host stutters");
    std::map<u32, u64> ha; bool same = true; int compared = 0;
    for (int i = 0; i < 200; i++) { a.update(1.f / 60); ha[a.sim().tick()] = a.sim().hash(); b.update(1.f / 60); SDL_Delay(1); if (const auto it = ha.find(b.sim().tick()); it != ha.end()) { compared++; same = same && it->second == b.sim().hash(); } }
    p[1].check(a.net() && b.net() && same && compared > 30, "and both games are still equal, step by step");
    first.checks += p[0].checks + p[1].checks; first.failures += p[0].failures + p[1].failures;
}

// A shared match goes on past 100% air: the same rule and the same city for both, also while one still reads the result.
void sharedCity(Player& first, const std::string& data, u64 seed, uint32_t w, uint32_t h, float density) {
    std::printf("Shared city\n");
    using S = Game::Screen;
    const auto change = [](GameData& d) { // breathable after a minute
        d.sky = {}; d.colony.start = {900, 900, 900}; d.buildings[0].store = 2000; d.buildings[0].terraform = d.match.terraform; d.climate.gapMin = d.climate.gapMax = 1000000;
        for (BuildingType& t : d.buildings) if (t.id == "dome") { t.age = 0; t.buildTicks = 100; } else if (t.launch) { t.age = 0; t.buildTicks = 100; t.cost = {}; t.powerUse = 10; t.crew = 1; }
        d.colony.ship.need = {200, 100, 100, 20}; for (auto& f : d.colony.ship.rate) f *= 2; d.colony.ship.keep = 20; d.colony.ship.boardTicks = 60; d.colony.pipeRange = 400 * kMetre;
    };
    std::unique_ptr<Game> g[2]; std::vector<Player> p;
    for (int i = 0; i < 2; i++) {
        g[i] = std::make_unique<Game>(data, seed, 0, Game::Mode::Match, change, Game::Setup{1, 1, false, false, true, seed});
        g[i]->resize(w, h, density); g[i]->edgePan = false; g[i]->showHelp = false; g[i]->guideOn = true; g[i]->start(first.r); g[i]->netHere = true; g[i]->settings.name = i ? "Bob" : "Ann";
        p.push_back({g[i].get(), first.r, first.dir});
    }
    Game &a = *g[0], &b = *g[1];
    std::map<u32, u64> ha; bool same = true; int before = 0, after = 0;
    const auto both = [&](float seconds, const std::function<bool()>& done) {
        for (int i = 0; i < int(seconds * 60); i++) {
            a.update(1.f / 60); if (a.playing()) ha[a.sim().tick()] = a.sim().hash();
            b.update(1.f / 60);
            if (const auto it = ha.find(b.sim().tick()); b.playing() && it != ha.end()) { (b.sim().breathable() ? after : before)++; same = same && it->second == b.sim().hash(); }
            if (done()) return true;
            SDL_Delay(1);
        }
        return done();
    };
    a.host(0, true); b.join("127.0.0.1:" + std::to_string(a.port()));
    both(10, [&] { return a.net()->people().size() == 2; });
    a.render(first.r, false); p[0].click(a.buttonPoint(514));
    p[0].check(both(30, [&] { return a.playing() && b.playing() && b.sim().tick() > 20; }), "another match for two begins");
    if (!a.playing() || !b.playing()) { first.checks += p[0].checks; first.failures += p[0].failures; return; }
    const u8 dome = typeId(a, "dome");
    Vec2i home[2];
    for (const Building& o : a.sim().buildings()) if (o.type == 0 && o.owner < 2) home[o.owner] = o.pos;
    for (int n = 0; n < 2; n++) { // two domes each
        for (int i = 0; i < 2; i++) {
            const Sim& s = g[i]->sim();
            Command c; c.type = CommandType::Place; c.building = dome;
            for (const Unit& u : s.units()) if (u.owner == i) c.units.push_back(u.id);
            for (i32 r = 4; r < 20 && !c.target.x; r++) for (i32 y = -r; y <= r && !c.target.x; y++) for (i32 x = -r; x <= r; x++)
                if (const Vec2i q = s.snap(dome, {home[i].x + x * 4 * kMetre, home[i].y + y * 4 * kMetre}); s.canPlace(u8(i), dome, q) == Placing::Ok) { c.target = q; break; }
            g[i]->issue(c);
        }
        both(1, [] { return false; });
    }
    p[0].check(both(90, [&] { return !a.chapterCard().empty() && !b.chapterCard().empty(); }) && a.sim().breathable() && b.sim().breathable() && a.sim().result().how == Win::None, "the air can be breathed on both computers, for both, and nobody has won");
    b.render(first.r, false); p[1].shot("49a_shared_milestone"); p[1].check(b.panelsApart(), "with a card for each");
    a.render(first.r, false); p[0].click(a.buttonPoint(151)); a.render(first.r, false); b.render(first.r, false); p[1].click(b.buttonPoint(151));
    const u32 at = b.sim().tick();
    both(5, [] { return false; });
    p[0].check(a.screen() == S::None && b.screen() == S::None && a.net() && b.net() && b.sim().tick() > at + 60 && a.sim().breathable(), "and the game goes on for both");
    p[1].check(both(City::kSpread + City::kDown + City::kUp + 5, [&] { return a.homesShown() == b.homesShown() && a.homesShown() >= 2 && a.pipesDrawn() + b.pipesDrawn() == 0; }), "domes turn into houses for both");
    p[1].check(both(60, [&] { return !a.residentsOut().empty() && !b.residentsOut().empty(); }), "and residents walk in both cities");
    b.camera().lookAt(toMetres(home[1]), 75, 0.55f); for (int i = 0; i < 12; i++) both(0.1f, [] { return false; });
    b.render(first.r, false); p[1].shot("49_shared_city");
    p[1].check(a.net() && b.net() && same && before > 100 && after > 300 && a.sim().colony(1).oxygenUse == 0 && b.sim().colony(0).oxygenUse == 0, "and both games are still equal, step by step");
    // One ship for both: Ann builds the site, Bob holds his share back for a while
    { const Sim& s = a.sim(); Command c; c.type = CommandType::Place; c.building = typeId(a, "launchsite"); c.target = {-1, -1};
      for (const Unit& u : s.units()) if (u.owner == 0) c.units.push_back(u.id);
      for (i32 r = 6; r < 60 && c.target.x < 0; r++) for (i32 y = -r; y <= r && c.target.x < 0; y++) for (i32 x = -r; x <= r; x += std::abs(y) == r ? 1 : 2 * r)
          if (const Vec2i q = s.snap(c.building, {home[0].x + x * 4 * kMetre, home[0].y + y * 4 * kMetre}); q.x > 0 && q.y > 0 && s.canPlace(0, c.building, q) == Placing::Ok) { c.target = q; break; }
      a.issue(c); }
    p[0].check(both(120, [&] { return b.sim().launchSite(1) && b.sim().launchSite(1)->done; }), "a launch site for both is built");
    if (const Building* site = b.sim().launchSite(1)) {
        const Vec2i at2 = site->pos; b.camera().lookAt(toMetres(at2), 130, 0.55f); for (int i = 0; i < 6; i++) both(0.1f, [] { return false; });
        p[1].click(b.screenPoint(b.sitePoint(at2) + glm::vec3(5, 1, 5))); b.render(first.r, false);
        p[1].check(b.selectedBuilding() == site->id && b.buttonPoint(178).x > 0, "Bob opens the card of Ann's launch site");
        p[1].click(b.buttonPoint(178)); both(2, [] { return false; }); const i64 held = b.sim().colony(1).given[ShipMetals]; both(6, [] { return false; });
        p[1].check(a.sim().colony(1).shipRest && !a.sim().colony(0).shipRest && b.sim().colony(1).given[ShipMetals] == held && a.sim().colony(0).given[ShipMetals] > 0, "and holds back his own supplies, not hers");
        b.render(first.r, false); p[1].shot("49b_one_ship_for_both"); p[1].check(b.panelsApart(), "the card covers nothing");
        p[1].click(b.buttonPoint(178));
        p[1].check(both(150, [&] { return a.sim().shipStage(0) == ShipReady && b.sim().shipStage(1) == ShipReady; }), "both give their share, and the ship is ready for both");
        both(1, [] { return false; }); b.render(first.r, false); p[1].check(b.chapterCard() == "The ship is ready" && a.chapterCard() == b.chapterCard() && a.sim().colony(0).sent == 2 && a.sim().colony(1).sent == 2, "two of the four are Bob's");
        p[1].shot("49c_ready_for_both"); p[1].check(same, "still equal, step by step");
        // Bob gives the word. Both see it, each flies alone, and Mars goes on meanwhile
        for (int i = 0; i < 6 && b.selectedBuilding() != site->id; i++) { b.camera().lookAt(toMetres(at2), 130, 0.55f); both(0.2f, [] { return false; }); if (const glm::vec2 q = b.buttonPoint(151); q.x > 0) p[1].click(q); p[1].click(b.screenPoint(b.sitePoint(at2) + glm::vec3(5, 1, 5))); b.render(first.r, false); }
        p[1].check(b.buttonPoint(179).x > 0, "Bob may launch it"); p[1].click(b.buttonPoint(179));
        p[1].check(both(5, [&] { return a.leaving() && b.leaving(); }) && a.sim().shipGone(0) && b.sim().shipGone(0), "and the launch begins for both");
        const u32 then = a.sim().tick(); b.autoFly = true; a.render(first.r, false); p[0].click(a.buttonPoint(150)); a.render(first.r, false);
        p[0].check(a.leaving() && a.voyagePart() == 0 && b.voyagePart() == 1, "Ann skips the flight, Bob flies it");
        both(9, [] { return false; }); b.render(first.r, false); p[1].shot("49d_each_flies_alone");
        p[0].click(a.buttonPoint(150)); p[0].check(!a.leaving() && b.leaving() && a.sim().tick() > then + 120 && b.sim().tick() > then + 120, "Mars goes on for both meanwhile");
        both(70, [&] { return b.voyagePart() == 0; }); b.render(first.r, false); p[1].click(b.buttonPoint(150)); both(2, [] { return false; });
        p[1].check(!b.leaving() && b.screen() == S::None && same && a.sim().colony(1).ship == ShipAway, "and both cities are together again, still equal"); b.autoFly = false;
    }
    std::printf("          compared %d times before and %d times after 100%%\n", before, after);
    g[1].reset();
    bool over = false;
    for (int i = 0; i < 900 && !over; i++) { a.update(1.f / 60); SDL_Delay(1); over = a.sim().computer(1); }
    p[0].check(over && a.sim().breathable(), "when Bob leaves the computer runs his city");
    first.checks += p[0].checks + p[1].checks; first.failures += p[0].failures + p[1].failures;
}

// Two games on this computer play one match, through the same network code as two computers.
void sharedPart(Player& first, const std::string& data, u64 seed, uint32_t w, uint32_t h, float density) {
    std::printf("Shared match\n");
    using S = Game::Screen;
    const glm::vec2 view(float(w) / density, float(h) / density);
    const auto make = [&] { auto g = std::make_unique<Game>(data, seed, 0, Game::Mode::Match, [](GameData& d) { d.sky.firstStorm = 60 * 20; d.sky.warning = 40 * 20; }, Game::Setup{1, 1, false, false, true, seed}); g->resize(w, h, density); g->edgePan = false; g->showHelp = false; g->start(first.r); g->netHere = true; g->settings.name = "Ann"; return g; };
    auto ga = make(), gb = make();
    Game &a = *ga, &b = *gb;
    const std::string folder = first.dir + "/saved_shared";
    std::filesystem::remove_all(folder);
    b.useHome(folder); b.edgePan = false; b.settings.name = "Ann";
    Player pa{&a, first.r, first.dir}, pb{&b, first.r, first.dir};
    const auto both = [&](float seconds, const std::function<bool()>& done) { for (int i = 0; i < int(seconds * 60); i++) { a.update(1.f / 60); b.update(1.f / 60); if (done()) return true; SDL_Delay(1); } return done(); };
    const auto never = [] { return false; };
    a.host(0, true); a.render(first.r, false);
    pa.check(a.screen() == S::Lobby && a.net(), "a game is opened to others");
    pb.frames(2); pb.click(b.buttonPoint(503)); pb.frames(2);
    pb.click(b.buttonPoint(512));
    pb.check(b.typing() == 1, "a click on the name field starts typing");
    for (int i = 0; i < 3; i++) pb.tap(SDL_SCANCODE_BACKSPACE);
    const auto type = [&](const char* t) { SDL_Event e{}; e.type = SDL_EVENT_TEXT_INPUT; e.text.text = t; b.handle(e); };
    type("Bo\xc3\xa9"); type("b"); pb.tap(SDL_SCANCODE_TAB); type("127.0.0.1:"); type(std::to_string(a.port()).c_str()); pb.frames(2);
    pb.check(b.settings.name == "Bob" && b.typing() == 2 && b.screen() == S::Shared, "name and address are typed; keys do nothing else meanwhile");
    pb.shot("40_play_with_others");
    pb.tap(SDL_SCANCODE_RETURN);
    pb.check(both(10, [&] { return b.screen() == S::Lobby && a.net()->people().size() == 2; }) && a.net()->people()[1] == "Bob", "Bob joins");
    a.render(first.r, false); pa.click(a.buttonPoint(541)); a.render(first.r, false); pa.click(a.buttonPoint(122)); a.render(first.r, false); pa.click(a.buttonPoint(137));
    pb.check(both(5, [&] { return b.net()->setup().seed == seed + 1 && b.net()->setup().computers == 1 && b.net()->setup().level == 2; }), "Bob sees what the host chooses");
    pa.shot("41_lobby_host"); pb.shot("42_lobby_guest");
    pb.check(b.buttonPoint(541).x < 0 && b.buttonPoint(514).x < 0, "but cannot change it");
    pa.click(a.buttonPoint(514));
    pb.check(both(30, [&] { return a.playing() && b.playing() && b.sim().tick() > 40; }) && b.me() == 1 && a.sim().players() == 3 && b.sim().computer(2) && !b.sim().computer(1), "the match starts on both, with a computer as the third");
    if (!b.playing() || !b.net()) return;
    const auto landerOf = [&](u8 who) { for (const Building& o : b.sim().buildings()) if (o.owner == who && o.type == 0) return o; return Building{}; };
    pb.check(a.sim().team() && b.sim().team() && b.sim().visible(1, landerOf(0).pos) && a.sim().visible(0, landerOf(1).pos), "they are one team: each sees what the other sees");
    b.guideOn = true; b.camera().lookAt(toMetres(landerOf(0).pos), 70, 0.55f); pb.frames(12);
    pb.click(b.screenPoint(b.sitePoint(landerOf(0).pos) + glm::vec3(0, 2, 0))); pb.frames(3);
    pb.check(b.selectedBuilding() == landerOf(0).id && b.panelsApart() && b.buttonPoint(100).x < 0, "Bob can look at Ann's lander, but not take it down");
    pb.shot("42b_team");
    // One press, one rover: Bob sends Ann metals, and both computers see it
    const auto hauling = [](const Game& g) { int n = 0; for (const Unit& u : g.sim().units()) n += u.owner == 1 && u.work.job == Job::Haul; return n; };
    pb.click(b.buttonPoint(Game::Send0 + 2)); pb.click(b.buttonPoint(Game::Send0 + 2));
    pb.check(both(5, [&] { return hauling(a) == 2 && hauling(b) == 2; }), "two presses send two rovers to Ann with metals");
    pb.frames(2); pb.shot("42c_send");
    pb.tap(SDL_SCANCODE_ESCAPE); b.guideOn = false;
    b.camera().lookAt(toMetres(landerOf(1).pos), 62, 0.55f); pb.frames(3);
    // Bob plays with the mouse
    const Vec2i home = [&] { for (const Building& o : b.sim().buildings()) if (o.owner == 1 && o.type == 0) return o.pos; return Vec2i{}; }();
    pb.check(glm::length(b.camera().focus - toMetres(home)) < 40 && b.roversShown() == 18, "Bob looks at his own colony, and knows where everybody's rovers are");
    pb.frames(2); pb.tap(SDL_SCANCODE_A, SDL_KMOD_LCTRL);
    pb.check(b.selection().ids().size() == 6 && b.sim().find(b.selection().ids()[0])->owner == 1, "and commands his own rovers");
    const Deposit* near = nullptr;
    for (const Deposit& d : b.sim().deposits()) if (d.kind == Metals && (!near || dist2(d.pos, home) < dist2(near->pos, home))) near = &d;
    b.camera().lookAt(toMetres(near->pos), 60, 0.55f); pb.frames(12);
    pb.click(b.screenPoint(b.sitePoint(near->pos)), SDL_BUTTON_RIGHT);
    const auto digging = [&](const Game& g) { int n = 0; for (const Unit& u : g.sim().units()) n += u.owner == 1 && u.work.job == Job::Gather; return n; };
    pb.check(both(5, [&] { return digging(a) == 6 && digging(b) == 6; }), "his order reaches both computers");
    pb.tap(SDL_SCANCODE_ESCAPE);
    bool told = false;
    both(40, [&] { told = told || b.told("dust storm"); return false; });
    pb.check(told, "a guest is warned of a storm as well");
    b.render(first.r, false); pb.shot("43_shared_match");
    std::map<u32, u64> ha; bool same = true; int compared = 0; // both at the same step
    for (int i = 0; i < 600; i++) { a.update(1.f / 60); ha[a.sim().tick()] = a.sim().hash(); b.update(1.f / 60); SDL_Delay(1); if (const auto it = ha.find(b.sim().tick()); it != ha.end()) { compared++; same = same && it->second == b.sim().hash(); } }
    pb.check(same && compared > 100, "both games are equal, step by step");
    a.render(first.r, false); pa.tap(SDL_SCANCODE_F10); a.render(first.r, false);
    const u32 t = a.sim().tick();
    both(3, never);
    pa.check(a.screen() == S::Pause && a.sim().tick() > t + 40 && b.sim().tick() > t + 40, "a menu on one computer does not stop the others");
    pa.shot("44_menu_shared");
    pa.click(a.buttonPoint(506));
    for (int i = 0; i < 400; i++) { a.update(1.f / 60); SDL_Delay(1); } // Bob's computer is busy
    a.render(first.r, false);
    pa.shot("45_waiting");
    const u32 stop = a.sim().tick();
    for (int i = 0; i < 100; i++) { a.update(1.f / 60); SDL_Delay(1); }
    pa.check(a.sim().tick() == stop && a.net(), "when one computer hangs the others wait for it");
    pa.check(both(20, [&] { return a.sim().tick() > stop + 60 && a.sim().tick() < b.sim().tick() + 12; }), "and go on together afterwards");
    b.render(first.r, false); pb.tap(SDL_SCANCODE_F5);
    const u32 kept = b.sim().tick();
    {
        auto alone = make();
        alone->useHome(folder); alone->edgePan = false;
        Player p{alone.get(), first.r, first.dir};
        const auto saves = listSaves(folder + "/saves");
        p.check(saves.size() == 1 && alone->loadGame(saves[0].file) && alone->sim().tick() == saves[0].tick && saves[0].tick + 3 > kept && alone->me() == 1 && !alone->net(), "Bob's copy of the shared match loads with his own colony");
        p.wait(5, never);
        p.check(alone->sim().tick() > kept + 60 && alone->sim().computer(0) && !alone->sim().computer(1), "and goes on with a computer in Ann's place");
        pb.checks += p.checks; pb.failures += p.failures;
        // Another evening: Bob opens the saved game, and Ann gets her settlement back
        auto bobs = make(), anns = make();
        Game &x = *bobs, &y = *anns;
        x.useHome(folder); x.edgePan = false; x.settings.name = "Bob"; y.settings.name = "Ann";
        Player px{&x, first.r, first.dir}, py{&y, first.r, first.dir};
        const auto two = [&](float seconds, const std::function<bool()>& done) { for (int i = 0; i < int(seconds * 60); i++) { x.update(1.f / 60); y.update(1.f / 60); if (done()) return true; SDL_Delay(1); } return done(); };
        px.frames(2); px.click(x.buttonPoint(503)); px.frames(2); px.shot("47a_shared_menu"); px.click(x.buttonPoint(Game::KeptShared)); px.frames(2);
        px.check(x.screen() == S::Load && x.buttonPoint(550).x > 0, "Play with others lists the shared games to go on with");
        px.shot("47b_continue_list");
        px.check(x.hostSaved(saves[0].file, 0, true) && x.screen() == S::Lobby && x.net() && x.net()->me() == 1, "Bob opens one; he has his own settlement");
        px.frames(2); px.shot("47c_lobby_alone");
        y.join("127.0.0.1:" + std::to_string(x.port()));
        px.check(two(10, [&] { return y.screen() == S::Lobby && x.net()->people().size() == 2; }) && y.net()->me() == 0, "Ann joins and is given hers");
        py.frames(2); py.click(y.buttonPoint(Game::Seat0 + 2)); two(5, [&] { return y.net()->me() == 2; }); const bool other = y.net()->me() == 2;
        py.frames(2); py.click(y.buttonPoint(Game::Seat0)); px.check(two(5, [&] { return y.net()->me() == 0; }) && other, "she can take a free one with a click, and go back");
        px.frames(2); px.shot("47d_lobby_both"); px.click(x.buttonPoint(514));
        px.check(two(30, [&] { return x.playing() && y.playing() && x.sim().tick() > saves[0].tick + 130 && y.sim().tick() > saves[0].tick + 130; }), "the game goes on from where it was");
        px.check(x.net() && y.net() && x.me() == 1 && y.me() == 0 && !x.sim().computer(0) && !x.sim().computer(1) && x.sim().computer(2), "both people play their own settlements, the computer the third");
        std::map<u32, u64> hx; bool equal = true; int looked = 0;
        for (int i = 0; i < 300; i++) { x.update(1.f / 60); hx[x.sim().tick()] = x.sim().hash(); y.update(1.f / 60); SDL_Delay(1); if (const auto it = hx.find(y.sim().tick()); it != hx.end()) { looked++; equal = equal && it->second == y.sim().hash(); } }
        px.check(equal && looked > 50, "and both games are equal, step by step");
        py.frames(2); py.shot("47e_going_on");
        pb.checks += px.checks + py.checks; pb.failures += px.failures + py.failures;
    }
    if (seed % 2) { // Bob leaves, or the host does
        gb.reset();
        bool over = false;
        for (int i = 0; i < 900 && !over; i++) { a.update(1.f / 60); SDL_Delay(1); over = a.sim().computer(1); }
        pa.check(over && a.net(), "when Bob leaves the computer runs his colony");
        a.render(first.r, false); pa.shot("46_guest_left");
        const u32 now = a.sim().tick(); pa.wait(5, never); pa.check(a.sim().tick() > now + 60, "and the match goes on");
    } else {
        ga.reset();
        bool over = false;
        for (int i = 0; i < 900 && !over; i++) { b.update(1.f / 60); SDL_Delay(1); over = !b.net(); }
        pb.wait(2, never);
        pb.check(over && b.playing() && b.sim().computer(0) && !b.sim().computer(1), "when the host leaves, Bob plays on alone");
        b.render(first.r, false); pb.shot("46_host_left");
        const u32 now = b.sim().tick(); pb.wait(5, never); pb.check(b.sim().tick() > now + 60, "and the match goes on");
    }
    first.checks += pa.checks + pb.checks; first.failures += pa.failures + pb.failures;
    // Four people
    std::vector<std::unique_ptr<Game>> four;
    for (int i = 0; i < 4; i++) { four.push_back(make()); four.back()->settings.name = std::string("P") + char('1' + i); }
    four[0]->host(0, true);
    const auto all = [&](float seconds, const std::function<bool()>& done) { for (int i = 0; i < int(seconds * 60); i++) { for (auto& g : four) g->update(1.f / 60); if (done()) return true; SDL_Delay(1); } return done(); };
    for (int i = 1; i < 4; i++) { four[size_t(i)]->join("127.0.0.1:" + std::to_string(four[0]->port())); all(5, [&] { return four[0]->net() && int(four[0]->net()->people().size()) == i + 1; }); }
    four[0]->startShared();
    std::set<u8> mine;
    first.check(all(20, [&] { for (auto& g : four) if (!g->playing() || g->sim().tick() < 210) return false; return true; }) && four[0]->sim().players() == 4, "four people play one match");
    bool together = true;
    for (auto& g : four) { mine.insert(g->me()); together = together && g->net() && !g->sim().computer(g->me()); } // computed states are compared every 100 steps
    first.check(mine.size() == 4 && together, "each with an own colony, and all still equal");
    four[3]->render(first.r, false);
    Player last{four[3].get(), first.r, first.dir}; last.frames(3); last.shot("47_four_people");
}
} // namespace

int runPlaytest(Renderer& r, u64 seed, const std::string& dir, const std::string& assets, const std::string& data, uint32_t w, uint32_t h, bool wayOnly) {
    Game g(data, seed, 0);
    r.init(nullptr, false, assets, g.ground());
    const float density = 2; // like a Retina screen, so points and pixels differ
    g.resize(w, h, density);
    g.edgePan = false;
    g.start(r);
    Player p{&g, r, dir};
    if (wayOnly) {
        Player::ears().load(assets + "/sounds");
        voyagePart(p, data, seed, w, h, density);
        landingPart(p, data, seed, w, h, density);
        std::printf("From Earth to Mars: %d checks, %d failed\n", p.checks, p.failures);
        r.shutdown();
        return p.failures ? 1 : 0;
    }
    if (seed == 778) { // --seed 778: only the space age
        Player::ears().load(assets + "/sounds");
        launchPart(p, data, 1, w, h, density); sharedCity(p, data, 1, w, h, density);
        std::printf("Space age: %d checks, %d failed\n", p.checks, p.failures);
        r.shutdown();
        return p.failures ? 1 : 0;
    }
    if (seed == 779) { // --seed 779: only placing and practice
        Player::ears().load(assets + "/sounds");
        placingPart(p, data, 1, w, h, density);
        std::printf("Placing: %d checks, %d failed\n", p.checks, p.failures);
        r.shutdown();
        return p.failures ? 1 : 0;
    }
    if (seed == 783) { // --seed 783: only the regions
        Player::ears().load(assets + "/sounds");
        regionPart(p, data, 1, w, h, density);
        std::printf("Regions: %d checks, %d failed\n", p.checks, p.failures);
        r.shutdown();
        return p.failures ? 1 : 0;
    }
    if (seed == 782) { // --seed 782: only the settler ship
        Player::ears().load(assets + "/sounds");
        crowdPart(p, data, 1, w, h, density);
        std::printf("Settler ship: %d checks, %d failed\n", p.checks, p.failures);
        r.shutdown();
        return p.failures ? 1 : 0;
    }
    if (seed == 781) { // --seed 781: only the forks
        Player::ears().load(assets + "/sounds");
        forkPart(p, data, 1, w, h, density);
        std::printf("Two ways: %d checks, %d failed\n", p.checks, p.failures);
        r.shutdown();
        return p.failures ? 1 : 0;
    }
    if (seed == 780) { // --seed 780: only the supply ship
        Player::ears().load(assets + "/sounds");
        windowPart(p, data, 1, w, h, density);
        std::printf("Supply ship: %d checks, %d failed\n", p.checks, p.failures);
        r.shutdown();
        return p.failures ? 1 : 0;
    }
    if (seed == 777) { // --seed 777: only the interface
        Player::ears().load(assets + "/sounds");
        spacePart(p, data, 1);
        std::printf("Interface: %d checks, %d failed\n", p.checks, p.failures);
        r.shutdown();
        return p.failures ? 1 : 0;
    }
    const glm::vec2 view(float(w) / density, float(h) / density), mid = view * 0.5f;
    std::printf("Playtest, map %llu, %zu rovers\n", static_cast<unsigned long long>(seed), g.sim().units().size());
    p.frames(30);
    p.shot("01_start");
    p.click({view.x - 60, 60}); // on the help panel, over nothing selectable
    p.check(g.selection().ids().empty() && g.commandsSent == 0, "clicks on a panel do not reach the map");
    p.tap(SDL_SCANCODE_H);
    p.check(!g.showHelp, "H hides the controls list");
    p.frames(2);

    p.click(p.at(2));
    p.check(g.selection().ids() == std::vector<UnitId>{2}, "clicking a rover selects it");
    p.click({view.x * 0.03f, view.y * 0.55f});
    p.check(g.selection().ids().empty(), "clicking empty ground clears the selection");
    p.drag({40, 70}, {view.x - 40, view.y - 40}, "02_drag_box");
    const size_t all = g.sim().units().size();
    p.check(g.selection().ids().size() == all, "dragging a box selects every rover in it");
    p.tap(SDL_SCANCODE_1, SDL_KMOD_LCTRL);

    const auto clear = [&](glm::vec2 q) { for (const Deposit& d : g.sim().deposits()) if (glm::length(toMetres(d.pos) - q) < 25) return false; return glm::length(toMetres(g.sim().buildings()[0].pos) - q) > 25; };
    // Choose a visible, drivable spot about 45 m away and right-click it.
    glm::vec3 goal(0); bool found = false;
    const glm::vec2 st = toMetres(g.sim().terrain().start());
    for (float a = 0; a < 6.28f && !found; a += 0.2f) {
        const glm::vec2 q = st + 45.f * glm::vec2(std::cos(a), std::sin(a));
        const glm::vec3 c(q.x, g.ground().height(q.x, q.y), q.y);
        const glm::vec2 s = g.screenPoint(c);
        if (g.sim().terrain().passableAt(toSim(q)) && clear(q) && s.x > 60 && s.y > 80 && s.x < view.x - 60 && s.y < view.y - 170) { goal = c; found = true; }
    }
    p.check(found, "there is open ground in view to drive to");
    p.click(g.screenPoint(goal), SDL_BUTTON_RIGHT);
    p.frames(110);
    p.shot("03_driving");
    int moving = 0;
    for (const Unit& u : g.sim().units()) moving += u.state == UnitState::Moving;
    p.check(moving == int(all), "right-click sets them all driving");
    p.check(p.wait(30, [&] { return p.parked(); }), "they arrive and park");
    float worst = 0;
    for (const Unit& u : g.sim().units()) worst = std::max(worst, glm::length(toMetres(u.pos) - glm::vec2(goal.x, goal.z)));
    p.check(worst < 16, "every rover is within 16 m of the clicked spot (furthest " + std::to_string(int(worst)) + " m)");

    p.tap(SDL_SCANCODE_ESCAPE);
    p.check(g.selection().ids().empty(), "Escape clears the selection");
    p.tap(SDL_SCANCODE_1);
    p.check(g.selection().ids().size() == all, "pressing 1 brings the saved group back");
    p.tap(SDL_SCANCODE_1);
    p.frames(60);
    p.check(glm::length(g.camera().focus - glm::vec2(goal.x, goal.z)) < 16, "pressing 1 twice moves the camera to the group");

    const glm::vec2 f0 = g.camera().focus; const float d0 = g.camera().dist, y0 = g.camera().yaw;
    p.key(SDL_SCANCODE_W, true); p.frames(40); p.key(SDL_SCANCODE_W, false); p.frames(20);
    p.check(glm::length(g.camera().focus - f0) > 15, "W pans the camera");
    p.key(SDL_SCANCODE_E, true); p.frames(40); p.key(SDL_SCANCODE_E, false); p.frames(20);
    p.check(std::abs(g.camera().yaw - y0) > 0.6f, "E turns the camera");
    p.move(mid); for (int i = 0; i < 6; i++) { p.wheel(1); p.frames(4); } p.frames(20);
    p.check(g.camera().dist < d0 * 0.55f, "scrolling zooms in");
    g.edgePan = true;
    const glm::vec2 f1 = g.camera().focus; p.move({view.x - 1, mid.y}); p.frames(40); p.move(mid); g.edgePan = false;
    p.check(glm::length(g.camera().focus - f1) > 4, "pushing the screen edge pans the camera");

    // A long drive across the map, ordered from the overview.
    p.tap(SDL_SCANCODE_1); p.tap(SDL_SCANCODE_SPACE); p.frames(60);
    p.move(mid); for (int i = 0; i < 24; i++) { p.wheel(-1); p.frames(2); } p.frames(40);
    p.shot("04_overview");
    const glm::vec2 clickAt(view.x * 0.70f, view.y * 0.42f);
    glm::vec3 far;
    const bool hit = g.camera().pickGround(clickAt * density, g.ground(), far);
    p.check(hit, "the overview click lands on the ground");
    std::vector<glm::vec2> before; for (const Unit& u : g.sim().units()) before.push_back(toMetres(u.pos));
    p.click(clickAt, SDL_BUTTON_RIGHT);
    p.frames(240);
    p.tap(SDL_SCANCODE_X); p.frames(10);
    p.check(p.parked(), "X stops them");
    p.click(clickAt, SDL_BUTTON_RIGHT);
    bool blocked = false;
    p.frames(12); // let the order take effect before asking whether they have parked
    p.check(p.wait(150, [&] { for (const Unit& u : g.sim().units()) blocked |= !g.sim().terrain().passableAt(u.pos); return p.parked(); }), "the long drive ends with everyone parked");
    p.check(!blocked, "nobody drove onto a cliff or boulder");
    int travelled = 0; for (size_t i = 0; i < before.size(); i++) travelled += glm::length(toMetres(g.sim().units()[i].pos) - before[i]) > 40;
    p.check(travelled == int(all), "everyone travelled more than 40 m");
    p.frames(20);
    p.shot("05_after_long_drive");

    // The window changes size and the 3D resolution drops while playing.
    g.resize(w * 3 / 4, h * 2 / 3, density);
    r.renderScale = 0.6f;
    p.tap(SDL_SCANCODE_ESCAPE);
    p.frames(30);
    p.click(p.at(3));
    p.check(g.selection().ids() == std::vector<UnitId>{3}, "clicking still works after the window and 3D resolution change");
    p.shot("06_resized");
    g.resize(w, h, density);
    r.renderScale = 1;
    p.frames(30);
    p.click(p.at(4));
    p.check(g.selection().ids() == std::vector<UnitId>{4}, "and after changing back");
    Player::ears().load(assets + "/sounds");
    colonyPart(p, data, seed, w, h, density);
    skyPart(p, data, seed, w, h, density); dronePart(p, data, seed, w, h, density);
    marsPart(p, data, seed, w, h, density);
    gardenPart(p, data, seed, w, h, density);
    cityPart(p, data, seed, w, h, density);
    cityWorks(p, data, seed, w, h, density);
    cityAge(p, data, seed, w, h, density);
    cityWeather(p, data, seed, w, h, density);
    launchPart(p, data, seed, w, h, density);
    marinaPart(p, data, seed, w, h, density);
    airportPart(p, data, seed, w, h, density);
    needsPart(p, data, seed, w, h, density);
    livingPart(p, data, seed, w, h, density);
    waterPart(p, data, seed, w, h, density);
    matchPart(p, data, seed, w, h, density);
    menuPart(p, data, seed, w, h, density);
    placingPart(p, data, 1, w, h, density);
    windowPart(p, data, 1, w, h, density);
    crowdPart(p, data, 1, w, h, density);
    regionPart(p, data, 1, w, h, density);
    forkPart(p, data, 1, w, h, density);
    voyagePart(p, data, seed, w, h, density);
    landingPart(p, data, seed, w, h, density);
    sharedPart(p, data, seed, w, h, density);
    spacePart(p, data, seed);
    sharedGarden(p, data, seed, w, h, density);
    sharedCity(p, data, seed, w, h, density);
    { const Mixer& m = Player::ears().mixer(); std::printf("Heard:"); for (size_t i = 0; i < size_t(Sound::Engine); i++) std::printf(" %s %zu", Mixer::name(Sound(i)), m.played[i]); std::printf("; loudest sample %.2f\n", double(Player::ears().peak)); }
    p.check(Player::ears().peak > 0.2f && Player::ears().peak < 1, "the sound is neither faint nor cut off");
    std::printf("Playtest: %d checks, %d failed, %zu commands sent, final state %016llx\n", p.checks, p.failures, g.commandsSent, static_cast<unsigned long long>(g.sim().hash()));
    r.shutdown();
    return p.failures ? 1 : 0;
}
} // namespace rf

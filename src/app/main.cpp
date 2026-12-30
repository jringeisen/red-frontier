#include "app/game.h"
#include "app/power.h"
#include "app/testworld.h"
#include "client/autoscale.h"
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
using namespace rf;
namespace rf { int makeIcons(Renderer& r, const std::string& assets, const std::string& file); } // icons.cpp

static std::string findDir(const char* name) { // next to the program (inside the app: its Resources), else the source folder
    const char* base = SDL_GetBasePath();
    const std::string near = std::string(base ? base : "") + name;
    const std::string source = RF_SOURCE_DIR; // empty in the app for players
    return source.empty() || std::filesystem::exists(near) ? near : source + "/" + name;
}
using Clock = std::chrono::steady_clock;
static double msSince(Clock::time_point a) { return std::chrono::duration<double, std::milli>(Clock::now() - a).count(); }

struct Options {
    std::string film; glm::vec4 move{0, 0, 1, 0}; int fast = 1;
    u64 seed = 1; int units = 0; uint32_t w = 0, h = 0; std::string playtest, shot, icons; bool bench = false, low = false, debug = false, hud = true;
    float cx = -1, cz = -1, dist = 0, yaw = 0.55f; float run = 0, seconds = 0; int part = -1; bool mute = false, host = false; std::string load, join, home; bool noVsync = false, windowTest = false, storm = false, crews = false; float time = -1, meteor = -99; int base = 0; float scale = 0; /* 0: automatic */ int rivals = -1, level = -1, region = 0, grow = 0, green = 0; float rain = 0;
};
static void usage() {
    std::puts("red_frontier [--seed N] [--units N]\n"
              "  --rivals 0..3 --difficulty easy|normal|hard   start at once instead of asking\n"
              "  --region 0..3       with it: Open plains, Dust Belt, Ice Cap, Crater Field\n"
              "  --grow MIN          with --rivals and --shot or --bench: the computer plays that long first, for you too\n"
              "  --playtest DIR      play automatically, save pictures in DIR\n"
              "  --bench             measure speed (add --units 500 --size 3456x2234)\n"
              "  --shot FILE.png     draw one picture and quit; with --cam X,Z,DISTANCE,TURN --run SECONDS --no-hud\n"
              "  --film FILE         with --run SECONDS: raw RGBA frames, 60 a second, and FILE.f32 with the sound (stereo, 32 kHz);\n"
              "                      --move X,Z,FACTOR,TURN moves the view meanwhile, --fast N lets the game run faster\n"
              "  --icons FILE.png    make the menu pictures of the buildings anew from their models\n"
              "  --base N            a ready-made base of N buildings, to look around in (also for --shot and --bench)\n"
              "  --crews             with --bench --base: everyone is out gathering\n"
              "  --time T --storm    light for --shot and --bench: 0 sunrise, 1 sunset, 2 the next sunrise\n"
              "  --green 0..1000 --rain 0..1   with --base, --shot or --bench: a made-up living Mars; at 1000 the base turns into a city\n"
              "  --meteor S          with --shot: S seconds after the next meteor has struck (below 0: before)\n"
              "  --story, --launch, --trip, --landing   begin there; with --seconds or --bench the computer flies\n"
              "  --load FILE --launch   (or --story) the ship to Titan leaves at once, or its closing pictures\n"
              "  --mute              start with the sound off (M turns it on)\n"
              "  --load FILE         go on with a saved game\n"
              "  --host  --join ADDRESS   open or join a shared game at once\n"
              "  --home DIR          keep saved games and settings there\n"
              "  --size WxH  --gpu-debug\n"
              "  --low               simpler graphics, for --shot, --bench and speed runs (players choose it in the settings)\n"
              "  --scale 0.5..1      fix the 3D resolution (normally chosen automatically to hold 60 frames/s)\n"
              "  --seconds N         close the window after N seconds and print its frame rate (--no-vsync for no cap)\n"
              "  --window-test       resize, go full screen and back, change the 3D resolution, then quit");
}

// Everyone drives, so nothing is idle while we measure.
static void crowdDrive(Game& g, glm::vec2 to) { Command c; for (const Unit& u : g.sim().units()) c.units.push_back(u.id); c.target = toSim(to); g.issue(c); }

static void makeGreen(Renderer& r, Game& g, const Options& o, bool city = true) {
    if (o.green <= 0 && o.rain <= 0) return;
    g.ownLiving = false;
    if (o.green >= 1000 && city) g.showCity();
    std::vector<glm::vec4> built;
    const auto keep = [&](Vec2i at, glm::vec2 half) { const glm::vec2 c = toMetres(at); built.push_back({c - half, c + half}); };
    for (const Building& b : g.sim().buildings()) keep(b.pos, halfOf(g.sim().typeOf(b), b.turn) + 1.5f);
    for (const Deposit& d : g.sim().deposits()) keep(d.pos, glm::vec2(5));
    greenWorld(r, g.sim().terrain(), g.sim().waterPlan(), o.green, o.rain, std::move(built));
}

// Everyone digs at the four deposits nearest to the lander. Returns the place in the middle of them.
static glm::vec2 crowdGather(Game& g, bool order) {
    std::vector<const Deposit*> near;
    const glm::vec2 home = toMetres(g.sim().buildings()[0].pos);
    for (const Deposit& d : g.sim().deposits()) near.push_back(&d);
    std::sort(near.begin(), near.end(), [&](auto* a, auto* b) { return glm::length(toMetres(a->pos) - home) < glm::length(toMetres(b->pos) - home); });
    near.resize(std::min<size_t>(near.size(), 4));
    if (order) for (size_t k = 0; k < near.size(); k++) {
        Command c; c.type = CommandType::Gather; c.object = near[k]->id;
        for (size_t i = k; i < g.sim().units().size(); i += near.size()) c.units.push_back(g.sim().units()[i].id);
        g.issue(c);
    }
    return toMetres(near[0]->pos);
}

static glm::vec2 openSpot(const Game& g, float away) { // drivable place roughly this far from the start
    const Terrain& t = g.sim().terrain();
    const glm::vec2 s = toMetres(t.start());
    const Vec2i sc = Terrain::cellOf(t.start());
    const i32 region = t.region(Terrain::cellIndex(sc.x, sc.y));
    glm::vec2 best = s; int bestScore = -1;
    for (float a = 0; a < 6.28f; a += 0.1f) {
        const glm::vec2 q = s + away * glm::vec2(std::cos(a), std::sin(a));
        if (q.x < 40 || q.y < 40 || q.x > 984 || q.y > 984) continue;
        int score = 0;
        for (int i = -5; i <= 5; i++) for (int k = -5; k <= 5; k++) { const Vec2i c = Terrain::cellOf(toSim(q + glm::vec2(i, k) * 9.f)); score += t.region(Terrain::cellIndex(c.x, c.y)) == region; }
        if (score > bestScore) { bestScore = score; best = q; }
    }
    return best;
}

// A whole match with every colony grown, as in real play.
static int benchMatch(Renderer& r, const Options& o) {
    const uint32_t w = o.w ? o.w : 3456, h = o.h ? o.h : 2234;
    Game g(findDir("data"), o.seed, 0, Game::Mode::Match, [](GameData& d) { d.match.people = 1000; }, {std::max(0, o.rivals), o.level < 0 ? 1 : o.level, false, true});
    if (o.time >= 0 || o.storm) g.setSky(o.time >= 0 ? o.time : 0.6f, o.storm);
    r.init(nullptr, false, findDir("assets"), g.ground());
    g.resize(w, h, 2); g.settings.low = o.low;
    g.edgePan = false; g.showHelp = false;
    g.start(r);
    g.skip(o.grow * 60);
    makeGreen(r, g, o);
    std::printf("Speed test: a match of %zu colonies after %d min, %zu rovers, %zu buildings, %ux%u\n", g.sim().players(), o.grow, g.sim().units().size(), g.sim().buildings().size(), w, h);
    for (const float dist : {25.f, 90.f, 160.f, 340.f}) {
        g.camera().lookAt(toMetres(g.sim().buildings()[0].pos), dist, 0.55f);
        for (int i = 0; i < 40; i++) { g.update(1.f / 60); g.render(r, false); }
        std::vector<double> t; double worst = 0, sum = 0;
        const auto began = Clock::now();
        while (t.size() < 300 && msSince(began) < 9000) {
            const auto a = Clock::now();
            const u32 tick = g.sim().tick();
            g.update(1.f / 60);
            if (g.sim().tick() != tick) worst = std::max(worst, double(g.simMs));
            g.render(r, false);
            SDL_WaitForGPUIdle(r.gpu.dev);
            t.push_back(msSince(a)); sum += t.back();
        }
        std::sort(t.begin(), t.end());
        std::printf("  from %3.0f m: %6.2f ms a frame, slowest 1%% %6.2f ms, slowest step %.1f ms, %.2f M triangles\n", double(dist), sum / double(t.size()), t[t.size() * 99 / 100], worst, r.stats().triangles / 1e6);
    }
    r.shutdown();
    return 0;
}

// One part of the way to Mars, flown by the computer.
static int benchFlight(Renderer& r, const Options& o) {
    const uint32_t w = o.w ? o.w : 3456, h = o.h ? o.h : 2234;
    Game g(findDir("data"), o.seed, 0, Game::Mode::Match, {}, {1, 1, false, false, true});
    r.init(nullptr, false, findDir("assets"), g.ground());
    g.resize(w, h, 2); g.settings.low = o.low; g.edgePan = false; g.start(r); g.autoFly = true;
    if (!o.load.empty()) { if (!g.loadGame(o.load)) { std::fprintf(stderr, "%s\n", g.note().c_str()); return 1; } g.leaveNow(o.part); } else g.flyNow(o.part);
    std::vector<double> t; double sum = 0; std::vector<std::pair<double, int>> pages;
    while (g.voyagePart() == o.part) {
        const auto a = Clock::now(); const size_t page = size_t(std::max(0, g.voyagePage()));
        for (int i = 0; i < 4; i++) g.update(1.f / 60); // every fourth frame is enough
        g.render(r, false); SDL_WaitForGPUIdle(r.gpu.dev);
        t.push_back(msSince(a)); sum += t.back();
        if (pages.size() <= page) pages.resize(page + 1);
        pages[page].first += t.back(); pages[page].second++;
    }
    std::sort(t.begin(), t.end());
    if (pages.size() > 1) for (const auto& [ms, n] : pages) std::printf("  a scene: %.2f ms\n", ms / std::max(1, n));
    static const char* const names[] = {"the story", "the launch", "the trip", "the landing"};
    std::printf("Speed test: %s, %ux%u, %zu frames: %.2f ms a frame, slowest 1%% %.2f ms\n", names[o.part], w, h, t.size(), sum / double(t.size()), t[t.size() * 99 / 100]);
    r.shutdown();
    return 0;
}

// Scenes for a video: every frame is drawn, however long it takes.
static int film(Renderer& r, const Options& o) {
    const uint32_t w = o.w ? o.w : 1920, h = o.h ? o.h : 1080;
    Game g(findDir("data"), o.seed, o.units, o.base ? Game::Mode::Sandbox : Game::Mode::Match, {}, {std::max(0, o.rivals), 1, false, o.grow > 0, o.part >= 0 && o.load.empty()});
    r.init(nullptr, false, findDir("assets"), g.ground());
    Audio audio; audio.load(findDir("assets") + "/sounds");
    g.audio = &audio; g.setVolume(2);
    g.resize(w, h, std::max(1.f, float(h) / 675)); g.edgePan = false; g.showHelp = false; r.showUi = o.hud;
    g.start(r);
    if (!o.load.empty() && !g.loadGame(o.load)) { std::fprintf(stderr, "%s\n", g.note().c_str()); return 1; }
    if (o.base) g.demoBase(o.base);
    if (o.grow) g.skip(o.grow * 60);
    makeGreen(r, g, o);
    if (o.time >= 0 || o.storm) g.setSky(o.time >= 0 ? o.time : 0.6f, o.storm);
    g.guideOn = o.hud;
    if (o.part >= 0) { g.autoFly = true; if (o.load.empty()) g.flyNow(o.part); else g.leaveNow(o.part); }
    glm::vec3 from(g.camera().focus, g.camera().dist); float turn = g.camera().yaw;
    if (o.meteor > -50) { while (!g.sim().meteorComing()) g.skip(1); const u32 at = g.sim().meteor().at; while (float(g.sim().tick()) < float(at) + o.meteor * kTicksPerSecond) g.update(1.f / 60); from = {toMetres(g.sim().meteor().where), o.dist > 0 ? o.dist : 90}; turn = o.yaw; }
    else if (o.dist > 0) { if (o.cx >= 0) from = {o.cx, o.cz, o.dist}; else from.z = o.dist; turn = o.yaw; }
    std::printf("From %.0f,%.0f,%.0f,%.2f", double(from.x), double(from.y), double(from.z), double(turn));
    for (const Building& b : g.sim().buildings()) if (g.sim().typeOf(b).launch || g.sim().typeOf(b).harbour || g.sim().typeOf(b).airport) std::printf("; %s %.0f,%.0f", g.sim().typeOf(b).name.c_str(), double(toMetres(b.pos).x), double(toMetres(b.pos).y));
    std::puts("");
    FILE* out = std::fopen(o.film.c_str(), "wb"); FILE* snd = std::fopen((o.film + ".f32").c_str(), "wb");
    if (!out || !snd) { std::puts("Could not write the film"); return 1; }
    const int n = int(o.run * 60), before = o.part >= 0 ? int(o.seconds * 60) : 90; // people and rovers get going first
    for (int i = -before; i < n; i++) {
        if (o.part < 0) { const float t = std::max(0.f, float(i) / float(n)); g.camera().lookAt(glm::vec2(from) + glm::vec2(o.move) * t, from.z * std::pow(o.move.z, t), turn + o.move.w * t); }
        for (int k = 0; k < (i < 0 ? 1 : o.fast); k++) g.update(1.f / 60);
        if (i < -20) continue;
        g.render(r, false);
        if (i < 0) continue;
        const std::vector<uint8_t> px = r.picture();
        std::fwrite(px.data(), 1, px.size(), out);
        std::fwrite(audio.last().data(), sizeof(float), audio.last().size(), snd);
    }
    std::fclose(out); std::fclose(snd);
    r.shutdown();
    return 0;
}

static int bench(Renderer& r, const Options& o) {
    if (o.part >= 0) return benchFlight(r, o);
    if (o.rivals >= 0) return benchMatch(r, o);
    const uint32_t w = o.w ? o.w : 3456, h = o.h ? o.h : 2234;
    Game g(findDir("data"), o.seed, o.units ? o.units : 500, o.base ? Game::Mode::Sandbox : Game::Mode::DrivingOnly, [&](GameData& d) { d.sky.dayTicks = 0; if (o.crews) d.buildings[0].store = 100000, d.colony.nearAmount = 30000; });
    if (o.time >= 0 || o.storm) g.setSky(o.time >= 0 ? o.time : 0.6f, o.storm);
    r.init(nullptr, false, findDir("assets"), g.ground());
    g.resize(w, h, 2); g.settings.low = o.low;
    g.edgePan = false;
    g.start(r);
    if (o.base) { g.demoBase(o.base); std::printf("%zu buildings\n", g.sim().buildings().size()); }
    makeGreen(r, g, o);
    std::printf("Speed test: %zu rovers, %ux%u, 3D at %.0f%%, %s graphics, all driving%s\n", g.sim().units().size(), w, h, double(r.renderScale * 100), o.low ? "low" : "high", o.base ? " through a base" : "");
    std::printf("%-22s %10s %10s %10s %9s %9s %8s %7s\n", "view", "avg frame", "slowest 1%", "frames/s", "CPU", "sim step", "in view", "M tris");
    for (const auto& [name, dist] : {std::pair{"close (25 m)", 25.f}, {"normal (90 m)", 90.f}, {"crowd (160 m)", 160.f}, {"whole area (340 m)", 340.f}}) {
        if (o.base && o.crews) {
            if (dist == 25.f) { crowdGather(g, true); for (int i = 0; i < 3000; i++) g.update(1.f / 60); }
        } else if (o.base) { // the worst case for a colony: the whole crowd drives back and forth through the base in view
            static float side = 1;
            const glm::vec2 home = toMetres(g.sim().buildings()[0].pos);
            if (side == 1) { crowdDrive(g, home); for (int i = 0; i < 2400; i++) g.update(1.f / 60); }
            crowdDrive(g, home + glm::vec2(side * 45, side * 30));
            side = side > 0 ? -1.f : 1.5f;
        } else crowdDrive(g, openSpot(g, 300));
        for (int i = 0; i < 240; i++) g.update(1.f / 60); // let them spread out and raise dust
        glm::vec2 mid(0);
        for (const Unit& u : g.sim().units()) mid += toMetres(u.pos) / float(g.sim().units().size());
        if (o.base) mid = toMetres(g.sim().buildings()[0].pos);
        if (o.base && o.crews) mid = crowdGather(g, false);
        g.camera().lookAt(mid, dist, 0.55f);
        for (int i = 0; i < 20; i++) { g.update(1.f / 60); g.render(r, false); }
        SDL_WaitForGPUIdle(r.gpu.dev);
        // Each frame is timed from its start until the graphics chip has finished it, one at a
        // time. Real play overlaps CPU and GPU work, so it can only be faster than this.
        std::vector<double> t; double cpu = 0, sim = 0; int steps = 0;
        const auto began = Clock::now();
        while (t.size() < 300 && msSince(began) < 9000) {
            const auto a = Clock::now();
            const u32 tick = g.sim().tick();
            g.update(1.f / 60);
            if (g.sim().tick() != tick) { sim += g.simMs; steps++; }
            g.render(r, false);
            cpu += msSince(a);
            SDL_WaitForGPUIdle(r.gpu.dev);
            t.push_back(msSince(a));
        }
        std::sort(t.begin(), t.end());
        double sum = 0; for (double v : t) sum += v;
        const double avg = sum / double(t.size());
        std::printf("%-22s %7.2f ms %7.2f ms %10.0f %6.2f ms %6.2f ms %8u %7.2f\n", name, avg, t[t.size() * 99 / 100], 1000 / avg, cpu / double(t.size()), sim / std::max(1, steps), r.stats().unitsDrawn, r.stats().triangles / 1e6);
        if (o.crews) {
            int going = 0, load = 0, home = 0; for (const Unit& u : g.sim().units()) { going += u.work.phase == Phase::Go; load += u.work.phase == Phase::Load; home += u.work.phase == Phase::Home || u.work.phase == Phase::Unload; }
            std::printf("  %d people outside, %u drawn; rovers: %d on the way, %d loading, %d unloading\n", g.peopleOut(), r.stats().people, going, load, home);
        }
        std::fflush(stdout);
    }
    if (o.base) { // how long the game stops when a building goes up while everyone is driving
        crowdDrive(g, toMetres(g.sim().buildings()[0].pos) + glm::vec2(60, 0));
        for (int i = 0; i < 120; i++) g.update(1.f / 60);
        const size_t n = g.sim().buildings().size();
        float worst = 0; int placed = 0;
        for (int i = 0; i < 5; i++) {
            worst = std::max(worst, g.demoBase(int(g.sim().buildings().size()) + 1));
        }
        placed = int(g.sim().buildings().size() - n);
        std::printf("%d more buildings placed while driving: longest step %.1f ms\n", placed, double(worst));
    }
    r.shutdown();
    return 0;
}

int main(int argc, char** argv) {
    Options o;
    for (int i = 1; i < argc; i++) {
        const std::string a = argv[i];
        const auto next = [&]() -> const char* { if (i + 1 >= argc) { usage(); std::exit(2); } return argv[++i]; };
        if (a == "--seed") o.seed = std::strtoull(next(), nullptr, 10);
        else if (a == "--units") o.units = std::clamp(std::atoi(next()), 1, 2000);
        else if (a == "--playtest") o.playtest = next();
        else if (a == "--bench") o.bench = true;
        else if (a == "--shot") o.shot = next();
        else if (a == "--film") o.film = next();
        else if (a == "--move") { if (std::sscanf(next(), "%f,%f,%f,%f", &o.move.x, &o.move.y, &o.move.z, &o.move.w) != 4) { usage(); return 2; } }
        else if (a == "--fast") o.fast = std::max(1, std::atoi(next()));
        else if (a == "--icons") o.icons = next();
        else if (a == "--no-hud") o.hud = false;
        else if (a == "--run") o.run = float(std::atof(next()));
        else if (a == "--size") { if (std::sscanf(next(), "%ux%u", &o.w, &o.h) != 2) { usage(); return 2; } }
        else if (a == "--cam") { if (std::sscanf(next(), "%f,%f,%f,%f", &o.cx, &o.cz, &o.dist, &o.yaw) < 3) { usage(); return 2; } }
        else if (a == "--seconds") o.seconds = float(std::atof(next()));
        else if (a == "--window-test") { o.windowTest = true; o.seconds = 9; }
        else if (a == "--scale") o.scale = std::clamp(float(std::atof(next())), 0.5f, 1.f);
        else if (a == "--base") o.base = std::clamp(std::atoi(next()), 0, 200);
        else if (a == "--low") o.low = true;
        else if (a == "--time") o.time = std::clamp(float(std::atof(next())), 0.f, 2.f);
        else if (a == "--storm") o.storm = true;
        else if (a == "--meteor") o.meteor = std::max(-9.f, float(std::atof(next())));
        else if (a == "--crews") o.crews = true;
        else if (a == "--rivals") o.rivals = std::clamp(std::atoi(next()), 0, 3);
        else if (a == "--grow") o.grow = std::clamp(std::atoi(next()), 0, 300);
        else if (a == "--green") o.green = std::clamp(std::atoi(next()), 0, 1000);
        else if (a == "--rain") o.rain = std::clamp(float(std::atof(next())), 0.f, 1.f);
        else if (a == "--region") o.region = std::clamp(std::atoi(next()), 0, 7);
        else if (a == "--difficulty") { const std::string l = next(); o.level = l == "easy" ? 0 : l == "normal" ? 1 : l == "hard" ? 2 : -1; if (o.level < 0) { usage(); return 2; } }
        else if (a == "--load") o.load = next();
        else if (a == "--host") o.host = true;
        else if (a == "--join") o.join = next();
        else if (a == "--home") o.home = next();
        else if (a == "--story") o.part = 0;
        else if (a == "--launch") o.part = 1;
        else if (a == "--trip") o.part = 2;
        else if (a == "--landing") o.part = 3;
        else if (a == "--mute") o.mute = true;
        else if (a == "--no-vsync") o.noVsync = true;
        else if (a == "--gpu-debug") o.debug = true;
        else { usage(); return a == "--help" ? 0 : 2; }
    }
    const bool headless = o.bench || !o.playtest.empty() || !o.shot.empty() || !o.icons.empty() || !o.film.empty();
    if (headless) SDL_SetHint(SDL_HINT_MAC_BACKGROUND_APP, "1");
    SDL_SetHint(SDL_HINT_MAC_CTRL_CLICK_EMULATE_RIGHT_CLICK, "1");
    SDL_SetAppMetadata("Red Frontier", RF_VERSION, "redfrontier");
    if (!SDL_Init(SDL_INIT_VIDEO)) fatal("SDL could not start");
    int code = 0;
    try {
        Renderer r;
        if (o.scale > 0) r.renderScale = o.scale; else if (o.low) r.renderScale = AutoScale::kLow;
        if (!o.playtest.empty()) {
            std::filesystem::create_directories(o.playtest);
            code = runPlaytest(r, o.seed, o.playtest, findDir("assets"), findDir("data"), o.w ? o.w : 1920, o.h ? o.h : 1200, o.part >= 0);
        } else if (!o.icons.empty()) {
            r.init(nullptr, o.debug, findDir("assets"), Ground{});
            code = makeIcons(r, findDir("assets"), o.icons);
        } else if (o.bench) code = bench(r, o);
        else if (!o.film.empty()) code = film(r, o);
        else if (!o.shot.empty() && !(o.base && o.seconds > 0)) {
            Game g(findDir("data"), o.seed, o.units, o.base ? Game::Mode::Sandbox : o.rivals >= 0 || !o.load.empty() ? Game::Mode::Match : Game::Mode::Colony, {}, {std::max(0, o.rivals), o.level < 0 ? 1 : o.level, false, o.grow > 0, false, 1, o.region});
            if (o.time >= 0 || o.storm) g.setSky(o.time >= 0 ? o.time : 0.6f, o.storm);
            r.init(nullptr, o.debug, findDir("assets"), g.ground());
            g.resize(o.w ? o.w : 1920, o.h ? o.h : 1200, 2); g.settings.low = o.low;
            g.edgePan = false; g.showHelp = r.showUi = o.hud;
            if (o.dist > 0) g.camera().lookAt(o.cx < 0 ? toMetres(g.sim().terrain().start()) : glm::vec2(o.cx, o.cz), o.dist, o.yaw);
            g.start(r);
            if (!o.load.empty()) { if (!g.loadGame(o.load)) { std::fprintf(stderr, "%s\n", g.note().c_str()); code = 1; } g.guideOn = true; g.showHelp = false; for (int i = 0; i < 180; i++) g.update(1.f / 60); }
            if (o.base) { g.demoBase(o.base); for (int i = 0; i < 60; i++) g.update(1.f / 60); }
            if (o.grow) { g.skip(o.grow * 60); for (int i = 0; i < 20; i++) g.update(1.f / 60); }
            if (o.green >= 1000) { g.showCity(); g.skip(30); } // until people are about
            makeGreen(r, g, o);
            if (o.meteor > -50) { while (!g.sim().meteorComing()) g.skip(1); const u32 at = g.sim().meteor().at; while (float(g.sim().tick()) < float(at) + o.meteor * kTicksPerSecond) g.update(1.f / 60); g.camera().lookAt(toMetres(g.sim().meteor().where), o.dist > 0 ? o.dist : 90, o.yaw); for (int i = 0; i < 2; i++) g.update(1.f / 600); }
            if (o.part >= 0 && !o.load.empty()) g.leaveNow(o.part), g.autoFly = true;
            else if (o.run > 0) crowdDrive(g, openSpot(g, 260));
            for (int i = 0; i < int(o.run * 60); i++) {
                g.update(1.f / 60);
                if (o.part < 0 && o.cx < 0) { glm::vec3 c = g.unitPoint(1); g.camera().jumpTo({c.x, c.z}); }
                if (i % 10 == 9) g.render(r, false);
            }
            g.render(r, false);
            if (!r.screenshot(o.shot)) { std::puts("Could not save the picture"); code = 1; }
            r.shutdown();
        } else {
            SDL_Window* win = SDL_CreateWindow("Red Frontier", 1440, 900, SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY);
            if (!win) fatal("Could not open a window");
            // The main menu comes first, unless rivals or difficulty were given
            const bool shared = o.host || !o.join.empty(), demo = !shared && o.base > 0; // a ready-made base to look around in; it is not saved
            const bool menu = shared || (!demo && o.rivals < 0 && o.level < 0 && o.seconds <= 0);
            const auto soon = [&](GameData& d) { 
                if (!demo || o.green < 1000) return;
                d.match.terraform = 1; d.buildings[0].terraform = 6; // the air can be breathed after ten seconds
                ClimateParams& k = d.climate;                       // then it pours, until the lakes are full and a marina can be tried
                k.gapMin = k.gapMax = 90 * kTicksPerSecond; k.rainMin = k.rainMax = 60 * kTicksPerSecond; k.water = 40; k.thunderPct = 30;
                d.colony.pipeRange = 400 * kMetre; d.colony.start = {3000, 3000, 3000}; d.colony.startFood = 500; d.colony.startPeople = 24;
                BuildingType& lander = d.buildings[0]; lander.sight = 300 * kMetre; lander.store = 5000; lander.foodStore = 1000; lander.housing = 24; lander.powerMake = 400;
                d.sky.firstStorm = 1 << 28; d.sky.meteorGapMax = 0; d.sky.dayTicks = 3600 * kTicksPerSecond; d.sky.sunTicks = 3000 * kTicksPerSecond; d.sky.startTicks = 0;
                for (BuildingType& t : d.buildings) if (t.harbour || t.airport || t.launch || t.civic()) t.age = 0;
            };
            Game g(findDir("data"), o.seed, o.units, demo ? Game::Mode::Sandbox : Game::Mode::Match, soon, {o.rivals < 0 ? 1 : o.rivals, o.level < 0 ? 1 : o.level, false, false, menu, 1, o.region});
            r.init(win, o.debug, findDir("assets"), g.ground());
            r.setVsync(!o.noVsync);
            Audio audio;
            audio.load(findDir("assets") + "/sounds");
            if (!audio.open()) std::fprintf(stderr, "No sound: %s\n", SDL_GetError());
            else g.audio = &audio;
            if (o.home.empty() && o.seconds <= 0 && !demo) { // speed measurements leave no traces
                if (char* p = SDL_GetPrefPath("Red Frontier", "Red Frontier")) { o.home = p; SDL_free(p); }
                if (!o.home.empty() && (o.home.back() == '/' || o.home.back() == '\\')) o.home.pop_back();
            }
            if (!o.home.empty()) g.useHome(o.home); else g.setVolume(2);
            if (o.low) g.settings.low = true;
            if (o.mute) g.setVolume(0);
            g.escMenu = true;
            g.landingOn = o.seconds <= 0 && !demo;
            g.shipStops = o.seconds <= 0 && !demo;
            g.guideOn = o.seconds <= 0 && !demo; g.showHelp = false; // the goals say where the list of controls is
            if (g.settings.fullscreen) SDL_SetWindowFullscreen(win, true);
            const auto fit = [&] { int w = 0, h = 0; SDL_GetWindowSizeInPixels(win, &w, &h); g.resize(uint32_t(std::max(w, 16)), uint32_t(std::max(h, 16)), std::max(0.5f, SDL_GetWindowPixelDensity(win))); };
            fit();
            g.start(r);
            g.refreshSaves();
            if (demo) { g.demoBase(o.base, o.green >= 1000); makeGreen(r, g, o, false); }
            if (demo && o.green >= 1000) { g.showShore(); g.showAirport(); }
            if (!o.load.empty() && !g.loadGame(o.load)) std::fprintf(stderr, "%s\n", g.note().c_str());
            if (o.host) g.host();
            if (!o.join.empty()) g.join(o.join);
            if (o.seconds > 0 && !shared) crowdDrive(g, openSpot(g, 260));
            if (o.part >= 0 && !shared && !o.load.empty()) g.leaveNow(o.part), g.autoFly = o.seconds > 0;
            else if (o.part >= 0 && !shared) { g.flyNow(o.part); g.autoFly = o.seconds > 0; }
            std::unique_ptr<Updates> updates;
            if (menu && !shared && o.part < 0) updates = makeUpdates(); // only when the game opens as players open it
            g.updates = updates.get();
            auto last = Clock::now();
            const auto began = last;
            std::vector<float> times;
            AutoScale quality;
            bool hidden = false;                  // minimised: silent
            bool onBattery = false; Uint64 powerAt = 0; // the power source, re-checked about once a second
            Uint64 paceAt = SDL_GetTicksNS();     // start of the last frame, for the battery frame-rate cap
            while (!g.quit) {
                SDL_Event e;
                while (SDL_PollEvent(&e)) g.handle(e);
                if (g.toggleFullscreen) { g.toggleFullscreen = false; SDL_SetWindowFullscreen(win, !(SDL_GetWindowFlags(win) & SDL_WINDOW_FULLSCREEN)); SDL_SyncWindow(win); g.settings.fullscreen = SDL_GetWindowFlags(win) & SDL_WINDOW_FULLSCREEN; g.keepSettings(); }
                if (bool(g.typing()) != SDL_TextInputActive(win)) { if (g.typing()) SDL_StartTextInput(win); else SDL_StopTextInput(win); }
                if (SDL_GetWindowFlags(win) & SDL_WINDOW_MINIMIZED) { if (!hidden) { hidden = true; audio.master(0); } SDL_Delay(30); const auto t = Clock::now(); if (g.net()) g.update(std::chrono::duration<float>(t - last).count()); last = t; continue; } // a shared match cannot wait
                if (hidden) { hidden = false; g.setVolume(g.volume()); }
                float slept = 0;                  // time this frame spent asleep for the cap, so it is not mistaken for slow drawing
                if (o.seconds <= 0) { // hold the frame rate down to save the battery; speed runs (--seconds) stay uncapped
                    const Uint64 tns = SDL_GetTicksNS();
                    if (tns - powerAt > 1000000000ull) { onBattery = onBatteryPower(); powerAt = tns; }
                    const bool awake = SDL_GetWindowFlags(win) & SDL_WINDOW_INPUT_FOCUS;
                    const int cap = !awake ? 15 : onBattery ? 60 : 0; // in another app: ease right off. On battery: 60, half of a 120Hz screen
                    if (cap > 0) { const Uint64 due = paceAt + 1000000000ull / Uint64(cap), at = SDL_GetTicksNS(); if (at < due) { SDL_DelayNS(due - at); slept = float(SDL_GetTicksNS() - at) / 1e9f; } }
                    paceAt = SDL_GetTicksNS();
                }
                if (o.windowTest) { // one change each second and a half
                    static int stage = 0;
                    const int due = int(msSince(began) / 1500);
                    if (due > stage) {
                        stage = due;
                        int w = 0, h = 0;
                        SDL_GetWindowSizeInPixels(win, &w, &h);
                        std::printf("  step %d: window %dx%d, 3D at %.0f%%, full screen %s\n", stage, w, h, double(r.renderScale * 100), SDL_GetWindowFlags(win) & SDL_WINDOW_FULLSCREEN ? "yes" : "no");
                        if (stage == 1) SDL_SetWindowSize(win, 1000, 640);
                        if (stage == 2 || stage == 4) SDL_SetWindowFullscreen(win, stage == 2);
                        if (stage == 3) quality.scale = 0.6f;
                    }
                }
                fit();
                const auto now = Clock::now();
                const float dt = std::chrono::duration<float>(now - last).count();
                last = now;
                if (o.host && o.seconds > 0 && g.net() && g.net()->phase() == Session::Phase::Lobby && g.net()->people().size() > 1) g.startShared(); // the automatic check with two copies
                if (o.seconds > 0) { if (msSince(began) > 1000) times.push_back(dt * 1000); if (msSince(began) > o.seconds * 1000) g.quit = true; }
                if (o.scale <= 0) { quality.most = g.settings.low ? AutoScale::kLow : 1.f; quality.update(std::max(dt - slept, 1e-4f)); r.renderScale = quality.scale; } // judge drawing cost by work, not by time slept
                g.update(dt);
                if (updates) updates->atMenu(!g.playing() && g.voyagePart() < 0 && g.screen() == Game::Screen::Main);
                g.gpuFps += (1 / std::max(dt, 1e-4f) - g.gpuFps) * 0.05f;
                g.render(r, true);
                g.frameMs += (dt * 1000 - g.frameMs) * 0.05f;
            }
            if (!o.shot.empty() && !r.screenshot(o.shot)) { std::puts("Could not save the picture"); code = 1; } // with --base and --seconds: how the window looked at the end
            if (shared && o.seconds > 0) std::printf("Shared match: step %u, %s\n", g.sim().tick(), g.net() ? "still together" : "ended early");
            g.leaveMatch();
            if (!times.empty()) {
                float sum = 0;
                for (float t : times) sum += t;
                std::sort(times.begin(), times.end());
                int w = 0, h = 0;
                SDL_GetWindowSizeInPixels(win, &w, &h);
                std::printf("Window %dx%d, %zu rovers: %.0f frames/s average, slowest 1%% of frames %.1f ms, 3D resolution %.0f%%\n", w, h, g.sim().units().size(), double(1000 * float(times.size()) / sum), double(times[times.size() * 99 / 100]), double(r.renderScale * 100));
            }
            r.shutdown();
            SDL_DestroyWindow(win);
        }
    } catch (const std::exception& e) {
        SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "Red Frontier", e.what(), nullptr);
        std::fprintf(stderr, "%s\n", e.what());
        code = 1;
    }
    SDL_Quit();
    return code;
}

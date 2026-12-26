// Plays the game by itself: feeds in the same mouse and key events a person would cause,
// then checks what happened and saves pictures.
#include "app/game.h"
#include <cstdio>
#include <functional>

namespace rf {
namespace {
struct Player {
    Game& g; Renderer& r; std::string dir; int failures = 0, checks = 0;
    void frames(int n) { for (int i = 0; i < n; i++) { g.update(1.f / 60); if (i % 6 == 5 || i == n - 1) g.render(r, false); } }
    // Game time without drawing every frame: at most `seconds`, stops when done() is true.
    bool wait(float seconds, const std::function<bool()>& done) {
        for (int i = 0; i < int(seconds * 60); i++) { g.update(1.f / 60); if (i % 30 == 29) g.render(r, false); if (done()) return true; }
        return done();
    }
    void check(bool ok, const std::string& what) { checks++; if (!ok) failures++; std::printf("  %s  %s\n", ok ? "ok    " : "FAILED", what.c_str()); std::fflush(stdout); }
    void shot(const std::string& name) { g.render(r, false); if (!r.screenshot(dir + "/" + name + ".png")) check(false, "save picture " + name); }
    void move(glm::vec2 p) { SDL_Event e{}; e.type = SDL_EVENT_MOUSE_MOTION; e.motion.x = p.x; e.motion.y = p.y; g.handle(e); }
    void button(glm::vec2 p, Uint8 b, bool down) { SDL_Event e{}; e.type = down ? SDL_EVENT_MOUSE_BUTTON_DOWN : SDL_EVENT_MOUSE_BUTTON_UP; e.button.button = b; e.button.x = p.x; e.button.y = p.y; g.handle(e); }
    void click(glm::vec2 p, Uint8 b = SDL_BUTTON_LEFT) { move(p); button(p, b, true); g.update(1.f / 60); button(p, b, false); }
    void drag(glm::vec2 a, glm::vec2 b, const char* picture = nullptr) {
        move(a); button(a, SDL_BUTTON_LEFT, true);
        for (int i = 1; i <= 10; i++) { move(glm::mix(a, b, float(i) / 10)); g.update(1.f / 60); }
        if (picture) shot(picture);
        button(b, SDL_BUTTON_LEFT, false);
    }
    void key(SDL_Scancode k, bool down, SDL_Keymod m = SDL_KMOD_NONE) { SDL_Event e{}; e.type = down ? SDL_EVENT_KEY_DOWN : SDL_EVENT_KEY_UP; e.key.scancode = k; e.key.mod = m; g.handle(e); }
    void tap(SDL_Scancode k, SDL_Keymod m = SDL_KMOD_NONE) { key(k, true, m); g.update(1.f / 60); key(k, false); }
    void wheel(float y) { SDL_Event e{}; e.type = SDL_EVENT_MOUSE_WHEEL; e.wheel.y = y; g.handle(e); }
    bool parked() const { for (const Unit& u : g.sim().units()) if (u.state != UnitState::Idle) return false; return true; }
    glm::vec2 at(UnitId id) const { return g.screenPoint(g.unitPoint(id)); }
};
} // namespace

int runPlaytest(Renderer& r, u64 seed, const std::string& dir, const std::string& assets, const std::string& data, uint32_t w, uint32_t h) {
    Game g(data, seed, 0);
    r.init(nullptr, false, assets, g.ground());
    const float density = 2; // like a Retina screen, so points and pixels differ
    g.resize(w, h, density);
    g.edgePan = false;
    g.start(r);
    Player p{g, r, dir};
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
    p.drag({40, 40}, {view.x - 40, view.y - 40}, "02_drag_box");
    const size_t all = g.sim().units().size();
    p.check(g.selection().ids().size() == all, "dragging a box selects every rover in it");
    p.tap(SDL_SCANCODE_1, SDL_KMOD_LCTRL);

    // Choose a visible, drivable spot about 45 m away and right-click it.
    glm::vec3 goal(0); bool found = false;
    const glm::vec2 st = toMetres(g.sim().terrain().start());
    for (float a = 0; a < 6.28f && !found; a += 0.2f) {
        const glm::vec2 q = st + 45.f * glm::vec2(std::cos(a), std::sin(a));
        const glm::vec3 c(q.x, g.ground().height(q.x, q.y), q.y);
        const glm::vec2 s = g.screenPoint(c);
        if (g.sim().terrain().passableAt(toSim(q)) && s.x > 60 && s.y > 60 && s.x < view.x - 60 && s.y < view.y - 100) { goal = c; found = true; }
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
    std::printf("Playtest: %d checks, %d failed, %zu commands sent, final state %016llx\n", p.checks, p.failures, g.commandsSent, static_cast<unsigned long long>(g.sim().hash()));
    r.shutdown();
    return p.failures ? 1 : 0;
}
} // namespace rf

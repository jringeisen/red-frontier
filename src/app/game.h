// Joins the pieces: input -> commands -> simulation -> what gets drawn.
#pragma once
#include "app/renderer.h"
#include "client/selection.h"
#include <glm/gtc/quaternion.hpp>
#include <memory>
#include <set>

namespace rf {
class Game {
public:
    Game(const std::string& dataDir, u64 seed, i32 rovers);
    void start(Renderer& r); // after the renderer has the ground

    void handle(const SDL_Event& e);          // window or playtest events; mouse in window points
    void resize(uint32_t w, uint32_t h, float density) { size_ = {float(w), float(h)}; density_ = density; }
    void update(float dt);                    // advances simulation in fixed steps
    void render(Renderer& r, bool present);

    // For the playtest and speed test
    const Sim& sim() const { return sim_; }
    const Ground& ground() const { return ground_; }
    Camera& camera() { return cam_; }
    Selection& selection() { return sel_; }
    glm::vec2 screenPoint(glm::vec3 w) const { glm::vec2 p(-1e6f); (void)cam_.project(w, p); return p / density_; } // in window points
    glm::vec3 unitPoint(UnitId id) const;
    std::vector<Pickable> pickables() const;
    void issue(Command c);
    bool quit = false, showStats = false, showHelp = true, edgePan = true, toggleFullscreen = false;
    float simMs = 0, frameMs = 0, gpuFps = 0;
    size_t commandsSent = 0;

private:
    struct View { // drawn state of one unit, eased between simulation steps
        glm::vec2 prev, cur, prevH, curH;
        glm::quat rot{1, 0, 0, 0};
        glm::vec3 pos{};
        float wheel = 0, dustDebt = 0;
        glm::vec2 trackAt{}; glm::vec3 trackL{}, trackR{}; bool trackOn = false;
        float trackV = 0;
    };
    struct Puff { glm::vec3 pos, vel; float age, life, size, rot, spin, ground, seed, alpha; };
    struct Marker { glm::vec3 pos; float age; };
    void tickViews();
    void updateViews(float dt);
    void updateDust(float dt);
    void ring(std::vector<DecalVertex>& out, glm::vec3 c, float radius, float width, glm::vec4 color) const;
    void buildUi(UiCanvas& ui, const RenderStats& st);
    void rightClick(glm::vec2 px);
    void leftRelease(glm::vec2 px);
    bool mod(SDL_Keymod m) const { return (mods_ & m) != 0; }
    void toast(std::string s) { toast_ = std::move(s); toastAge_ = 0; }
    float uiScale() const { return std::max(density_, size_.y / 1080.f); }

    Sim sim_;
    Ground ground_;
    Camera cam_;
    Selection sel_;
    std::vector<View> views_;                 // same order as sim units
    std::vector<Puff> puffs_;
    std::vector<Marker> markers_;
    std::vector<DecalVertex> newTracks_;
    Rng cosmetic_{99};
    float rnd() { return float(cosmetic_.next() >> 40) / float(1 << 24); }

    glm::vec2 size_{1280, 720};
    float density_ = 1, acc_ = 0, time_ = 0;
    glm::vec2 mouse_{-1, -1}, press_{};
    bool mouseIn_ = false, focus_ = true, leftDown_ = false, dragging_ = false, middleDown_ = false;
    std::set<SDL_Scancode> keys_;
    SDL_Keymod mods_ = SDL_KMOD_NONE;
    float lastClickTime_ = -9; UnitId lastClickUnit_ = 0;
    float lastGroupTime_ = -9; size_t lastGroup_ = 99;
    struct Rect { float x, y, w, h; };
    std::vector<Rect> panels_;                // interface areas that swallow clicks
    bool overPanel(glm::vec2 p) const { for (const Rect& r : panels_) if (p.x >= r.x && p.y >= r.y && p.x < r.x + r.w && p.y < r.y + r.h) return true; return false; }
    std::string toast_; float toastAge_ = 99;
    static constexpr u8 kPlayer = 0;
};
int runPlaytest(Renderer& r, u64 seed, const std::string& outDir, const std::string& assetDir, const std::string& dataDir, uint32_t w, uint32_t h);
} // namespace rf

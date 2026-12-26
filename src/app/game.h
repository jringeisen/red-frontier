// Joins the pieces: input -> commands -> simulation -> what gets drawn.
#pragma once
#include "app/audio.h"
#include "app/renderer.h"
#include "client/selection.h"
#include <glm/gtc/quaternion.hpp>
#include <functional>
#include <map>
#include <memory>
#include <set>

namespace rf {
// Colours of the colonies: paint, and on the interface
inline const glm::vec3 kTeam[4] = {{0.030f, 0.125f, 0.42f}, {0.62f, 0.05f, 0.035f}, {0.75f, 0.52f, 0.04f}, {0.30f, 0.08f, 0.50f}};
constexpr uint32_t kTeamUi[4] = {0x62a8ff, 0xff6a55, 0xffcc44, 0xc08cff};
inline const char* const kColony[4] = {"Your colony", "Red colony", "Yellow colony", "Purple colony"};

class Game {
public:
    struct Rect { float x, y, w, h; };
    enum class Mode { Colony, DrivingOnly, Sandbox, Match };
    struct Setup { i32 rivals = 1, level = 1; bool ask = false, watch = false; }; // ask: choose on screen first. watch: the computer plays for you too
    enum class Screen { None, Start, End };
    Game(const std::string& dataDir, u64 seed, i32 rovers, Mode mode, const std::function<void(GameData&)>& tune, Setup setup);
    Game(const std::string& dataDir, u64 seed, i32 rovers, Mode mode = Mode::Colony, const std::function<void(GameData&)>& tune = {}) : Game(dataDir, seed, rovers, mode, tune, Setup{}) {}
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
    // Colony (base.cpp)
    void setSky(float time, bool storm) { skyTime_ = time; skyStorm_ = storm; } // pictures: fixes the drawn sky. 0..1 day, 1..2 night
    int peopleOut() const;                    // crew members outside their rovers
    float demoBase(int buildings);            // sandbox only: a ready-made base for pictures and speed tests. Returns the longest step in ms
    glm::vec3 sitePoint(Vec2i p) const { const glm::vec2 m = toMetres(p); return {m.x, ground_.height(m.x, m.y), m.y}; }
    int infoOpen() const { return info_; }
    bool cardFits(int topic, std::string& bad); // tests: no text missing, nothing past the edge
    glm::vec2 buttonPoint(int action) const;  // middle of a button on screen, in window points; negative if not there
    u8 placing() const { return placing_; }
    u32 selectedBuilding() const { return building_; }
    const std::string& lastMessage() const { static const std::string none; return messages_.empty() ? none : messages_.back().text; }
    // Matches (match.cpp)
    Screen screen() const { return screen_; }
    const Setup& setup() const { return setup_; }
    void skip(int seconds);                   // game time without drawing: speed tests and pictures
    Rect mapRect() const;                     // the small map, in pixels; w = 0 without a match
    glm::vec2 mapPoint(Vec2i p) const { const Rect m = mapRect(); return (glm::vec2(m.x, m.y) + toMetres(p) / 1024.f * m.w) / density_; } // on the small map, in window points
    const std::vector<Building>& shownBuildings() const { return shown_; }
    int roversShown() const { int n = 0; for (const View& v : views_) n += v.seen; return n; }
    bool quit = false, showStats = false, showHelp = true, edgePan = true, toggleFullscreen = false;
    Audio* audio = nullptr;                   // silent without one
    void setVolume(int v);                    // 0 off, 1 low, 2 full
    int volume() const { return volume_; }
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
        struct Person { float prev = 0, cur = 0, step = 0; glm::vec2 goal{}; u8 what = 0; bool carrying = false; } crew[kCrew];
        float side = 1;                       // which side they get out on
        bool seen = true;                     // yours, or in sight
        i32 cargo = 0;                        // a frame ago, to hear it unloaded
    };
    struct Puff { glm::vec3 pos, vel; float age, life, size, rot, spin, ground, seed, alpha; };
    struct Marker { glm::vec3 pos; float age; };
    void tickViews();
    void updateViews(float dt);
    void updateDust(float dt);
    void ring(std::vector<DecalVertex>& out, glm::vec3 c, float radius, float width, glm::vec4 color) const;
    void buildUi(UiCanvas& ui, const RenderStats& st);
    void rightClick(glm::vec2 px);
    // people.cpp
    void tickCrew(size_t i);
    bool taken(glm::vec2 spot, const View::Person* self) const;
    void drawCrews(Renderer& r);
    void updateSky(float dt);
    void drawLamps(Renderer& r);
    void crewSpot(const View& v, const View::Person& c, glm::vec3& pos, glm::vec2& face) const;
    // match.cpp
    void begin();                             // start over with the chosen setup
    void refreshShown();
    void updateFog(float dt);
    bool mapWide() const;                     // the small map has the bottom right corner to itself
    float scoresTop() const;
    float rightEdge(float bottom) const;      // where panels on the right must end to stay clear of the map
    void drawMap(UiCanvas& ui);
    void drawScores(UiCanvas& ui);
    void drawSites(Renderer& r);
    void drawSiteLabels(UiCanvas& ui);
    void drawScreen(UiCanvas& ui);
    void matchEvent(const Event& e);
    bool handleScreen(const SDL_Event& e);
    void lookOnMap(glm::vec2 px);
    const Building* shown(u32 id) const { for (const Building& b : shown_) if (b.id == id) return &b; return nullptr; }
    const Building* mine(u32 id) const { const Building* b = sim_.findBuilding(id); return b && b->owner == kPlayer ? b : nullptr; }
    // sounds.cpp
    float nearness(glm::vec3 p) const;
    void hear(Sound s, float volume);
    void hearAt(Sound s, glm::vec3 p, float volume, float pitch);
    void hearEvent(const Event& e);
    void updateSound(float dt);
    float digPhase(size_t unit, int person) const;
    void drawSpeaker(UiCanvas& ui, float x, float y, float s);
    int volume_ = 2;
    float thunderIn_ = 3;
    bool quiet_ = false;                      // time is being skipped
    // info.cpp
    struct Card { std::string title, kind, text; int icon = 0; std::vector<std::string> facts; Amounts cost{}; };
    Card cardFor(int topic) const;
    void infoDot(UiCanvas& ui, float x, float y, int topic, float z = 1);
    void disc(UiCanvas& ui, glm::vec2 c, float radius, uint32_t color) const;
    void drawInfo(UiCanvas& ui);
    static int buildingIcon(const BuildingType& t);
    std::vector<std::string> factsOf(const BuildingType& t) const;
    int buttonAt(glm::vec2 p) const;          // 0: none
    // base.cpp
    void drawProgress(UiCanvas& ui);          // ages and research
    void initBase(const Renderer& r);
    void updateBase(float dt);
    void drawBase(Renderer& r);
    void buildBaseUi(UiCanvas& ui);
    float drawSiteCard(UiCanvas& ui);         // panel for a selected building or deposit; 0 if none is selected
    void startPlacing(u8 type);
    void chooseBuilding(size_t n) { if (n < sim_.data().buildings.size() && sim_.data().buildings[n].age <= sim_.colony(kPlayer).age) startPlacing(static_cast<u8>(n)); }
    void placeHere(bool again);
    void press(int action);
    void readEvents();
    void say(std::string text, bool warn = false) { messages_.push_back({std::move(text), 0, warn}); if (messages_.size() > 5) messages_.erase(messages_.begin()); }
    float baseHeight(const Building& b);
    u32 buildingUnder(glm::vec2 px) const;
    u32 depositUnder(glm::vec2 px) const;
    std::string workText(const Unit& u) const;
    void outline(std::vector<DecalVertex>& out, glm::vec2 c, float half, float width, glm::vec4 color) const;
    void strip(std::vector<DecalVertex>& out, glm::vec2 a, glm::vec2 b, float width, glm::vec4 color) const;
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
    std::vector<Rect> panels_;                // interface areas that swallow clicks
    bool overPanel(glm::vec2 p) const { for (const Rect& r : panels_) if (p.x >= r.x && p.y >= r.y && p.x < r.x + r.w && p.y < r.y + r.h) return true; return false; }
    // Colony view
    enum Action { TakeDown = 100, IdleRovers = 101, Progress = 102, Advance = 103, Train = 104, Rivals = 110, Level = 120, Begin = 130, KeepPlaying = 131, Again = 132, Leave = 133, Volume = 134, Study = 200,
        InfoBuilding = 300, InfoTech = 340, InfoIce = 380, InfoRegolith, InfoMetals, InfoPower, InfoOxygen, InfoFood, InfoPeople, InfoSky, InfoRover, InfoSite, CloseInfo = 399 }; // 1..n: choose that building type
    struct Button { Rect r; int action; };
    struct Message { std::string text; float age; bool warn; };
    std::vector<Button> buttons_;
    std::vector<Message> messages_;
    std::vector<int> buildingModel_;          // per building type
    std::vector<float> buildingTop_;
    int depositModel_[kResources]{}, loadModel_[kResources]{}, pipeModel_ = -1;
    std::map<u32, float> baseHeight_;
    std::vector<ModelDraw> pipes_;
    u64 pipesFor_ = 0;
    u8 placing_ = 0, turn_ = 0;               // building type being placed; 0 none
    bool keys2_ = false;                      // B pressed: number keys choose a building
    u32 building_ = 0, deposit_ = 0;          // selected
    u32 hoverBuilding_ = 0, hoverDeposit_ = 0;
    struct { Vec2i at{-1, -1}; u8 type = 0; Placing ok = Placing::Ok; float age = 9; } check_;
    bool ghostOn_ = false;
    bool progress_ = false;                   // the panel of ages and research is open
    UiCanvas* canvas_ = nullptr;
    int info_ = 0;                            // the card that is open
    Rect infoRect_{}; size_t infoFirst_ = 0;  // where it is, and its first button
    // Matches
    SimConfig cfg_;
    Setup setup_;
    Screen screen_ = Screen::None;
    std::vector<Building> shown_;             // yours, and rivals' as last seen
    std::vector<std::pair<i32, u32>> depositSeen_; // amount and extractor as last seen; -1: never
    std::vector<glm::vec2> fogNow_;           // eased: seen now, ever seen
    std::vector<uint8_t> fogPixels_, mapPixels_;
    std::vector<glm::vec3> mapBase_;
    bool fogDirty_ = true, mapDirty_ = true, fogSnap_ = true, mapDrag_ = false;
    float mapAge_ = 9;
    u32 warned_ = 0;                          // one bit for each warning given
    Atmosphere air_;
    float skyTime_ = -1, stormShown_ = 0; bool skyStorm_ = false;
    std::string toast_; float toastAge_ = 99;
    static constexpr u8 kPlayer = 0;
};
int runPlaytest(Renderer& r, u64 seed, const std::string& outDir, const std::string& assetDir, const std::string& dataDir, uint32_t w, uint32_t h);
} // namespace rf

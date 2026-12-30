// Joins the pieces: input -> commands -> simulation -> what gets drawn.
#pragma once
#include "app/audio.h"
#include "app/renderer.h"
#include "app/updates.h"
#include "client/boats.h"
#include "client/planes.h"
#include "client/city.h"
#include "client/field.h"
#include "client/grass.h"
#include "client/voyage.h"
#include "client/roads.h"
#include "client/walks.h"
#include "client/savefile.h"
#include "client/selection.h"
#include "client/story.h"
#include "net/session.h"
#include <glm/gtc/quaternion.hpp>
#include <functional>
#include <map>
#include <memory>
#include <set>

namespace rf {
// Colours of the colonies: paint, and on the interface
constexpr float kDroneSize = 0.85f, kDroneArm = 1.42f, kDroneHub = 1.62f; // where the rotors sit, as in tools/make_outdoors.py
inline const glm::vec3 kTeam[4] = {{0.030f, 0.125f, 0.42f}, {0.62f, 0.05f, 0.035f}, {0.75f, 0.52f, 0.04f}, {0.30f, 0.08f, 0.50f}};
constexpr uint32_t kTeamUi[4] = {0x62a8ff, 0xff6a55, 0xffcc44, 0xc08cff};
inline const char* const kColony[4] = {"Blue colony", "Red colony", "Yellow colony", "Purple colony"};

// Half of what a building takes up on the map, across and down, in metres
inline glm::vec2 halfOf(const BuildingType& t, int turn) { const Vec2i c = t.cells(turn); return glm::vec2(c.x, c.y) * (float(kCellSize) / float(kMetre) / 2); }
class Game {
public:
    enum Action { TakeDown = 100, IdleRovers = 101, Progress = 102, Advance = 103, Train = 104, Rivals = 110, Level = 120, Begin = 130, KeepPlaying = 131, Again = 132, Leave = 133, Volume = 134, Back = 135, MapLess = 136, MapMore = 137, MapRandom = 138, GuideOff = 139, GuideOn = 140, GoalList = 141, CardClose = 151, Boost = 156, Tray = 154, MapSize = 155, LandingSkip = 142, LandingRetry, LandingGo, LandingPause, FromEarth, FromLanding, FromMars, VoyagePage, VoyageSkip, PlantKind0 = 160, Cargo0 = 170, Send0 = 174, ShipRest = 178, ShipLaunch = 179, ShipAgain = 180, WindowCard = 181, WindowGo, WindowStop, Offer0 = 184, Region0 = 192, Study = 200,
        InfoBuilding = 300, InfoTech = 340, InfoIce = 380, InfoRegolith, InfoMetals, InfoPower, InfoOxygen, InfoFood, InfoPeople, InfoSky, InfoRover, InfoSite, InfoAir, InfoMoss, InfoBushes, InfoTrees, InfoDrone, CloseInfo = 399,
        OpenMenu = 500, NewGame, Continue, SharedGame, LoadList, OpenSettings, Resume, SaveNow, QuickSave, ToMain, HostGame, JoinGame, TypeName, TypeAddress, StartShared, PageBack, PageOn, ScrollEdge, FullScreen, DeleteNo, CheckUpdates, AutoUpdates,
        SetVolume = 530, SetLarge = 535, SetLow = 537, Computers = 540, Slot = 550, SlotDelete = 560, SlotDeleteYes = 570, FoundGame = 580, KeptShared = 590, Seat0 = 592, Practice = 598 }; // 1..n: choose that building type
    struct Rect { float x, y, w, h; };
    enum class Mode { Colony, DrivingOnly, Sandbox, Match };
    struct Setup { i32 rivals = 1, level = 1; bool ask = false, watch = false, menu = false; u64 seed = 1; i32 region = 0; }; // ask: choose on screen first. watch: the computer plays for you too
    enum class Screen { None, Start, End, Main, Pause, Load, Settings, Shared, Lobby, Landing };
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
    const Fit& fit() const { return fit_; }
    size_t glows() const { return glows_.size(); }
    bool practising() const { return practice_; }
    glm::vec2 screenPoint(glm::vec3 w) const { glm::vec2 p(-1e6f); (void)cam_.project(w, p); return p / density_; } // in window points
    glm::vec3 unitPoint(UnitId id) const;
    std::vector<Pickable> pickables() const;
    void issue(Command c);
    // Colony (base.cpp)
    void setSky(float time, bool storm) { skyTime_ = time; skyStorm_ = storm; } // pictures: fixes the drawn sky. 0..1 day, 1..2 night
    int peopleOut() const;
    int suitsOut() const { int n = 0; for (const View& v : views_) for (const auto& c : v.crew) n += c.what != 0 && !c.look; return n; }
    int childrenOut() const { return children_; } // in the last picture
    std::vector<glm::vec2> residentsOut() const;  // where they are
    std::string crowdText() const;               // how ready the city is for the settler ship; empty: it is
    int boatsOut() const;                         // at sea just now
    std::vector<glm::vec2> boatsAt() const;
    size_t pipesDrawn() const { return city_.buried(double(sim_.tick())) >= 1 ? 0 : pipes_.size(); }
    const City& city() const { return city_; }
    void showCity() { city_.found(); }        // for pictures: as if the air could be breathed
    int homesShown() const { int n = 0; for (const Building& b : shown_) if (const Look l = lookOf(b); isHome(sim_.typeOf(b)) && l.home && l.up >= 1) n++; return n; }
    int modernShown() const { int n = 0; for (const Building& b : shown_) if (const Look l = lookOf(b); modernOf(sim_.typeOf(b)) >= 0 && l.home && l.up >= 1) n++; return n; }
    int trucksShown() const;
    float mostTipped() const { float t = 0; for (const View& v : views_) t = std::max(t, v.tip); return t; }
                       // crew members outside their rovers
    float demoBase(int count, bool lanes = false); // sandbox only: a ready-made base for pictures and speed tests. Returns the longest step in ms
    void showAirport();                       // in a ready-made city: an airport beside it
    void showShore();                             // for --base with --green 1000: on to when the lakes are full, and a look at the nearest place for a marina
    glm::vec3 sitePoint(Vec2i p) const { const glm::vec2 m = toMetres(p); return {m.x, ground_.height(m.x, m.y), m.y}; }
    int infoOpen() const { return info_; }
    std::string cardText(int topic) const { const Card k = cardFor(topic); std::string t = k.title + "|" + k.kind + "|" + k.text; for (const std::string& f : k.facts) t += "|" + f; return t; }
    bool cardFits(int topic, std::string& bad); // tests: no text missing, nothing past the edge
    glm::vec2 buttonPoint(int action) const;  // middle of a button on screen, in window points; negative if not there
    u8 placing() const { return placing_; }
    u8 planting() const { return planting_; } // which PlantKind; 0: none
    size_t toPlant() const { return seeds_.size(); } // squares still to be planted
    bool ownLiving = true;                    // off: someone else decides about plants, weather and water in the picture
    const std::vector<u8>& grassShown() const { return turf_; }
    const std::vector<Plant>& plantsShown() const { return plantsSeen_; } // as last seen from here
    u32 selectedBuilding() const { return building_; }
    bool told(const std::string& part) const { for (const Message& m : messages_) if (m.text.find(part) != std::string::npos) return true; return false; }
    float greenShare() const;                 // 0 to 1: how alive the planet looks
    int goal() const { return nextGoal(goals()); } // of the chapter; -1: none left
    std::string goalText() const { const auto all = goals(); const int i = nextGoal(all); return i < 0 ? "" : all[size_t(i)].text; }
    const std::string& chapterCard() const { return card_.title; } // empty: none is open
    float jettyBuried() const;                    // how far the ground comes through the deck of a jetty, at worst; below 0: nowhere
    size_t painted(int what) const { size_t n = 0; for (size_t i = size_t(what); i < town_.size(); i += 4) n += town_[i] > 128; return n; } // square metres: 0 trodden, 1 paved, 2 green, 3 burnt
    bool endFits() const { return endFits_; }
    const std::string& lastMessage() const { static const std::string none; return messages_.empty() ? none : messages_.back().text; }
    // Matches (match.cpp)
    Screen screen() const { return screen_; }
    const Setup& setup() const { return setup_; }
    void skip(int seconds);                   // game time without drawing: speed tests and pictures
    Rect mapFrame() const;                    // the same, or the tab that is left of it when it is folded away
    float barHeight() const { return 42 * uiScale(); }
    bool trayOpen() const;                    // the row of buildings
    int timesTold(const std::string& text) const { for (const Message& m : messages_) if (m.text == text) return m.times; return 0; }
    void say(std::string text, bool warn = false) { // the same news again only counts up
        Message m{word(std::move(text)), 0, warn};
        for (size_t i = 0; i < messages_.size(); i++) if (messages_[i].text == m.text) { m.times = messages_[i].times + 1; messages_.erase(messages_.begin() + std::ptrdiff_t(i)); break; }
        messages_.push_back(std::move(m));
        if (messages_.size() > 4) messages_.erase(messages_.begin());
    }
    bool panelOpen() const { return progress_; }
    bool panelsApart() const { // every panel inside the window, none over another
        for (size_t i = 0; i < panels_.size(); i++) {
            const Rect& p = panels_[i];
            if (p.x < -1 || p.y < -1 || p.x + p.w > size_.x + 1 || p.y + p.h > size_.y + 1) return false;
            for (size_t k = 0; k < i; k++) { const Rect& q = panels_[k]; if (p.x + p.w > q.x + 1 && q.x + q.w > p.x + 1 && p.y + p.h > q.y + 1 && q.y + q.h > p.y + 1) return false; }
        }
        return true;
    }
    bool onInterface(glm::vec2 p) const { return overPanel(p * density_); } // p in window points
    float cardRoom() const;
    Rect mapRect() const;                     // the small map, in pixels; w = 0 without a match
    glm::vec2 mapPoint(Vec2i p) const { const Rect m = mapRect(); return (glm::vec2(m.x, m.y) + toMetres(p) / 1024.f * m.w) / density_; } // on the small map, in window points
    const std::vector<Stream>& streams() const { return streams_; } // rivers and brooks as drawn
    const std::vector<Building>& shownBuildings() const { return shown_; }
    int roversShown() const { int n = 0; for (const View& v : views_) n += v.seen; return n; }
    // Menus, saved games and shared matches (menus.cpp, shared.cpp)
    std::string folder;                         // folder for saved games and settings; empty: nothing is kept
    Settings settings;
    void useHome(const std::string& dir);     // and apply the settings found there
    void keepSettings() const { if (!folder.empty()) (void)settings.save(folder + "/settings.ini"); }
    void refreshSaves() { saves_ = folder.empty() ? std::vector<SaveInfo>{} : listSaves(folder + "/saves"); if (together_) std::erase_if(saves_, [](const SaveInfo& s) { return !s.team; }); }
    bool hostSaved(const std::string& file, u16 port, bool here); // a saved shared game, for everybody to come back to
    bool saveGame(SaveKind kind);
    bool loadGame(const std::string& file);
    void leaveMatch();                        // keeps an automatic copy
    void host(u16 port = kPort, bool thisComputerOnly = false);
    void join(const std::string& address);
    void startShared() { press(StartShared); }
    const Session* net() const { return net_.get(); }
    u16 port() const { return port_; }
    int typing() const { return typing_; }    // a text field wants the keyboard
    const std::string& note() const { return note_; }
    u8 me() const { return me_; }
    bool playing() const { return playing_; }
    bool escMenu = false;                     // Escape opens the menu when there is nothing left to cancel
    bool shipStops = false;                   // the game waits at dawn, when the supply ship has landed
    bool dawnCard() const { return dawn_; }
    bool dawnShown() const { return dawn_ && card_.title.empty(); } // the card of a chapter goes first
    bool waits() const { return dawnStop_; }
    bool supplyHere() const { return supply_[me_ % 4].here; }
    glm::vec3 supplyAt() const { return supply_[me_ % 4].pos; }
    bool guideOn = false;                     // goals and chapters may be shown
    // The landing before a solo match (flight.cpp)
    bool landingOn = false;                   // the way to Mars may be offered
    bool autoFly = false;                     // tests and pictures: the computer steers
    void leaveNow(int part);                 // of a loaded game whose ship is ready. 0 the closing pictures, 1 the launch
    void flyNow(int part = 3);               // 0 story, 1 launch, 2 trip, 3 landing
    enum class VoyagePart { Story, Launch, Trip };
    bool flightPaused() const;
    int voyagePart() const { return voyage_ ? int(voyage_->part) : flight_ ? 3 : -1; }
    int voyagePage() const { return voyage_ ? voyage_->page : -1; }
    bool leaving() const { return voyage_ && voyage_->out; }
    const rf::Launch* launching() const { return voyage_ && voyage_->part == VoyagePart::Launch ? &voyage_->launch : nullptr; }
    const Trip* crossing() const { return voyage_ && voyage_->part == VoyagePart::Trip ? &voyage_->trip : nullptr; }
    const rf::Landing* flying() const;        // null when there is none
    float flightHeight() const;
    bool netHere = false;                     // tests: only this computer
    bool quit = false, showStats = false, showHelp = true, edgePan = true, toggleFullscreen = false;
    Updates* updates = nullptr;               // null: this copy cannot update itself
    Audio* audio = nullptr;                   // silent without one
    void setVolume(int v);                    // 0 off, 1 low, 2 full
    int volume() const { return volume_; }
    float simMs = 0, frameMs = 0, gpuFps = 0;
    size_t commandsSent = 0;

    std::vector<std::pair<glm::vec3, int>> planesAt() const; // where planes are now; 1 with people, 2 with cargo
private:
    struct View { // drawn state of one unit, eased between simulation steps
        glm::vec2 prev, cur, prevH, curH;
        glm::quat rot{1, 0, 0, 0};
        glm::vec3 pos{};
        float wheel = 0, dustDebt = 0;
        glm::vec2 trackAt{}; glm::vec3 trackL{}, trackR{}; bool trackOn = false;
        float trackV = 0;
        struct Person { float prev = 0, cur = 0, step = 0; glm::vec2 goal{}; u8 what = 0, look = 0; bool carrying = false; } crew[kCrew];
        bool truck = false; float tip = 0;    // tip: how far its bed is raised, 0 to 1
        float side = 1;                       // which side they get out on
        bool seen = true;                     // yours, or in sight
        i32 cargo = 0;                        // a frame ago, to hear it unloaded
        float height = 0, rotor = 0, winch = 0; glm::vec2 tilt{}; bool landed = false, holds = false; // drones; rotor and winch 0 to 1
    };
    static constexpr float kVapour = 2;       // added to the seed of a puff: white, not dust
    struct Puff { glm::vec3 pos, vel; float age, life, size, rot, spin, ground, seed, alpha; };
    struct Marker { glm::vec3 pos; float age; };
    void tickViews();
    void updateViews(float dt);
    void updateDust(float dt);
    bool isTruck(size_t i) const;
    void updateTruck(size_t i, float dt);
    glm::vec3 cargoSpot(const View& v) const;
    bool onStreet(glm::vec2 p) const;             // paved ground in a city: no wheel tracks
    void puff(glm::vec3 pos, glm::vec3 vel, float life, float size, float alpha, float ground);
    void ring(std::vector<DecalVertex>& out, glm::vec3 c, float radius, float width, glm::vec4 color, bool flat = false) const; // flat: at the height of c, not on the ground
    void buildUi(UiCanvas& ui, const RenderStats& st);
    void rightClick(glm::vec2 px);
    // people.cpp
    void tickCrew(size_t i);
    bool taken(glm::vec2 spot, const View::Person* self) const;
    void drawCrews(Renderer& r);
    // residents.cpp
    struct Resident {
        u32 home = 0, from = 0, to = 0, who = 0;  // from: where they are when indoors
        float wait = 0, along = 0, before = 0;    // seconds left indoors, 0 while out; metres walked
        Walk walk;
    };
    const Building* homeOf(u32 id) const;         // null unless finished homes stand there
    Door frontDoor(const Building& b, u32 who) const;
    void seeStreets();
    void leaveHome(Resident& r);
    void tickResidents();
    bool residentAt(const Resident& r, glm::vec2& p, glm::vec2& face, float& walked) const;
    void drawResidents(Renderer& r);
    void drawChildren(Renderer& r);
    int children_ = 0;
    std::vector<Resident> residents_;
    Streets streets_;
    u64 streetsFor_ = 0;
    u32 residentsBorn_ = 0;
    // boats.cpp
    struct Fleet { u32 marina = 0; Jetty jetty; Bay bay; std::vector<Boat> boats; }; // of one marina, also while it is being built
    bool lakeHere(glm::vec2 p) const;
    float lakeLevel(glm::vec2 p) const;
    Jetty jettyAt(Vec2i at, u8 type) const;
    const Fleet* fleetOf(u32 marina) const;
    glm::vec2 halfOf(const Building& b) const { return rf::halfOf(sim_.typeOf(b), b.turn); }
    int turnOf(const Building& b) const;          // marinas turn to the water by themselves
    void tickBoats();
    void drawJetty(std::vector<ModelDraw>& out, const Jetty& j, float slab, glm::vec3 color, bool plan) const;
    void drawBoats(Renderer& r);
    std::vector<Fleet> fleets_;
    u64 fleetsFor_ = 0;
    int jettyModel_ = -1, jettyHead_ = -1, boatModel_ = -1;
    // planes.cpp
    struct Flights { u32 airport = 0; Flightway way; }; // of one airport
    void tickPlanes();
    float flightTime(const Airfield& f, bool coming) const; // seconds since its plane was unloaded, or below 0 until the next one is
    void drawPlanes(Renderer& r);
    void initLaunch(const Renderer& r);
    void tickLaunch(float dt);                // frost smokes from the tanks
    void drawLaunch(Renderer& r);
    struct ShipLine { std::string who; uint32_t color; std::string text; };
    std::vector<ShipLine> shipLines() const;  // for its card: what has been given
    std::array<int, 6> rocketModel_{};
    int frostModel_ = -1, craneModel_ = -1, supplyModel_ = -1; int jibModel_ = -1, armsModel_ = -1;
    float frostDebt_ = 0;
    std::vector<Flights> flights_;
    u64 flightsFor_ = 0;
    int planeModel_ = -1, cargoModel_ = -1, propModel_ = -1;
    // drones.cpp
    float under(glm::vec2 p, bool landing);
    void tickDrone(size_t i);
    void updateDrone(size_t i, float dt);
    void drawDrones(Renderer& r);
    int dronesIn(const std::vector<UnitId>& ids) const { int n = 0; for (UnitId id : ids) if (const Unit* u = sim_.find(id)) n += sim_.flies(*u); return n; }
    void updateSky(float dt);
    void drawLamps(Renderer& r);
    void crewSpot(const View& v, const View::Person& c, glm::vec3& pos, glm::vec2& face) const;
    std::string colonyName(u8 p) const { return p == me_ ? "Your colony" : p < 4 && !names_[p].empty() ? names_[p] : kColony[p % 4]; }
    bool frozen() const { return !playing_ || ((screen_ != Screen::None || dawnStop_) && !net_); } // the match stands still
    // windows.cpp: the supply ship from Earth
    struct Supply { bool chosen = false, room = false, here = false; glm::vec2 at{}; glm::vec3 pos{}; float engine = 0, debt = 0; };
    std::array<Supply, 4> supply_;
    float dawnBottom_ = 0;
    bool dawn_ = false, dawnStop_ = false;    // its card is open; and the game waits for it
    std::string aheadText() const;
    std::string orderedText() const;
    std::string savedAge() const;
    void windowEvent(const Event& e);
    void order(u8 offer);
    void closeDawn();
    float drawWindow(UiCanvas& ui, float y);  // the card, or one line; returns the height used
    bool supplyTime(u8 player, float& t) const;
    bool supplySpot(u8 player, glm::vec2& at);
    void updateSupply(float dt);
    void drawSupply(Renderer& r);
    // flight.cpp
    struct Flight {
        rf::Landing ship;
        Approach way;
        float after = 0;                      // seconds since touchdown
        float dist = 0, dust = 0;
        bool paused = false, lowFuel = false;
        float fadeIn = 0;                     // seconds, after the trip
    };
    // voyage.cpp
    struct Voyage {
        VoyagePart part;
        int page;                             // of the story
        rf::Launch launch; Trip trip;
        float age = 0, after = 0;             // seconds in this part or page, and since its end
        float along = 30, dist = 0;           // camera: how far up the rocket it looks, and from where
        float dropped = 99, dropAxis = 0;     // the empty stage: seconds since, and where it pointed
        float smokeDebt = 0, crossed = 0;
        bool paused = false;
        // The ship that leaves Mars: out. low: it is still over the city, which is drawn as it is; higher up the picture is painted
        bool out = false, low = false;
        glm::vec3 pad{0, 3, 0};               // where the rocket stands
        float face = 0;                       // which way the camera looks at it
        u8 owner = 0;                         // of the site: its colour
    };
    void startVoyage(int part, bool out = false);
    void endVoyage();                         // back to the city
    float bestView(glm::vec3 pad, float turned) const;      // a side from which nothing hides the rocket
    glm::vec3 leaning(float a) const;         // which way the rocket points in the picture
    bool overCity() const { return voyage_ && voyage_->out && voyage_->low; }
    bool away() const { return flight_ || (voyage_ && !overCity()); } // the match is not in the picture
    void nextPart();
    void nextPage();
    void pressVoyage(int action);
    bool voyageKey(SDL_Scancode k);
    void updateVoyage(float dt);
    void filmVoyage(float dt);
    void drawVoyage(Renderer& r);
    void drawVoyageUi(UiCanvas& ui);
    glm::vec3 rocketAt() const;
    std::unique_ptr<Voyage> voyage_;
    VoyageRules voyageRules_;
    void startBeginning();                    // from where the settings say
    bool coming() const { return flight_ || (voyage_ && !voyage_->out); } // nobody is on Mars yet
    void startLanding();
    void finishLanding(bool clean);
    void pressLanding(int action);
    void pauseLanding();
    bool landingKey(SDL_Scancode k);

    void updateLanding(float dt);
    void filmFlight(float dt);
    void drawFlight(Renderer& r);
    void drawLanding(UiCanvas& ui);
    std::unique_ptr<Flight> flight_;
    LandingRules landingRules_;
    float arriving_ = 0;                      // seconds left of drawing back from the lander
    bool allSeen_ = false;                    // the fog was lifted for the flight
    // menus.cpp
    void restart(Sim s, const Bytes* view = nullptr);
    void toMain();
    void open(Screen s);
    void back();
    void pressMenu(int action);
    void drawMenu(UiCanvas& ui);
    void drawMenuButton(UiCanvas& ui, float x, float y, float s);
    void menuButton(UiCanvas& ui, Rect r, const std::string& text, int action, bool on, float size, bool usable = true);
    void textField(UiCanvas& ui, Rect r, const std::string& text, int action, bool active, float size);
    void typed(const std::string& t);
    Bytes writeView() const;
    void readView(const Bytes& b);
    // shared.cpp
    void updateNet(float dt);
    bool resumeShared();
    float netPace() const;
    bool turnHere();                          // orders of the next step are known
    void turnPlayed();
    void playAlone(const std::string& why);
    void drawWaiting(UiCanvas& ui);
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
    void drawRegions(UiCanvas& ui, float x, float y, float w, float s, int chosen, bool mine);
    void pickRegion(int i);
    void regionAdvice();
    void countOld();
    void matchEvent(const Event& e);
    bool handleScreen(const SDL_Event& e);
    void lookOnMap(glm::vec2 px);
    const Building* shown(u32 id) const { for (const Building& b : shown_) if (b.id == id) return &b; return nullptr; }
    const Building* partners(u32 id) const { const Building* b = sim_.team() ? sim_.findBuilding(id) : nullptr; return b && b->owner != me_ ? b : nullptr; }
    void sendSupplies(Resource kind);         // one rover's load, to the partner whose building is chosen
    std::vector<std::pair<UnitId, u32>> sent_; // rovers just told to go, and when: in a shared game an order takes a moment
    const Building* mine(u32 id) const { const Building* b = sim_.findBuilding(id); return b && b->owner == me_ ? b : nullptr; }
    // sounds.cpp
    float nearness(glm::vec3 p) const;
    void hear(Sound s, float volume, float pitch = 1);
    // neighbours.cpp
    std::string gainOf(const BuildingType& t, i32 pct) const;
    std::string likesOf(const BuildingType& t) const;
    std::string besideText(const Building& b) const;
    void updateFit(float dt);
    void placed(Vec2i at, u8 type, u8 turn);
    void drawFit(Renderer& r);
    void drawFitLabels(UiCanvas& ui);
    void startPractice();
    void endPractice();
    struct Glow { glm::vec2 from, to, half; float age; bool good; float top; std::string text; static constexpr float kLife = 2.4f; }; // with text: round one building
    std::vector<Glow> glows_;
    Fit fit_;                                 // of the place under the mouse
    std::map<u32, i32> fits_; bool fitsKnown_ = false; // what each building gained when last looked at
    bool practice_ = false;
    std::unique_ptr<GameData> rules_;         // the real ones, while practising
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
    Card cardFor(int topic) const;                // in the words of the time
    Card cardOf(int topic) const;
    void infoDot(UiCanvas& ui, float x, float y, int topic, float z = 1);
    void disc(UiCanvas& ui, glm::vec2 c, float radius, uint32_t color) const;
    void drawInfo(UiCanvas& ui);
    static int buildingIcon(const BuildingType& t);
    std::vector<std::string> factsOf(const BuildingType& t, i32 fit = 0, const Building* b = nullptr) const; // fit: percent more, thanks to neighbours
    std::vector<std::string> boatFacts(const Building& b) const;
    std::vector<std::string> flightFacts(const Building& b) const;
    int buttonAt(glm::vec2 p) const;          // 0: none
    // mars.cpp: what the ages change, and meteors
    void drawTown(Renderer& r);
    enum { Trodden, Paved, Green, Burnt };
    void paint(int what, glm::vec2 a, glm::vec2 b, glm::vec2 half, bool round, float k = 1); // ground of another kind, along a line from a to b
    bool meteorSeen() const { return sim_.meteorComing() && sim_.visible(me_, sim_.meteor().where); }
    void meteorEvent(const Event& e);
    void updateMeteors(float dt);
    void drawMeteors(Renderer& r);
    void drawMeteorLabel(UiCanvas& ui);
    bool storyOn() const { return guideOn && playing_ && sim_.isMatch() && !sim_.colony(me_).out; }
    std::vector<Goal> goals() const;          // of the chapter; none when there is no story
    void chapterBegins(int chapter);
    void milestone(Win how);                  // alone or in a team, what would win a match is a step on the way
    void milestones(bool tell);               // those reached by now; tell: with a card for each new one
    float drawGuide(UiCanvas& ui, float y);   // the next goal, or the card of a chapter; returns the height used
    float drawCard(UiCanvas& ui, float y);
    struct { std::string title, text, next; float age = 0; } card_;
    bool goalList_ = false;                   // all goals of the chapter are shown
    // garden.cpp: planting, the air meter, news of the climate
    void startPlanting(u8 kind);
    void nextPlant();
    bool plantTarget(Vec2i& at) const;        // the ground under the mouse while planting
    void beginField();                        // the mouse button goes down: a corner
    void followField();                       // to where the mouse is now
    void endField();                          // the button is let go: plant
    void sow();                               // hand on what was planted, a few orders at a time
    void sown(const Command& c);              // one of them has come back from the host
    void drawPlanting(Renderer& r);
    void plantGlyph(UiCanvas& ui, int kind, float x, float y, float size, float alpha) const;
    void drawGarden(UiCanvas& ui, float x, float y, float w);
    bool gardenShown() const;
    void cornerDot(UiCanvas& ui, const Rect& q, int topic, bool shown);
    u8 guideBuilding() const;
    float scoresHeight() const;
    std::string gardenHint() const;
    std::string plantNote(bool& bad) const;   // at the cursor
    std::string refusal(Placing p) const;
    std::string roadRefusal(Placing p) const;
    const Amounts& toolCost(u8 kind) const;   // of a square: a PlantKind, kLayRoad or kLiftRoad
    Placing canTool(u8 kind, Vec2i at) const;
    void climateEvent(const Event& e);
    Card climateCard(int topic) const;
    void seePlants();
    void drawLiving(Renderer& r);             // plants, clouds and rain, as seen from here
    float leafy(glm::vec2 at) const;          // 0..1: how overgrown the ground is
    // base.cpp
    void drawProgress(UiCanvas& ui);          // ages and research
    void initBase(const Renderer& r);
    struct Look { int model; float full, up; bool home; }; // what a building looks like now; up: 0..1, how much of it stands
    Look lookOf(const Building& b) const;
    float topOf(const Building& b) const { const Look l = lookOf(b); return sim_.typeOf(b).launch ? 12.f : l.full * l.up; } // of a launch site: its roofs, not the tower
    bool isHome(const BuildingType& t) const { return city_.open() && t.id == "dome"; }
    // modern.cpp: what the others turn into, and what they are called then
    static constexpr size_t kModernKinds = 7;
    static constexpr float kTipped = 0.8f;        // how far the bed of a truck tips up
    int modernOf(const BuildingType& t) const;    // -1: it stays as it is
    void initModern(const Renderer& r);
    float bodyOf(const Building& b) const;
    std::string nameOf(const BuildingType& t) const;
    bool pit(const Building& b) const { return b.deposit && !sim_.makes(b)[Ice]; } // an extractor that digs something else than ice
    bool done(const BuildingType& t) const;      // an atmosphere plant whose work is over
    std::string aboutOf(const BuildingType& t) const;
    std::string storyOf(const BuildingType& t) const;
    int iconOf(const BuildingType& t) const;
    std::string word(std::string s) const;        // "rover" is "truck" in a city, and so on
    void updateBase(float dt);
    void drawBase(Renderer& r);
    void buildBaseUi(UiCanvas& ui);
    float drawSiteCard(UiCanvas& ui);         // panel for a selected building or deposit; 0 if none is selected
    void startPlacing(u8 type);
    std::vector<u8> onOffer() const;          // building types of the menu, by age
    struct MenuKey { SDL_Scancode key; const char* label; };
    static constexpr MenuKey kMenuKeys[] = {{SDL_SCANCODE_1, "1"}, {SDL_SCANCODE_2, "2"}, {SDL_SCANCODE_3, "3"}, {SDL_SCANCODE_4, "4"}, {SDL_SCANCODE_5, "5"}, {SDL_SCANCODE_6, "6"}, {SDL_SCANCODE_7, "7"}, {SDL_SCANCODE_8, "8"}, {SDL_SCANCODE_9, "9"}, {SDL_SCANCODE_0, "0"},
        {SDL_SCANCODE_MINUS, "-"}, {SDL_SCANCODE_EQUALS, "="}, {SDL_SCANCODE_BACKSLASH, "\\"}, {SDL_SCANCODE_RIGHTBRACKET, "]"}, {SDL_SCANCODE_LEFTBRACKET, "["}, {SDL_SCANCODE_SEMICOLON, ";"}, {SDL_SCANCODE_APOSTROPHE, "'"}, {SDL_SCANCODE_COMMA, ","}};
    void chooseBuilding(size_t n) { const auto all = onOffer(); if (n && n <= all.size()) startPlacing(all[n - 1]); } // the n-th of the menu
    void placeHere(bool again);
    void press(int action);
    void readEvents();
    float baseHeight(const Building& b);
    u32 buildingUnder(glm::vec2 px) const;
    u32 depositUnder(glm::vec2 px) const;
    std::string workText(const Unit& u) const;
    void outline(std::vector<DecalVertex>& out, glm::vec2 c, glm::vec2 half, float width, glm::vec4 color) const;
    void strip(std::vector<DecalVertex>& out, glm::vec2 a, glm::vec2 b, float width, glm::vec4 color) const;
    void leftRelease(glm::vec2 px);
    bool mod(SDL_Keymod m) const { return (mods_ & m) != 0; }
    void toast(std::string s) { toast_ = word(std::move(s)); toastAge_ = 0; }
    float uiScale() const { const float k = std::max(density_, size_.y / 1080.f); return settings.large ? std::min(k * 1.25f, std::max(k, std::min(size_.x / 760, size_.y / 475))) : k; }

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
    struct Button { Rect r; int action; };
    Rect progressRect_{};                     // ages and research, while open
    float trayTop_ = 0;                       // where the row of buildings and its hints end
    struct Message { std::string text; float age; bool warn; int times = 1; float life() const { return warn ? 9.f : 7.f; } };
    std::vector<Button> buttons_;
    std::vector<Message> messages_;
    struct Held { std::string text; uint32_t color = 0; float until = 0; } held_[3]; // about oxygen, batteries and what new people wait for
    std::vector<int> buildingModel_;          // per building type
    std::vector<float> buildingTop_;
    City city_;
    std::array<int, City::kStyles> homeModel_{};
    std::array<float, City::kStyles> homeTop_{};
    std::array<int, kModernKinds> modernModel_{};
    std::array<float, kModernKinds> modernTop_{};
    std::vector<DecalVertex> roadLines_;
    int depositModel_[kResources]{}, loadModel_[kResources]{}, pipeModel_ = -1;
    int droneModel_ = -1, rotorModel_ = -1, cableModel_ = -1, hookModel_ = -1;
    std::map<u32, float> baseHeight_;
    std::vector<ModelDraw> pipes_, posts_;
    struct RoadTile { i32 square; int ways; u8 owner; };
    std::vector<RoadTile> roads_;             // those that have been seen
    u64 roadsFor_ = 0;
    void seeRoads();                          // again, when something has changed
    std::vector<glm::vec4> plantFree() const; // where no plants are drawn: buildings, pipes, roads, jetties, deposits
    std::vector<uint8_t> town_;               // worked out again when the town changes
    std::unordered_map<u32, u8> townAge_;     // of buildings, when last seen
    float greenShown_ = 0;
    std::vector<Plant> plantsSeen_;           // squares as last seen
    Grass grass_; std::vector<u8> turf_;      // wild grass: how good the ground is, and how well it grows now
    i32 grassAir_ = -1; WaterState grassWet_; // for which it was worked out
    bool growGrass();
    void drawWater(Renderer& r);
    const Renderer* drawnOn_ = nullptr;       // knows how deep the rivers have cut
    float bed(glm::vec2 q) const { return ground_.height(q.x, q.y) - (drawnOn_ ? drawnOn_->carved(q.x, q.y) : 0); } // the ground as drawn
    std::vector<Brook> brooks_; bool brooksFound_ = false; // above the springs of this map
    std::vector<Stream> streams_; u64 streamsFor_ = 0;     // as last drawn, and the buildings they had to give way to
    WaterState wetShown_; bool wetSent_ = false; float wetAge_ = 99; // what the picture was last given, and when
    u64 greenFor_ = 0, livingFor_ = 0;        // what was seen, and what the picture was last given
    float thunderSince_ = 99;                 // seconds since the last flash
    u8 planting_ = 0;                         // PlantKind being planted, or kLayRoad, kLiftRoad; 0 none
    bool stroke_ = false;                     // the button is held down
    Vec2i corner_, cornerTo_;                 // of the rectangle being dragged
    Field field_; u32 fieldAt_ = 0;           // what can be planted in it, and the step for which that was worked out
    struct Seed { u8 kind; i32 square; };
    std::vector<Seed> seeds_; u32 sownAt_ = 0; // still to be planted, and when the last orders went out
    size_t sownOut_ = 0;                      // in a shared match: so many of them, from the front, are on their way to the host
    u64 townFor_ = 0;
    Marker burst_{{}, 99};                    // the last strike
    bool endFits_ = true;                     // the words on the end screen stay inside it
    struct Bit { glm::vec3 pos, vel; glm::vec4 rot; float age, size; };
    std::vector<Bit> bits_;                   // stones thrown up by a meteor
    std::vector<glm::vec2> scorches_;
    float smokeDebt_ = 0;
    void clearMars() { townFor_ = 0; townAge_.clear(); bits_.clear(); scorches_.clear(); burst_.age = 99; falling_ = goalList_ = false; card_ = {}; greenShown_ = 0; plantsSeen_.clear(); grass_ = {}; turf_.clear(); grassAir_ = -1; greenFor_ = livingFor_ = 0; wetSent_ = brooksFound_ = false; brooks_.clear(); planting_ = 0; stroke_ = false; seeds_.clear(); sownOut_ = 0; cam_.shake = {}; }
    bool falling_ = false;                    // its sound has begun
    u64 pipesFor_ = 0;
    u8 placing_ = 0, turn_ = 0;               // building type being placed; 0 none
    bool keys2_ = false;                      // B pressed: number keys choose a building
    u32 building_ = 0, deposit_ = 0;          // selected
    u32 hoverBuilding_ = 0, hoverDeposit_ = 0;
    struct { Vec2i at{-1, -1}; u8 type = 0; Placing ok = Placing::Ok; float age = 9; u8 turn = 0; } check_;
    bool ghostOn_ = false, deep_ = false;     // deep_: only the full check found something wrong
    bool progress_ = false;                   // the panel of ages and research is open
    UiCanvas* canvas_ = nullptr;
    int info_ = 0;                            // the card that is open
    Rect infoRect_{}; size_t infoFirst_ = 0;  // where it is, and its first button
    // Matches
    SimConfig cfg_;
    Setup setup_;
    u8 me_ = 0;                               // which colony is played here
    std::array<std::string, 4> names_;        // of the other people
    bool playing_ = true;                     // false behind the main menu
    std::vector<Screen> behind_;              // where Back leads
    int typing_ = 0, page_ = 0, asked_ = -1;  // asked_: the save about to be deleted
    std::string note_;                        // a sentence on the menu
    std::vector<SaveInfo> saves_;
    bool together_ = false;                   // the list shows shared games, to go on with together
    Bytes openedView_;                        // of the saved game this computer hosts
    float sinceSave_ = 0; u32 savedAt_ = 0;
    std::unique_ptr<Session> net_;
    std::unique_ptr<Beacon> beacon_;
    std::unique_ptr<Finder> finder_;
    std::string ownAddress_;
    u16 port_ = kPort;
    u32 ticksLeft_ = 0;                       // steps left of the turn being played
    float sealIn_ = 0, stalled_ = 0;
    float stormDebt_ = 0;
    bool clearTracks_ = false, mapStale_ = true;
    Screen screen_ = Screen::None;
    std::vector<Building> shown_;             // yours, and rivals' as last seen
    std::vector<std::pair<i32, u32>> depositSeen_; // amount and extractor as last seen; -1: never
    std::vector<glm::vec2> fogNow_;           // eased: seen now, ever seen
    std::vector<uint8_t> fogPixels_, mapPixels_;
    std::vector<glm::vec3> mapBase_;
    bool fogDirty_ = true, mapDirty_ = true, fogSnap_ = true, mapDrag_ = false;
    float mapAge_ = 9;
    u32 warned_ = 0;                          // one bit for each warning given, from 16 for each milestone; the last: went on after the match was won
    Atmosphere air_;
    float skyTime_ = -1, stormShown_ = 0; bool skyStorm_ = false;
    std::string toast_; float toastAge_ = 99;
};
int runPlaytest(Renderer& r, u64 seed, const std::string& outDir, const std::string& assetDir, const std::string& dataDir, uint32_t w, uint32_t h, bool wayOnly = false); // wayOnly: just from Earth to Mars
} // namespace rf

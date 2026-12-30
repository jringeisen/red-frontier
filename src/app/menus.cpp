// The main menu, the menu during a match, saved games and settings.
#include "app/game.h"
#include <algorithm>
#include <cmath>
#include <filesystem>

namespace rf {
static const uint32_t kText = rgba(0xf6ece4), kDim = rgba(0xdacabf), kAccent = rgba(0x7dffd0), kWarn = rgba(0xffc861);
enum Typing { TName = 1, TAddress = 2 };
static std::string num(i64 v) { return std::to_string(v); }
static i64 nowMs() { SDL_Time t = 0; SDL_GetCurrentTime(&t); return i64(t / 1000000); }
static std::string dateText(i64 when) {
    static const char* const month[] = {"Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};
    SDL_DateTime d{};
    if (!SDL_TimeToDateTime(SDL_Time(when) * 1000000, &d, true)) return "";
    return num(d.day) + " " + month[std::clamp(d.month - 1, 0, 11)] + ", " + num(d.hour) + (d.minute < 10 ? ":0" : ":") + num(d.minute);
}

// ---- saved games -----------------------------------------------------------------------------
Bytes Game::writeView() const {
    Writer w;
    w.put(me_);
    for (float v : {cam_.focus.x, cam_.focus.y, cam_.dist, cam_.yaw}) w.put(i32(std::lround(v * 1000)));
    w.put(warned_); w.put(u8(setup_.level));
    for (const auto& g : sel_.groups()) { std::vector<UnitId> ids = g; each(w, ids, 4000, [](Writer& a, UnitId& id) { a(id); }); }
    std::vector<Building> known;
    for (const Building& b : shown_) if (b.owner != me_) known.push_back(b);
    each(w, known, 4000, [](Writer& a, Building& b) { archive(a, b); });
    auto seen = depositSeen_;
    each(w, seen, 20000, [](Writer& a, std::pair<i32, u32>& d) { a(d.first); a(d.second); });
    std::vector<std::string> who(names_.begin(), names_.begin() + std::ptrdiff_t(std::min<size_t>(4, sim_.players())));
    who[me_] = cleanName(settings.name);
    each(w, who, 4, [](Writer& a, std::string& s) { a(s); });
    return std::move(w.out);
}
static std::vector<std::string> readNames(Reader& r) { // versions before did not write them
    std::vector<std::string> v;
    if (!r.in.empty()) each(r, v, 4, [](Reader& a, std::string& s) { a(s); if (!s.empty()) s = cleanName(s); });
    return v;
}
static std::vector<std::string> namesIn(const Bytes& view, u8& me) { // without opening the match
    Reader r{view};
    r(me);
    for (int i = 0; i < 4; i++) (void)r.get<i32>();
    (void)r.get<u32>(); (void)r.get<u8>();
    for (int n = 0; n < 10; n++) { std::vector<UnitId> ids; each(r, ids, 4000, [](Reader& a, UnitId& id) { a(id); }); }
    std::vector<Building> known; each(r, known, 4000, [](Reader& a, Building& b) { archive(a, b); });
    std::vector<std::pair<i32, u32>> seen; each(r, seen, 20000, [](Reader& a, std::pair<i32, u32>& d) { a(d.first); a(d.second); });
    return readNames(r);
}
void Game::readView(const Bytes& b) { // after sim_ has been replaced; throws when it does not fit
    Reader r{b};
    const u8 me = r.get<u8>();
    if (me >= sim_.players()) throw std::runtime_error("bad data");
    me_ = me;
    float v[4]; for (float& f : v) f = float(r.get<i32>()) / 1000;
    cam_.lookAt(glm::clamp(glm::vec2(v[0], v[1]), glm::vec2(0), glm::vec2(1024)), std::clamp(v[2], Camera::kMinDist, Camera::kMaxDist), v[3]);
    r(warned_);
    setup_.level = std::min<i32>(r.get<u8>(), i32(sim_.data().match.levels.size()) - 1);
    for (size_t n = 0; n < 10; n++) { std::vector<UnitId> ids; each(r, ids, 4000, [](Reader& a, UnitId& id) { a(id); }); sel_.setGroup(n, std::move(ids)); }
    each(r, shown_, 4000, [&](Reader& a, Building& o) { archive(a, o); if (o.owner >= sim_.players() || o.type >= sim_.data().buildings.size() || o.pos.x < 0 || o.pos.y < 0 || o.pos.x >= kWorldSize || o.pos.y >= kWorldSize) throw std::runtime_error("bad data"); });
    each(r, depositSeen_, 20000, [](Reader& a, std::pair<i32, u32>& d) { a(d.first); a(d.second); });
    const auto who = readNames(r);
    if (!net_) for (size_t i = 0; i < who.size(); i++) if (i != me_) names_[i] = who[i]; // shared: the lobby knows better
}
bool Game::saveGame(SaveKind kind) {
    sinceSave_ = 0;
    if (folder.empty() || !playing_ || !sim_.isMatch()) return false;
    try {
        SaveFile f;
        const Colony& c = sim_.colony(me_);
        f.info = {kind, nowMs(), sim_.seed(), sim_.tick(), u8(sim_.players()), c.people, savedAge(), {}};
        f.rules = sim_.data().digest(false);
        f.sim = sim_.save(); f.view = writeView();
        writeSave(savePath(folder + "/saves", kind, f.info.when), f);
        savedAt_ = sim_.tick();
        if (kind != SaveKind::Automatic && screen_ == Screen::None) toast("Game saved");
        return true;
    } catch (const std::runtime_error& e) { say(e.what(), true); return false; }
}
bool Game::loadGame(const std::string& file) {
    try {
        const SaveFile f = readSave(file);
        if (!sim_.data().opens(f.rules)) throw std::runtime_error("That game was saved by another version");
        Sim s = [&] { try { return Sim::load(GameData(sim_.data()), f.sim); } catch (const std::runtime_error&) { throw std::runtime_error("The saved game cannot be read"); } }();
        if (!s.isMatch()) throw std::runtime_error("The saved game cannot be read");
        leaveMatch();
        const Bytes view = f.view;
        cfg_.seed = setup_.seed = s.seed(); cfg_.humans = 1; cfg_.rivals = setup_.rivals = i32(s.players()) - 1; cfg_.region = s.region(); setup_.region = s.region();
        names_ = {}; me_ = 0;
        try { restart(std::move(s), &view); } catch (const std::runtime_error&) { restart(Sim::load(GameData(sim_.data()), f.sim)); } // the match itself is sound
        playing_ = true;
        // Someone who played along is not here now
        for (u8 p = 0; p < sim_.players(); p++) if (p != me_ && !sim_.computer(p)) { Command c; c.type = CommandType::Handover; c.tick = sim_.tick(); c.player = p; c.building = u8(setup_.level); sim_.queue(c); }
        note_.clear();
        toast("Game loaded");
        if (sim_.contest() && sim_.result().how != Win::None && !(warned_ >> 31)) screen_ = Screen::End; // unless they had chosen to go on
        return true;
    } catch (const std::runtime_error& e) { note_ = e.what(); return false; }
}
bool Game::hostSaved(const std::string& file, u16 port, bool here) {
    try {
        SaveFile f = readSave(file);
        if (!sim_.data().opens(f.rules)) throw std::runtime_error("That game was saved by another version");
        KeptGame k;
        try {
            const Sim s = Sim::load(GameData(sim_.data()), f.sim);
            if (!s.team()) throw std::runtime_error("alone");
            k.names = namesIn(f.view, k.mine);
            k.names.resize(s.players());
            if (k.mine >= s.players()) throw std::runtime_error("bad data");
            k.tick = s.tick(); k.seed = s.seed();
        } catch (const std::runtime_error&) { throw std::runtime_error("The saved game cannot be read"); }
        k.names[k.mine] = cleanName(settings.name);
        k.sim = std::move(f.sim);
        host(port, here);
        if (!net_) return false;
        openedView_ = std::move(f.view);
        net_->resume(std::move(k));
        return true;
    } catch (const std::runtime_error& e) { note_ = e.what(); return false; }
}
void Game::leaveMatch() {
    if (playing_ && sim_.isMatch() && sim_.tick() > savedAt_ + 20 * kTicksPerSecond && !sim_.colony(me_).out) (void)saveGame(SaveKind::Automatic);
    net_.reset(); beacon_.reset(); ticksLeft_ = 0;
}
void Game::toMain() {
    together_ = false;
    leaveMatch();
    endPractice();
    begin();
    playing_ = false; screen_ = Screen::Main;
    refreshSaves();
}
void Game::useHome(const std::string& dir) {
    folder = dir;
    settings.load(folder + "/settings.ini");
    edgePan = settings.edgeScroll;
    setVolume(settings.volume);
    if (!settings.counted) countOld();
}
// Cities and launches in games saved before there were regions
void Game::countOld() {
    settings.counted = true;
    for (const SaveInfo& i : listSaves(folder + "/saves")) if (i.age.starts_with("City") || i.age.starts_with("Space")) {
        try {
            const SaveFile f = readSave(i.file);
            if (!sim_.data().opens(f.rules)) continue;
            const Sim s = Sim::load(GameData(sim_.data()), f.sim);
            const size_t me = f.view.empty() ? 0 : std::min<size_t>(f.view[0], s.players() - 1);
            settings.reach(s.region(), false);
            if (s.colony(u8(me)).gone) settings.reach(s.region(), true);
        } catch (const std::runtime_error&) {} // it stays where it is
    }
    keepSettings();
}

// ---- finding the way ----------------------------------------------------------------------------
void Game::open(Screen s) {
    behind_.push_back(screen_);
    screen_ = s;
    typing_ = 0; page_ = 0; asked_ = -1; note_.clear();
    placing_ = 0; keys2_ = false; leftDown_ = dragging_ = mapDrag_ = middleDown_ = false; keys_.clear();
    if (s == Screen::Load || s == Screen::Main) refreshSaves();
    if (s == Screen::Shared) finder_ = std::make_unique<Finder>();
}
void Game::back() {
    if (screen_ == Screen::Lobby || screen_ == Screen::Shared) { net_.reset(); beacon_.reset(); }
    finder_.reset();
    screen_ = behind_.empty() ? (playing_ ? Screen::None : Screen::Main) : behind_.back();
    if (!behind_.empty()) behind_.pop_back();
    if (together_ && screen_ != Screen::Load) { together_ = false; refreshSaves(); }
    if (screen_ == Screen::Shared) finder_ = std::make_unique<Finder>();
    typing_ = 0; asked_ = -1; note_.clear();
}
void Game::pressMenu(int a) {
    if (a != SlotDeleteYes && !(a >= SlotDelete && a < SlotDelete + 10)) asked_ = -1;
    if (a >= Slot && a < Slot + 10) { const size_t i = size_t(page_ * 6 + a - Slot); if (i < saves_.size()) (void)(together_ ? hostSaved(saves_[i].file, kPort, netHere) : loadGame(saves_[i].file)); return; }
    if (a >= Seat0 && a < Seat0 + 4 && net_) { net_->choose(u8(a - Seat0)); return; }
    if (a >= SlotDelete && a < SlotDelete + 10) { asked_ = page_ * 6 + a - SlotDelete; return; }
    if (a >= SetVolume && a < SetVolume + 3) { setVolume(a - SetVolume); settings.volume = volume_; keepSettings(); return; }
    if (a == SetLarge || a == SetLarge + 1) { settings.large = a != SetLarge; keepSettings(); return; }
    if (a == SetLow || a == SetLow + 1) { settings.low = a != SetLow; keepSettings(); return; }
    if (a >= Computers && a < Computers + 4 && net_) { MatchSetup s = net_->setup(); s.computers = u8(a - Computers); net_->change(s); return; }
    if (a >= FoundGame && finder_ && size_t(a - FoundGame) < finder_->games().size()) { join(finder_->games()[size_t(a - FoundGame)].address); return; }
    switch (a) {
    case OpenMenu: if ((sim_.isMatch() || escMenu) && screen_ == Screen::None) open(Screen::Pause); break;
    case Resume: screen_ = Screen::None; behind_.clear(); break;
    case NewGame: open(Screen::Start); break;
    case Continue: if (saves_.empty()) refreshSaves(); if (!saves_.empty()) (void)loadGame(saves_[0].file); break;
    case SharedGame: open(Screen::Shared); break;
    case Practice: startPractice(); break;
    case LoadList: together_ = false; open(Screen::Load); break;
    case KeptShared: together_ = true; open(Screen::Load); break;
    case OpenSettings: open(Screen::Settings); break;
    case SaveNow: if (saveGame(SaveKind::Own)) note_ = "Saved"; else note_ = "The game could not be saved"; break;
    case QuickSave: if (!saveGame(SaveKind::Quick)) toast("Nothing was saved"); break;
    case ToMain: toMain(); break;
    case HostGame: host(kPort, netHere); break;
    case JoinGame: join(settings.address); break;
    case TypeName: typing_ = TName; break;
    case TypeAddress: typing_ = TAddress; break;
    case StartShared:
        if (net_ && net_->hosting() && net_->people().size() > 1) {
            const MatchSetup& m = net_->setup();
            if (m.kept) { note_.clear(); net_->begin(); break; }
            SimConfig c = cfg_;
            c.seed = m.seed; c.humans = i32(net_->people().size()); c.team = true; c.rivals = c.humans + m.computers - 1; c.level = m.level; c.region = m.region;
            const size_t room = Sim(GameData(sim_.data()), c).players(); // a rare map has fewer good landing places
            if (room < net_->people().size()) note_ = "Map " + num(i64(m.seed)) + " has room for only " + num(i64(room)) + ". Choose another map";
            else { note_.clear(); net_->begin(); }
        }
        break;
    case PageBack: page_ = std::max(0, page_ - 1); break;
    case PageOn: if (size_t(page_ + 1) * 6 < saves_.size()) page_++; break;
    case ScrollEdge: settings.edgeScroll = edgePan = !edgePan; keepSettings(); break;
    case FullScreen: toggleFullscreen = true; break;
    case DeleteNo: break;
    case CheckUpdates: if (updates) updates->check(); break;
    case AutoUpdates: if (updates) updates->setAutomatic(!updates->automatic()); break;
    case SlotDeleteYes:
        if (asked_ >= 0 && size_t(asked_) < saves_.size()) {
            std::error_code ec;
            const std::string& p = saves_[size_t(asked_)].file;
            std::filesystem::remove(std::filesystem::path(std::u8string(p.begin(), p.end())), ec);
            refreshSaves();
            while (page_ && size_t(page_) * 6 >= saves_.size()) page_--;
        }
        asked_ = -1;
        break;
    default: break;
    }
}
void Game::typed(const std::string& t) {
    std::string& s = typing_ == TName ? settings.name : settings.address;
    const size_t most = typing_ == TName ? 14 : 40;
    for (char c : t) if (c >= 32 && c < 127 && s.size() < most) s += c; // the letters the game can draw
}
bool Game::handleScreen(const SDL_Event& e) { // true: dealt with here
    switch (e.type) {
    case SDL_EVENT_MOUSE_BUTTON_DOWN:
        mouse_ = glm::vec2(e.button.x, e.button.y) * density_;
        if (e.button.button == SDL_BUTTON_LEFT) {
            if (typing_) { typing_ = 0; keepSettings(); }
            if (const int hit = buttonAt(mouse_)) press(hit);
        }
        return true;
    case SDL_EVENT_MOUSE_WHEEL:
        if (screen_ == Screen::Load && e.wheel.y != 0) pressMenu(e.wheel.y > 0 ? PageBack : PageOn);
        return true;
    case SDL_EVENT_TEXT_INPUT: if (typing_ && e.text.text) typed(e.text.text); return true;
    case SDL_EVENT_KEY_DOWN: {
        mods_ = e.key.mod;
        const SDL_Scancode k = e.key.scancode;
        const bool cmd = mod(SDL_KMOD_CTRL) || mod(SDL_KMOD_GUI);
        if (cmd && k == SDL_SCANCODE_Q) { quit = true; return true; }
        if (typing_) {
            std::string& s = typing_ == TName ? settings.name : settings.address;
            if (k == SDL_SCANCODE_BACKSPACE && !s.empty()) s.pop_back();
            if (cmd && k == SDL_SCANCODE_V) if (char* c = SDL_GetClipboardText()) { typed(c); SDL_free(c); }
            if (k == SDL_SCANCODE_ESCAPE || k == SDL_SCANCODE_RETURN || k == SDL_SCANCODE_TAB) {
                const int was = typing_;
                typing_ = k == SDL_SCANCODE_TAB ? (was == TName ? TAddress : TName) : 0;
                keepSettings();
                if (k == SDL_SCANCODE_RETURN && was == TAddress && !s.empty()) press(JoinGame);
            }
            return true;
        }
        if (screen_ == Screen::Landing && !cmd && !e.key.repeat) keys_.insert(k);
        if (e.key.repeat) return true;
        if (voyage_ && voyageKey(k)) return true;
        if (screen_ == Screen::Landing && flight_ && landingKey(k)) return true;
        if (k == SDL_SCANCODE_F || k == SDL_SCANCODE_F11) toggleFullscreen = true;
        if (k == SDL_SCANCODE_M) press(Volume);
        if (k == SDL_SCANCODE_RETURN && screen_ == Screen::Start) press(Begin);
        if (k == SDL_SCANCODE_RETURN && screen_ == Screen::Lobby) press(StartShared);
        if (k == SDL_SCANCODE_F10 && screen_ == Screen::Pause) press(Resume);
        if (k == SDL_SCANCODE_ESCAPE) {
            if (asked_ >= 0) asked_ = -1;
            else if (screen_ == Screen::End) press(KeepPlaying);
            else if (screen_ == Screen::Pause) press(Resume);
            else if (screen_ != Screen::Main && screen_ != Screen::Landing) press(Back);
        }
        return true;
    }
    default: return false;
    }
}

// ---- drawing ------------------------------------------------------------------------------------
void Game::menuButton(UiCanvas& ui, Rect r, const std::string& t, int action, bool on, float size, bool usable) {
    const float s = r.h / 40;
    const bool over = usable && mouse_.x >= r.x && mouse_.x < r.x + r.w && mouse_.y >= r.y && mouse_.y < r.y + r.h;
    ui.button(r.x, r.y, r.w, r.h, s, on ? rgba(0x1f7a62, usable ? 0.96f : 0.45f) : rgba(0xffffff, usable ? 0.09f : 0.04f), over);
    ui.text(r.x + (r.w - ui.textWidth(size, t)) / 2, r.y + (r.h - size * 1.25f) / 2, size, usable || on ? kText : rgba(0xcdb9ab, 0.4f), t);
    if (usable) buttons_.push_back({r, action});
}
void Game::textField(UiCanvas& ui, Rect r, const std::string& t, int action, bool active, float size) {
    ui.rect(r.x, r.y, r.w, r.h, rgba(0x000000, 0.45f));
    ui.frame(r.x, r.y, r.w, r.h, std::max(1.f, size * 0.09f), active ? kAccent : rgba(0xcdb9ab, 0.4f));
    size_t from = 0;
    while (from < t.size() && ui.textWidth(size, t.substr(from)) > r.w - 1.4f * size) from++; // the end stays in view
    const float w = ui.text(r.x + size * 0.6f, r.y + (r.h - size * 1.25f) / 2, size, kText, t.substr(from));
    if (active && std::fmod(time_, 1.f) < 0.6f) ui.rect(r.x + size * 0.65f + w, r.y + r.h * 0.22f, std::max(1.f, size * 0.1f), r.h * 0.56f, kAccent);
    buttons_.push_back({r, action});
}
void Game::drawMenuButton(UiCanvas& ui, float x, float y, float s) { // three bars; x, y: middle
    if (!sim_.isMatch() && !escMenu) return;
    const bool over = std::abs(mouse_.x - x) < 17 * s && std::abs(mouse_.y - y) < 22 * s;
    for (int i = -1; i <= 1; i++) ui.rect(x - 9 * s, y + float(i) * 6.5f * s - 1.4f * s, 18 * s, 2.8f * s, rgba(over ? 0x7dffd0 : 0xf6ece4));
    buttons_.push_back({{x - 17 * s, y - 22 * s, 34 * s, 44 * s}, OpenMenu});
}
void Game::drawMenu(UiCanvas& ui) {
    const bool list = screen_ == Screen::Load, set = screen_ == Screen::Settings, small = screen_ == Screen::Main || screen_ == Screen::Pause;
    const float hh = screen_ == Screen::Main ? 478.f : small ? 430.f : list ? 440.f : set ? (updates ? 502.f : 446.f) : screen_ == Screen::Lobby ? 562.f : 450.f, ww = small ? 380.f : 620.f;
    const float s = std::min(uiScale(), std::min(size_.x / (ww + 30), size_.y / (hh + 20))), w = ww * s, h = hh * s, in = 26 * s;
    const float x = screen_ == Screen::Main ? std::min(size_.x * 0.08f, size_.x - w - 10 * s) : (size_.x - w) / 2, y = (size_.y - h) / 2;
    buttons_.clear(); infoRect_ = {};
    panels_.push_back({0, 0, size_.x, size_.y});
    if (screen_ == Screen::Main) ui.fade(0, 0, std::min(size_.x, 760 * s), size_.y, rgba(0x080504, 0.72f), rgba(0x080504, 0));
    else ui.rect(0, 0, size_.x, size_.y, rgba(0x080504, 0.5f));
    ui.panel(x, y, w, h, s, 0.97f, rgba(0xe08a50));
    const auto title = [&](const char* t) { ui.text(x + in, y + 20 * s, 28 * s, kText, t); };
    const auto label = [&](float at, const std::string& t) { ui.text(x + in, y + at * s, 15 * s, kDim, t); };
    const float full = w - 2 * in;
    if (screen_ == Screen::Main) {
        ui.text(x + in, y + 20 * s, 36 * s, kText, "Red Frontier");
        ui.text(x + in, y + 68 * s, 15 * s, kDim, "Build a colony on Mars");
        drawSpeaker(ui, x + w - in - 10 * s, y + 42 * s, s);
        const bool any = !folder.empty();
        const size_t comma = saves_.empty() ? std::string::npos : saves_[0].age.find(','); // "City, window 5, cold spell"
        const struct { std::string t; int a; } rows[] = {{comma == std::string::npos ? "Continue" : "Continue: " + saves_[0].age.substr(comma + 2), Continue}, {"New game", NewGame}, {"Play with others", SharedGame}, {"Practice placing", Practice}, {"Load game", LoadList}, {"Settings", OpenSettings}, {"Quit", Leave}};
        for (int i = 0; i < 7; i++) menuButton(ui, {x + in, y + (106 + float(i) * 48) * s, full, 40 * s}, rows[i].t, rows[i].a, any ? i == 0 && !saves_.empty() : i == 1, 17 * s, i != 0 || !saves_.empty());
        if (!note_.empty()) ui.text(x + in, y + 448 * s, 13.5f * s, kWarn, note_);
        else {
            ui.text(x + in, y + 448 * s, 13.5f * s, kDim, "Version " RF_VERSION);
            if (updates) menuButton(ui, {x + in + full - 150 * s, y + 442 * s, 150 * s, 27 * s}, "Check for updates", CheckUpdates, false, 13.5f * s);
        }
    } else if (screen_ == Screen::Pause) {
        const bool match = sim_.isMatch(); // otherwise a ready-made base, which cannot be saved
        title(net_ ? "Menu" : practice_ ? "Practice" : "Paused");
        label(56, net_ ? "The match goes on while this is open" : "Map " + num(i64(sim_.seed())) + ", " + num(sim_.tick() / (60 * kTicksPerSecond)) + " min played");
        const struct { const char* t; int a; } rows[] = {{"Go on playing", Resume}, {net_ ? "Save a copy" : "Save game", SaveNow}, {"Load game", LoadList}, {"Settings", OpenSettings}, {net_ ? "Leave the match" : "Main menu", ToMain}, {"Quit", Leave}};
        for (int i = 0; i < 6; i++) menuButton(ui, {x + in, y + (88 + float(i) * 48) * s, full, 40 * s}, rows[i].t, rows[i].a, i == 0, 17 * s, i == 1 ? match && !folder.empty() : i == 2 ? match && !net_ : i != 4 || match || practice_);
        if (!match) ui.text(x + in, y + 388 * s, 13.5f * s, kDim, practice_ ? "Place freely for as long as you like: nothing is kept" : "A base to look around in: nothing is kept");
        else ui.text(x + in, y + 388 * s, 13.5f * s, note_.empty() ? kDim : note_ == "Saved" ? kAccent : kWarn, note_.empty() ? folder.empty() ? "" : "A copy is kept every 5 minutes and when you leave" : note_);
    } else if (list) {
        title(together_ ? "Continue together" : "Load game");
        if (saves_.empty()) label(90, together_ ? "No shared game saved yet. A copy is kept every 5 minutes and when you leave one" : "Nothing saved yet. During a match: the menu, or F5");
        for (int i = 0; i < 6 && size_t(page_ * 6 + i) < saves_.size(); i++) {
            const SaveInfo& f = saves_[size_t(page_ * 6 + i)];
            const Rect r{x + in, y + (68 + float(i) * 50) * s, full - 46 * s, 44 * s};
            const bool ask = asked_ == page_ * 6 + i, over = !ask && mouse_.x >= r.x && mouse_.x < r.x + r.w && mouse_.y >= r.y && mouse_.y < r.y + r.h;
            ui.button(r.x, r.y, ask ? full : r.w, r.h, s, rgba(ask ? 0xff6a55 : 0xffffff, ask ? 0.20f : 0.09f), over);
            if (ask) {
                ui.text(r.x + 12 * s, r.y + 12 * s, 16 * s, kText, "Delete this saved game for good?");
                menuButton(ui, {x + in + full - 176 * s, r.y + 6 * s, 80 * s, 32 * s}, "Delete", SlotDeleteYes, false, 14.5f * s);
                menuButton(ui, {x + in + full - 88 * s, r.y + 6 * s, 80 * s, 32 * s}, "Keep", DeleteNo, true, 14.5f * s);
                continue;
            }
            buttons_.push_back({r, Slot + i});
            ui.text(r.x + 12 * s, r.y + 4 * s, 16 * s, kText, "Map " + num(i64(f.seed)) + ", " + f.age.substr(0, f.age.find(',')) + " age");
            ui.text(r.x + 12 * s, r.y + 24 * s, 13 * s, kDim, num(f.tick / (60 * kTicksPerSecond)) + " min played, " + num(f.people) + " people, " + (f.team ? num(f.players) + " settlements together" : f.players > 1 ? num(f.players) + " colonies" : "one colony"));
            const std::string when = dateText(f.when), kind = f.kind == SaveKind::Automatic ? "Automatic" : f.kind == SaveKind::Quick ? "Quick save (F5)" : "";
            ui.text(r.x + r.w - 12 * s - ui.textWidth(14 * s, when), r.y + (kind.empty() ? 13 : 5) * s, 14 * s, kText, when);
            ui.text(r.x + r.w - 12 * s - ui.textWidth(12.5f * s, kind), r.y + 24 * s, 12.5f * s, kDim, kind);
            const Rect d{x + in + full - 40 * s, r.y, 40 * s, 44 * s};
            menuButton(ui, d, "", SlotDelete + i, false, 14 * s);
            for (float k : {-1.f, 1.f}) ui.line({d.x + d.w / 2 - 6 * s, d.y + d.h / 2 - 6 * s * k}, {d.x + d.w / 2 + 6 * s, d.y + d.h / 2 + 6 * s * k}, 2 * s, kDim);
        }
        const float by = y + h - 58 * s;
        menuButton(ui, {x + in, by, 130 * s, 38 * s}, "Back", Back, false, 16 * s);
        if (!note_.empty()) ui.text(x + in + 146 * s, by + 10 * s, 14.5f * s, kWarn, note_);
        else if (saves_.size() > 6) {
            const std::string p = num(page_ + 1) + " / " + num(i64(saves_.size() + 5) / 6);
            menuButton(ui, {x + in + full - 190 * s, by, 44 * s, 38 * s}, "<", PageBack, false, 16 * s, page_ > 0);
            ui.text(x + in + full - 95 * s - ui.textWidth(15 * s, p) / 2, by + 9 * s, 15 * s, kDim, p);
            menuButton(ui, {x + in + full - 44 * s, by, 44 * s, 38 * s}, ">", PageOn, false, 16 * s, size_t(page_ + 1) * 6 < saves_.size());
        }
    } else if (set) {
        title("Settings");
        const float half = x + in + 210 * s, room = full - 210 * s, g = 8 * s;
        static const char* const loud[3] = {"Off", "Low", "Full"};
        label(88, "Sound (M)");
        for (int i = 0; i < 3; i++) menuButton(ui, {half + float(i) * (room + g) / 3, y + 78 * s, (room + g) / 3 - g, 38 * s}, loud[i], SetVolume + i, volume_ == i, 16 * s);
        label(144, "Size of the interface");
        for (int i = 0; i < 2; i++) menuButton(ui, {half + float(i) * (room + g) / 2, y + 134 * s, (room + g) / 2 - g, 38 * s}, i ? "Large" : "Normal", SetLarge + i, settings.large == (i == 1), 16 * s);
        label(200, "Graphics");
        for (int i = 0; i < 2; i++) menuButton(ui, {half + float(i) * (room + g) / 2, y + 190 * s, (room + g) / 2 - g, 38 * s}, i ? "Low, faster" : "High", SetLow + i, settings.low == (i == 1), 16 * s);
        label(256, "Full screen (F)");
        menuButton(ui, {half, y + 246 * s, (room + g) / 2 - g, 38 * s}, settings.fullscreen ? "On" : "Off", FullScreen, settings.fullscreen, 16 * s);
        label(312, "Move at the screen's edge");
        menuButton(ui, {half, y + 302 * s, (room + g) / 2 - g, 38 * s}, edgePan ? "On" : "Off", ScrollEdge, edgePan, 16 * s);
        if (updates) {
            label(368, "Look for new versions");
            menuButton(ui, {half, y + 358 * s, (room + g) / 2 - g, 38 * s}, updates->automatic() ? "On" : "Off", AutoUpdates, updates->automatic(), 16 * s);
        }
        menuButton(ui, {x + in, y + h - 58 * s, 130 * s, 38 * s}, "Back", Back, true, 16 * s);
        if (settings.large && uiScale() < std::max(density_, size_.y / 1080.f) * 1.24f) ui.text(x + in + 146 * s, y + h - 48 * s, 13.5f * s, kDim, "Limited by the size of this window");
    } else if (screen_ == Screen::Shared) {
        title("Play with others");
        label(64, "2 to 4 people settle Mars together, each on their own computer. Computers can fill in.");
        label(102, "Your name");
        textField(ui, {x + in + 130 * s, y + 94 * s, 220 * s, 34 * s}, settings.name, TypeName, typing_ == TName, 16 * s);
        menuButton(ui, {x + in + 366 * s, y + 94 * s, full - 366 * s, 34 * s}, "Host a game", HostGame, true, 16 * s);
        menuButton(ui, {x + in + 366 * s, y + 136 * s, full - 366 * s, 34 * s}, "Continue a game", KeptShared, false, 16 * s, !folder.empty());
        label(150, "Games on this network");
        const auto games = finder_ ? finder_->games() : std::vector<Found>{};
        if (games.empty()) ui.text(x + in, y + 182 * s, 15 * s, rgba(0xcdb9ab, 0.6f), "Looking for games" + std::string(size_t(std::fmod(time_ * 2, 4.f)), '.'));
        for (size_t i = 0; i < games.size() && i < 4; i++) menuButton(ui, {x + in, y + (176 + float(i) * 38) * s, full, 34 * s}, games[i].name + "'s game: " + num(games[i].players) + (games[i].players == 1 ? " person" : " people") + ", at " + games[i].address, FoundGame + int(i), true, 15 * s);
        label(344, "Or its address");
        textField(ui, {x + in + 130 * s, y + 336 * s, 220 * s, 34 * s}, settings.address, TypeAddress, typing_ == TAddress, 16 * s);
        menuButton(ui, {x + in + 366 * s, y + 336 * s, full - 366 * s, 34 * s}, net_ ? "Connecting..." : "Join", JoinGame, false, 16 * s, !settings.address.empty() && !net_);
        menuButton(ui, {x + in, y + h - 58 * s, 130 * s, 38 * s}, "Back", Back, false, 16 * s);
        if (!note_.empty()) ui.text(x + in + 146 * s, y + h - 48 * s, 14 * s, kWarn, note_);
    } else if (screen_ == Screen::Lobby && net_) {
        const bool mine = net_->hosting();
        const MatchSetup& m = net_->setup();
        const auto& people = net_->people();
        title(mine ? "Your game" : (people.empty() ? "Shared game" : people[0] + "'s game").c_str());
        if (!note_.empty()) ui.text(x + in, y + 474 * s, 13.5f * s, kWarn, note_);
        label(58, !mine ? m.kept ? "The host opens a saved game and starts it" : "The host chooses the map and starts the match" : ownAddress_.empty() ? "Others on this network see it under Play with others" : "Others see it under Play with others, or type " + ownAddress_ + (port_ == kPort ? "" : ":" + num(port_)));
        const size_t who[4] = {0, 1, 2, 3};
        if (m.kept) for (size_t i = 0; i < m.kept; i++) { // the settlements of a saved game, and who has come back to them
            const Rect q{x + in, y + (90 + float(i) * 38) * s, full, 34 * s};
            const auto& seats = net_->seats();
            const size_t p = size_t(std::find(seats.begin(), seats.end(), u8(i)) - seats.begin());
            const bool person = p < people.size(), over = !person && mouse_.x >= q.x && mouse_.x < q.x + q.w && mouse_.y >= q.y && mouse_.y < q.y + q.h;
            const std::string& had = net_->homes()[i];
            ui.button(q.x, q.y, q.w, q.h, s, rgba(0xffffff, person ? 0.10f : 0.04f), over);
            ui.rect(q.x + 5 * s, q.y + 7 * s, 4 * s, 20 * s, rgba(kTeamUi[i]));
            ui.text(q.x + 18 * s, q.y + 7 * s, 16 * s, person ? kText : kDim, person ? people[p] : had.empty() ? "Computer" : had + " is not here yet");
            const std::string t = person ? (i == net_->me() ? "You" : p == 0 ? "Host" : "") : "Click to take this settlement";
            ui.text(q.x + full - 12 * s - ui.textWidth(14 * s, t), q.y + 8 * s, 14 * s, person ? kAccent : kDim, t);
            if (!person) buttons_.push_back({q, Seat0 + int(i)});
        }
        else for (size_t i : who) {
            const float ry = y + (90 + float(i) * 34) * s;
            const bool person = i < people.size(), robot = !person && i < people.size() + m.computers;
            ui.button(x + in, ry, full, 30 * s, s, rgba(0xffffff, person ? 0.10f : 0.04f), false);
            ui.rect(x + in + 5 * s, ry + 6 * s, 4 * s, 18 * s, rgba(kTeamUi[i], person || robot ? 1.f : 0.25f));
            ui.text(x + in + 18 * s, ry + 5 * s, 16 * s, person ? kText : kDim, person ? people[i] : robot ? "Computer" : "Free");
            if (person) { const std::string t = i == net_->me() ? "You" : i == 0 ? "Host" : ""; ui.text(x + in + full - 12 * s - ui.textWidth(14 * s, t), ry + 6 * s, 14 * s, kAccent, t); }
        }
        const float half = x + in + 130 * s, g = 8 * s, room = full - 130 * s;
        if (m.kept) {
            label(262, "Map " + num(i64(m.seed)) + ", " + num(m.tick / (60 * kTicksPerSecond)) + " min played");
            label(288, "Computers look after settlements nobody has come back to.");
            if (m.region && m.region < sim_.data().regions.size()) label(314, "Region: " + sim_.data().regions[m.region].name);
        } else {
        label(246, "Computer partners");
        for (int i = 0; i < 4; i++) menuButton(ui, {half + float(i) * (room + g) / 4, y + 238 * s, (room + g) / 4 - g, 34 * s}, i ? num(i) : "None", Computers + i, m.computers == i, 15 * s, mine && size_t(i) + people.size() <= 4);
        label(288, "Their skill");
        const auto& levels = sim_.data().match.levels;
        for (int i = 0; i < int(levels.size()) && i < 3; i++) menuButton(ui, {half + float(i) * (room + g) / 3, y + 280 * s, (room + g) / 3 - g, 34 * s}, levels[size_t(i)].name, Level + i, m.level == i && m.computers, 15 * s, mine);
        label(330, "Map");
        const std::string map = num(i64(m.seed));
        menuButton(ui, {half, y + 322 * s, 36 * s, 34 * s}, "-", MapLess, false, 17 * s, mine);
        ui.text(half + 90 * s - ui.textWidth(17 * s, map) / 2, y + 328 * s, 17 * s, kText, map);
        menuButton(ui, {half + 144 * s, y + 322 * s, 36 * s, 34 * s}, "+", MapMore, false, 17 * s, mine);
        menuButton(ui, {half + 192 * s, y + 322 * s, 130 * s, 34 * s}, "Random map", MapRandom, false, 14.5f * s, mine);
        drawRegions(ui, x + in, y + 368 * s, full, s, m.region, mine);
        }
        menuButton(ui, {x + in, y + h - 62 * s, 130 * s, 42 * s}, "Leave", Back, false, 16 * s);
        const bool go = mine && people.size() > 1;
        menuButton(ui, {x + in + 138 * s, y + h - 62 * s, full - 138 * s, 42 * s}, go ? "Start" : mine ? "Waiting for somebody to join" : "Waiting for the host to start", StartShared, go, 17 * s, go);
    }
}
} // namespace rf

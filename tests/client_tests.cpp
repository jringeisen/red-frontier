#include "check.h"
#include "client/autoscale.h"
#include "client/brooks.h"
#include "sim/sim.h"
#include "client/mixer.h"
#include "client/selection.h"
#include "client/field.h"
#include "client/roads.h"
#include "client/story.h"
#include "client/walks.h"
#include <chrono>
#include <map>
#include <set>
using namespace rf;
struct World { Sim sim; Ground g; Camera cam; World() : sim(GameData::load(RF_SOURCE_DIR "/data"), {1, 0}) { g.build(sim.terrain(), 1); } };
static World& world() { static World w; return w; }
int main(int argc, char** argv) {
    return runTests({
        {"a click on a projected ground point hits that point, at every zoom and angle", [] {
            World& w = world(); const glm::vec2 st = toMetres(w.sim.terrain().start());
            int tried = 0;
            for (float d : {16.f, 60.f, 200.f, 340.f}) for (float yaw : {0.f, 1.f, 2.5f, -2.f}) {
                w.cam.lookAt(st, d, yaw); w.cam.update(0.016f, w.g, {1728, 1117});
                for (glm::vec2 px : {glm::vec2(864, 558), glm::vec2(200, 900), glm::vec2(1500, 700)}) {
                    glm::vec3 hit; glm::vec2 back;
                    if (!w.cam.pickGround(px, w.g, hit) || hit.x < 0 || hit.z < 0 || hit.x > 1024 || hit.z > 1024) continue;
                    tried++;
                    CHECK(w.cam.project(hit, back)); CHECK(glm::length(back - px) < 0.75f);
                    CHECK(std::abs(hit.y - w.g.height(hit.x, hit.z)) < 0.05f);
                }
            }
            CHECK(tried > 35);
        }},
        {"streets: from door to door along the pavement, round what stands between", [] {
            for (int style = 0; style < City::kStyles; style++) for (int turn = 0; turn < 4; turn++) for (u32 k = 0; k < 6; k++) {
                const Door d = doorOf({100, 200}, turn, style, k); const glm::vec2 a = glm::abs(d.door - glm::vec2(100, 200)), g = glm::abs(d.gate - glm::vec2(100, 200));
                CHECK(std::max(a.x, a.y) < Streets::kInner && std::abs(std::max(g.x, g.y) - 7) < 0.01f);
                CHECK(std::min(std::abs(d.door.x - d.gate.x), std::abs(d.door.y - d.gate.y)) < 0.01f); // straight on from the door
            }
            // The same quarter turns as the models: the front of a home, +X, turned once points to -Z
            CHECK(doorOf({0, 0}, 1, 2, 0).gate.y < -6.9f && doorOf({0, 0}, 2, 2, 0).gate.x < -6.9f);
            Streets s; s.homes = {{0, 0}, {64, 0}}; s.blocks = {{{32, 0}, glm::vec2(12.3f)}};
            const glm::vec2 a = doorOf({0, 0}, 0, 2, 0).gate, b = doorOf({64, 0}, 0, 2, 0).gate;
            const auto way = s.path(a, b);
            CHECK(way.size() >= 3 && way.front() == a && way.back() == b);
            for (size_t i = 1; i < way.size(); i++) CHECK(s.open(way[i - 1], way[i]));
            Walk w; w.set(way);
            CHECK(w.length() > 66 && w.length() < 95); // round both the block and the second home, without detours
            glm::vec2 face, last = w.place(0, face); CHECK(glm::length(last - a) < 0.01f);
            for (float m = 0.1f; m <= w.length(); m += 0.1f) { const glm::vec2 p = w.place(m, face); CHECK(glm::length(p - last) < 0.35f && std::abs(glm::length(face) - 1) < 0.01f); last = p; }
            CHECK(glm::length(last - b) < 0.2f);
            s.ground = [](glm::vec2 p) { return p.x < 30; }; CHECK(s.path(a, b).empty()); // a river without a bridge
            s.ground = {}; CHECK(s.path(a, {400, 0}).empty());
            Streets city; for (int y = 0; y < 8; y++) for (int x = 0; x < 8; x++) { const glm::vec2 c(x * 20, y * 20); if ((x + y) % 3) city.blocks.push_back({c, glm::vec2(8.3f)}); else city.homes.push_back(c); }
            const auto t0 = std::chrono::steady_clock::now(); int n = 0, found = 0;
            for (const glm::vec2& h : city.homes) for (const glm::vec2& o : city.homes) if (h != o && glm::length(h - o) < 65) { n++; found += !city.path(doorOf(h, 0, 2, 0).gate, doorOf(o, 1, 2, 0).gate).empty(); }
            std::printf("  %d ways through a dense city, %.2f ms each\n", n, std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count() / n);
            CHECK(n > 50 && found == n);
        }},
        {"roads: the squares fit together, and a drag goes round one corner", [] {
            // On the border of two squares both show the same, whatever else they join
            const glm::vec2 way[4] = {{1, 0}, {0, 1}, {-1, 0}, {0, -1}};
            for (int a = 0; a < 16; a++) for (int b = 0; b < 16; b++) for (int d = 0; d < 4; d++) {
                const int back = (d + 2) % 4;
                if (!(a >> d & 1) || !(b >> back & 1)) continue;
                const glm::vec2 side(-way[d].y, way[d].x);
                for (float t = -2.6f; t <= 2.6f; t += 0.2f) { const float l = roadEdge(a, way[d] * 4.f + side * t), r = roadEdge(b, way[back] * 4.f + side * t); CHECK(std::abs(l - r) < 0.01f && l > 0); }
            }
            for (int a = 0; a < 16; a++) {
                for (int d = 0; d < 4; d++) if (!(a >> d & 1)) CHECK(roadEdge(a, way[d] * 4.f) < 0); // closed where nothing joins
                for (const Dash& l : roadDashes(a)) for (glm::vec2 p : {l.a, l.b}) CHECK(roadEdge(a, p) > 1.5f && std::max(std::abs(p.x), std::abs(p.y)) < 4);
            }
            const World& w = world();
            const auto at = [](int x, int y) { return Vec2i{x * Sim::kFogCell + 100, y * Sim::kFogCell + 100}; };
            CHECK(Field::road(w.sim, 0, true, at(10, 10), at(10, 10)).squares == 1);
            CHECK(Field::road(w.sim, 0, true, at(10, 10), at(15, 13)).squares == 9);
            CHECK(Field::road(w.sim, 0, false, at(15, 13), at(10, 10)).squares == 9);
        }},
        {"drawn ground stays close to the simulated ground", [] {
            World& w = world(); float worst = 0;
            for (int i = 0; i < kCells * kCells; i += 7) if (w.sim.terrain().passable(i)) {
                const Vec2i c = Terrain::cellCentre(i); const glm::vec2 m = toMetres(c);
                worst = std::max(worst, std::abs(w.g.height(m.x, m.y) - float(w.sim.terrain().heightAt(c)) / kMetre));
            }
            std::printf("  largest difference on drivable ground %.2f m\n", worst); CHECK(worst < 1.6f);
        }},
        {"terrain detail levels cover each chunk exactly, with matching edges", [] {
            for (int s : {1, 2, 4, 8}) {
                const auto idx = Ground::chunkIndices(s); double area = 0; std::set<uint32_t> edge;
                for (size_t i = 0; i < idx.size(); i += 3) {
                    glm::dvec2 p[3]; for (size_t k = 0; k < 3; k++) { p[k] = {idx[i + k] % Ground::kSide, idx[i + k] / Ground::kSide}; if (p[k].y == 0) edge.insert(idx[i + k]); }
                    const double a = (p[1].x - p[0].x) * (p[2].y - p[0].y) - (p[2].x - p[0].x) * (p[1].y - p[0].y);
                    CHECK(a < 0); area -= a / 2;                   // one winding throughout
                }
                CHECK(area == 64.0 * 64.0); CHECK(edge.size() == 65);
            }
        }},
        {"clicking and dragging pick the right rovers", [] {
            World& w = world(); std::vector<Pickable> p;
            for (auto& u : w.sim.units()) { const glm::vec2 m = toMetres(u.pos); p.push_back({u.id, u.owner, u.type, {m.x, w.g.height(m.x, m.y) + 1.2f, m.y}, 2.3f}); }
            w.cam.lookAt(toMetres(w.sim.terrain().start()), 60, 0.4f); w.cam.update(0.016f, w.g, {1600, 1000});
            for (auto& u : p) { glm::vec2 s; CHECK(w.cam.project(u.pos, s)); CHECK(pickUnit(w.cam, p, s + glm::vec2(3, -2), 14) == u.id); }
            CHECK(pickUnit(w.cam, p, {5, 995}, 14) == 0);
            CHECK(pickBox(w.cam, p, {1600, 1000}, {0, 0}, 0).size() == p.size());
            CHECK(pickBox(w.cam, p, {0, 0}, {1600, 1000}, 1).empty()); // not another player's
        }},
        {"control groups", [] {
            Selection s; s.set({3, 1, 3, 2}); CHECK((s.ids() == std::vector<UnitId>{1, 2, 3}));
            s.saveGroup(1); s.toggle(2); CHECK(!s.has(2) && s.ids().size() == 2); s.add({9}); CHECK(s.has(9));
            CHECK(!s.recallGroup(4)); CHECK(s.recallGroup(1)); CHECK(s.ids().size() == 3);
            s.set({1, 777}); s.prune(world().sim); CHECK((s.ids() == std::vector<UnitId>{1}));
        }},
        {"3D resolution settles where the game holds 60 frames/s", [] {
            // full = milliseconds a frame takes at full resolution; a screen shows it at the next 1/60 s
            const auto play = [](AutoScale& a, float full, float seconds) {
                int slow = 0, n = 0;
                for (float t = 0; t < seconds; n++) {
                    const float ms = 2 + (full - 2) * a.scale * a.scale, shown = std::ceil(ms / 16.667f) * 16.667f;
                    a.update(shown / 1000);
                    t += shown / 1000;
                    slow += t > seconds / 2 && shown > 17;
                }
                return float(slow) / float(n);
            };
            AutoScale fast, slowChip, hopeless;
            play(fast, 8, 20);
            CHECK(fast.scale == 1);
            const float missed = play(slowChip, 34, 240);
            CHECK(slowChip.scale < 0.8f && slowChip.scale > AutoScale::kMin && missed < 0.10f);
            play(slowChip, 8, 120); // the scene gets lighter
            CHECK(slowChip.scale == 1);
            play(hopeless, 200, 20);
            CHECK(hopeless.scale == AutoScale::kMin);
            fast.update(3); // laptop was asleep
            CHECK(fast.scale == 1);
            fast.most = AutoScale::kLow; play(fast, 8, 20); // graphics set to low, and back
            CHECK(fast.scale == AutoScale::kLow);
            fast.most = 1; play(fast, 8, 60);
            CHECK(fast.scale == 1);
        }},
        {"rivers begin as brooks that run together, always downhill", [] {
            const GameData d = GameData::load(RF_SOURCE_DIR "/data");
            int springs = 0, led = 0, sides = 0, bad = 0, cutOff = 0;
            for (u64 seed = 1; seed <= 12; seed++) {
                SimConfig c; c.seed = seed; c.colony = c.sandbox = true;
                const Sim sim(d, c);
                const WaterPlan& w = sim.waterPlan();
                const Terrain& t = sim.terrain();
                const std::vector<Brook> brooks = findBrooks(t, w);
                std::vector<int> count(w.rivers().size(), 0);
                for (size_t n = 0; n < brooks.size(); n++) {
                    const Brook& b = brooks[n];
                    if (b.river < 0 || size_t(b.river) >= w.rivers().size() || b.into >= i32(n) || b.points.size() < 3) { bad++; continue; }
                    count[size_t(b.river)]++; sides += b.into >= 0;
                    for (size_t i = 0; i < b.points.size(); i++) {
                        const glm::vec4 p = b.points[i];
                        const float h = float(t.heightAt(toSim({p.x, p.z}))) / kMetre;
                        bad += !std::isfinite(p.y) || !(p.w > 0) || p.w > 3;
                        if (i + 1 < b.points.size()) bad += p.y > h || h - p.y > 2.3f || b.points[i + 1].y > p.y + 0.001f || w.riverBed(Terrain::cellIndex(int(p.x) / 2, int(p.z) / 2) ) > (b.points.size() - i < 12);
                    }
                    // The end lies in what it runs into, and not below it
                    const glm::vec4 e = b.points.back();
                    if (b.into >= 0) { const glm::vec4 q = brooks[size_t(b.into)].points[size_t(b.at)]; bad += glm::length(glm::vec2(e.x - q.x, e.z - q.z)) > 0.1f || e.y < q.y - 0.001f; }
                    else { const RiverPoint& q = w.rivers()[size_t(b.river)].points[size_t(b.at)]; bad += glm::length(glm::vec2(e.x, e.z) - toMetres(q.pos)) > 0.1f || e.y < float(q.surface) / kMetre - 0.001f; }
                }
                for (size_t r = 0; r < w.rivers().size(); r++) if (w.rivers()[r].from < 0) springs++, led += count[r] > 0;
                const WaterState full = w.at(kWaterFull);
                const std::vector<Stream> free = streamsOf(w, full, brooks, {});
                CHECK(free.size() == brooks.size() + w.rivers().size());
                CHECK(streamsOf(w, w.dry(), brooks, {}).size() == w.rivers().size());
                for (const Stream& s : streamsOf(w, w.dry(), brooks, {})) bad += !s.points.empty();
                // A house on a brook: nothing of it is left above, and the rest runs on
                for (size_t n = 0; n < brooks.size() && n < 6; n++) {
                    const glm::vec4 m = brooks[n].points[brooks[n].points.size() / 2], house{m.x - 4, m.z - 4, m.x + 4, m.z + 4};
                    const std::vector<Stream> now = streamsOf(w, full, brooks, {house});
                    CHECK(now != free);
                    for (size_t i = 0; i + w.rivers().size() < now.size(); i++) for (const glm::vec4& p : now[i].points) cutOff += p.x > house.x && p.x < house.z && p.z > house.y && p.z < house.w;
                }
                for (const Stream& s : free) if (!s.points.empty()) bad += s.points[0].w > 3.2f && s.points.size() > 30 && w.lakes().empty();
            }
            std::printf("  %d springs, %d with a brook, %d side brooks, %d wrong\n", springs, led, sides, bad);
            CHECK(bad == 0); CHECK(cutOff == 0); CHECK(led * 10 >= springs * 9); CHECK(sides > 10);
        }},
        {"sounds: every file loads, is loud enough, clean, and loops without a click", [] {
            Mixer m; m.load(RF_SOURCE_DIR "/assets/sounds");
            for (size_t i = 0; i < kSounds; i++) {
                const auto& all = m.clips(Sound(i));
                CHECK(all.size() == size_t(std::max(1, Mixer::versions(Sound(i)))));
                for (const auto& c : all) {
                    float peak = 0, mean = 0, step = 0; double power = 0;
                    for (size_t k = 0; k < c.size(); k++) { peak = std::max(peak, std::abs(c[k])); mean += c[k]; power += double(c[k]) * double(c[k]); if (k) step = std::max(step, std::abs(c[k] - c[k - 1])); }
                    CHECK(peak > 0.2f && peak < 0.95f); CHECK(std::abs(mean / float(c.size())) < 0.01f); CHECK(std::sqrt(power / double(c.size())) > 0.01);
                    if (Sound(i) >= Sound::Engine) { CHECK(std::abs(c.front() - c.back()) <= step); CHECK(c.size() > size_t(3 * Mixer::kRate)); }
                    else { CHECK(std::abs(c.front()) < 0.05f && std::abs(c.back()) < 0.05f); }
                }
            }
        }},
        {"music: one piece for each scene, in stereo; they ring on, wait and fade away", [] {
            Mixer m; m.loadMusic(RF_SOURCE_DIR "/assets/music");
            double before = 0;
            for (size_t i = 0; i < kPieces; i++) {
                const auto& c = m.tune(i);
                double power = 0, wide = 0, mean = 0; float peak = 0;
                for (size_t k = 0; k + 1 < c.size(); k += 2) { power += double(c[k]) * double(c[k]) + double(c[k + 1]) * double(c[k + 1]); wide += std::abs(double(c[k]) - double(c[k + 1])); mean += c[k]; peak = std::max({peak, std::abs(c[k]), std::abs(c[k + 1])}); }
                const double loud = std::sqrt(power / double(c.size()));
                CHECK(c.size() > size_t((Mixer::kScene + 2) * Mixer::kRate) * 2); CHECK(peak < 0.96f && std::abs(mean / double(c.size())) < 0.01); CHECK(wide / double(c.size()) > 0.005);
                CHECK(std::abs(c.front()) < 0.05f && std::abs(c.back()) < 0.05f);
                CHECK(loud > before); before = loud;                                   // every scene is louder than the last
            }
            std::vector<float> b(Mixer::kRate, 0.f);                                // half a second
            const auto half = [&](int n) { for (int i = 0; i < n; i++) m.mix(b.data(), b.size() / 2); double p = 0; for (float v : b) { CHECK(std::abs(v) <= 1); p += double(v) * double(v); } return std::sqrt(p / double(b.size())); };
            CHECK(half(1) == 0);
            m.music(0); CHECK(half(17) > 0.01); m.music(0); CHECK(m.musicAt(0) == 8.5);  // asked again every frame, it just goes on
            m.music(1); half(2); CHECK(m.musicAt(0) == 9.5 && m.musicAt(1) == 1);       // the first rings on into the second
            m.music(2); half(3); CHECK(m.musicAt(1) < 0 && m.musicAt(2) == 1.5);        // cut short, it fades quickly
            m.music(2, 1, true); half(1); const double at = m.musicAt(2); CHECK(half(4) == 0 && m.musicAt(2) == at); // the pause
            m.music(2); CHECK(half(2) > 0.01 && m.musicAt(2) > at);
            m.music(-1); half(3); CHECK(half(1) == 0 && m.musicAt(2) < 0);              // skipped: silence
        }},
        {"sounds: a wrong file is refused with its name", [] {
            Mixer m; std::string said;
            try { m.load(RF_SOURCE_DIR "/data"); } catch (const std::exception& e) { said = e.what(); }
            CHECK(said.find("click.wav") != std::string::npos);
        }},
        {"sounds: side, loudness, fading and a very busy moment", [] {
            Mixer m; m.load(RF_SOURCE_DIR "/assets/sounds");
            std::vector<float> b(size_t(Mixer::kRate) * 2);
            const size_t second = size_t(Mixer::kRate);
            const auto loud = [&](size_t side) { double p = 0; for (size_t i = side; i < b.size(); i += 2) p += double(b[i]) * double(b[i]); return std::sqrt(p / double(second)); };
            m.mix(b.data(), second); CHECK(loud(0) == 0 && loud(1) == 0);              // nothing asked for: silence
            m.play(Sound::Hammer, 1, -0.9f); m.mix(b.data(), second); CHECK(loud(0) > 5 * loud(1) && loud(0) > 0.005);
            CHECK(m.playing() == 0);
            m.play(Sound::Hammer, 0.5f, 0.9f); m.mix(b.data(), second); CHECK(loud(1) > 5 * loud(0));
            m.loop(Sound::Storm, 1); m.mix(b.data(), second); const double first = loud(0); m.mix(b.data(), second); CHECK(loud(0) > first * 0.8 && loud(0) > 0.03);
            m.loop(Sound::Storm, 0); for (int i = 0; i < 4; i++) m.mix(b.data(), second);
            CHECK(loud(0) < 1e-3);
            m.master(1); for (int i = 0; i < 50; i++) m.play(Sound::Built);
            CHECK(m.played[size_t(Sound::Built)] == 3); for (int i = 0; i < 3; i++) m.mix(b.data(), second); // no pile of one kind
            for (int i = 0; i < 500; i++) m.play(Sound(i % int(Sound::Engine)), 1, 0, 1); // far too much at once
            for (Sound s : {Sound::Engine, Sound::Wind, Sound::Storm, Sound::Hum, Sound::Rocket}) m.loop(s, 1);
            CHECK(m.playing() == Mixer::kVoices);
            m.mix(b.data(), second); for (float v : b) CHECK(std::abs(v) <= 1);
            m.master(0); m.mix(b.data(), second); m.mix(b.data(), second); CHECK(loud(0) < 1e-6);
        }},
        {"the story: from the first click to the city there is always a next goal", [] {
            const GameData d = GameData::load(RF_SOURCE_DIR "/data");
            Sim s(d, {1, 0, true, false, true, 0, 2, true}); // the computer plays, alone
            CHECK(yearOf(s) == kFirstYear && chapterOf(s, 0) == 0);
            CHECK(nextGoal(goalsOf(s, 0, {false, false})) == 0); CHECK(nextGoal(goalsOf(s, 0, {true, false})) == 1); CHECK(nextGoal(goalsOf(s, 0, {true, true})) == 2);
            int chapter = 0, year = kFirstYear; std::set<int> seen;
            for (int half = 0; half < 170 && chapter < 5 && !(chapter == 4 && nextGoal(goalsOf(s, 0)) < 0); half++) {
                for (int i = 0; i < 30 * kTicksPerSecond; i++) s.step();
                (void)s.takeEvents();
                const u64 before = s.hash();
                const auto g = goalsOf(s, 0);
                CHECK(s.hash() == before);
                CHECK(chapterOf(s, 0) >= chapter && yearOf(s) >= year); chapter = chapterOf(s, 0); year = yearOf(s);
                seen.insert(chapter);
                const int n = nextGoal(g);
                CHECK(n >= 0);
                for (const Goal& x : g) { CHECK(!x.text.empty() && !x.why.empty()); CHECK(x.have >= 0 && x.have <= x.want && x.want > 0); }
                if (n >= 0) { CHECK(!g[size_t(n)].done() && g[size_t(n)].open); }
                if (n >= 0 && !g[size_t(n)].building.empty()) CHECK(std::any_of(d.buildings.begin(), d.buildings.end(), [&](const BuildingType& t) { return t.id == g[size_t(n)].building && t.age <= chapter; }));
            }
            CHECK(chapter >= 4 && seen.size() == size_t(chapter) + 1); // some reach the space age in this time
            CHECK(year >= kFirstYear + 100 && year < kFirstYear + 130); // about a century until the air is made
            for (int c = 0; c < kChapters; c++) CHECK(*chapterText(c).name && *chapterText(c).won && *chapterText(c).next && *chapterText(c).question);
        }},
        {"the story in a team: masts and the city are goals for all together", [] {
            GameData d = GameData::load(RF_SOURCE_DIR "/data");
            for (size_t i = 0; i < 5; i++) { AgeType& a = d.ages[i]; a.ticks = 5; a.buildings = a.people = a.techs = a.air = 0; a.cost = {}; }
            SimConfig c; c.seed = 3; c.colony = c.match = true; c.rivals = 1; c.humans = 2; c.team = true;
            Sim s(d, c); c.team = false; Sim apart(d, c);
            const auto has = [](const Sim& x, const char* t) { for (const Goal& g : goalsOf(x, 0)) if (g.text.find(t) != std::string::npos) return true; return false; };
            const auto on = [](Sim& x) { Command o; o.tick = x.tick(); o.type = CommandType::Advance; x.queue(o); for (int i = 0; i < 10; i++) x.step(); };
            for (int i = 0; i < 2; i++) { on(s); on(apart); }
            CHECK(chapterOf(s, 0) == 2 && has(s, "relay masts") && !has(apart, "relay masts"));
            for (int i = 0; i < 2; i++) { on(s); on(apart); }
            CHECK(chapterOf(s, 0) == 4 && has(s, "240 people") && has(apart, "150 people") && !has(apart, "240 people"));
            for (const char* t : {"a school", "a clinic", "second kind of food", "second school", "second clinic"}) CHECK(has(s, t) && has(apart, t));
            for (const Goal& g : goalsOf(s, 0)) if (g.text.find("Grow to") == 0) CHECK(g.have == s.colony(0).people + s.colony(1).people);
        }},
        {"zoom and pan stay inside limits", [] {
            World& w = world(); w.cam.lookAt({512, 512}, 90, 0);
            for (int i = 0; i < 300; i++) { w.cam.zoom(1, {10, 10}, w.g); w.cam.pan({-1, 1}, 0.05f); w.cam.update(0.016f, w.g, {1600, 1000}); }
            CHECK(w.cam.dist >= Camera::kMinDist - 0.1f); CHECK(w.cam.focus.x >= 0 && w.cam.focus.y >= 0);
            CHECK(w.cam.eye.y > w.g.height(w.cam.eye.x, w.cam.eye.z));
            for (int i = 0; i < 100; i++) { w.cam.zoom(-1, {10, 10}, w.g); w.cam.update(0.05f, w.g, {1600, 1000}); }
            CHECK(w.cam.dist <= Camera::kMaxDist + 0.1f);
        }},
    }, argc, argv);
}

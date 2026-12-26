#include "check.h"
#include "client/landing.h"
#include "client/ground.h"
#include "sim/sim.h"
#include <cmath>
#include <deque>
#include <fstream>
#include <iterator>
using namespace rf;
using End = Landing::End;
using Why = Landing::Why;
static const LandingRules& rules() { static const LandingRules r = LandingRules::load(RF_SOURCE_DIR "/data"); return r; }
static float flat(float) { return 0; }
static Landing fly(Landing l, const std::function<Stick(const Landing&)>& hand, float dt = 1.f / 60, const Landing::Height& g = flat) { for (int i = 0; i < 40000 && l.end == End::Flying; i++) l.update(dt, hand(l), g); return l; }
static Landing nearGround(glm::vec2 pos, glm::vec2 vel, float lean = 0) { Landing l(rules(), -1); l.pos = pos; l.vel = vel; l.lean = lean; return l; }
int main(int argc, char** argv) {
    return runTests({
        {"landing: the autopilot lands cleanly from both sides, with fuel to spare", [] {
            for (float side : {-1.f, 1.f}) for (float dt : {1.f / 30, 1.f / 60, 1.f / 144}) {
                const Landing l = fly(Landing(rules(), side), [](const Landing& a) { return autopilot(a, a.pos.y); }, dt);
                std::printf("  %.0f s, %.0f s of fuel left, %.1f m from the middle, fall %.1f\n", double(l.time), double(l.fuel), double(l.pos.x), double(-l.vel.y));
                CHECK(l.end == End::Clean && l.why == Why::None);
                CHECK(l.fuel > rules().fuel * 0.25f && l.time > 25 && l.time < 100);
            }
        }},
        {"landing: touchdown is judged by speed, drift, lean and place", [] {
            const auto touch = [](glm::vec2 p, glm::vec2 v, float lean = 0) { return fly(nearGround(p, v, lean), [&](const Landing&) { return Stick{lean / rules().lean, false}; }); };
            const auto& c = rules().clean; const auto& r = rules().rough;
            CHECK(touch({0, 0.05f}, {0, -c.fall * 0.7f}).end == End::Clean);
            Landing l = touch({0, 0.05f}, {0, -(c.fall + r.fall) / 2}); CHECK(l.end == End::Rough && l.why == Why::Fall);
            l = touch({0, 0.05f}, {0, -r.fall * 1.2f}); CHECK(l.end == End::Crash && l.why == Why::Fall);
            l = touch({0, 0.05f}, {(c.drift + r.drift) / 2, -1}); CHECK(l.end == End::Rough && l.why == Why::Drift);
            l = touch({0, 0.05f}, {r.drift * 1.3f, -1}); CHECK(l.end == End::Crash && l.why == Why::Drift);
            l = nearGround({0, 1.f}, {0, -1}, r.lean * 1.4f); l.update(1.f / 60, {}, flat); CHECK(l.end == End::Crash && l.why == Why::Lean);
            l = touch({rules().radius + 3, 0.05f}, {0, -1}); CHECK(l.end == End::Crash && l.why == Why::Missed);
        }},
        {"landing: doing nothing crashes, flying away and an empty tank end too", [] {
            CHECK(fly(Landing(rules(), -1), [](const Landing&) { return Stick{}; }).end == End::Crash);
            Landing l = fly(Landing(rules(), -1), [](const Landing&) { return Stick{0, true}; });
            CHECK(l.end == End::Crash);
            l = nearGround({0, 100}, {0, 0}); l.fuel = 0; l.update(0.1f, {0, true}, flat);
            CHECK(l.engine == 0 && l.vel.y < 0);
            l = fly(Landing(rules(), -1), [](const Landing&) { return Stick{-1, true}; }); CHECK(l.end == End::Crash && l.why == Why::Lost);
        }},
        {"landing: the ship leans the way it is told and straightens by itself", [] {
            Landing l = nearGround({0, 200}, {0, 0});
            for (int i = 0; i < 60; i++) l.update(1.f / 60, {1, true}, flat);
            CHECK(std::abs(l.lean - rules().lean) < 0.01f && l.vel.x > 2);
            for (int i = 0; i < 60; i++) l.update(1.f / 60, {}, flat);
            CHECK(l.lean == 0);
        }},
        // People: they see a quarter of a second late, press whole keys only, and misjudge heights and speeds.
        {"landing: ordinary players mostly make it, and a first try is not hopeless", [] {
            struct Kind { const char* name; float late, wrong, brave; int mostCrashes; } kinds[] = {{"careful", 0.25f, 0.15f, 0.75f, 20}, {"hasty", 0.30f, 0.25f, 1.05f, 50}};
            for (const Kind& k : kinds) {
                int n[4] = {}, whys[6] = {};
                double sum = 0;
                for (u64 seed = 1; seed <= 200; seed++) {
                    Rng dice{seed * 77};
                    const auto rnd = [&] { return float(dice.next() >> 40) / float(1 << 24) * 2 - 1; };
                    std::deque<Landing> seen; float eHeight = 0, eDrift = 0, next = 0; Stick hold;
                    const Landing l = fly(Landing(rules(), seed & 1 ? 1.f : -1.f), [&](const Landing& now) {
                        seen.push_back(now);
                        if (float(seen.size()) > k.late * 60) seen.pop_front();
                        const Landing& a = seen.front();
                        if (now.time < next) return hold;                          // fingers move a few times a second
                        next = now.time + 0.10f + 0.08f * (rnd() + 1);
                        eHeight = rnd() * k.wrong; eDrift = rnd() * k.wrong * 3;
                        const float h = a.pos.y * (1 + eHeight), want = std::clamp(-a.pos.x * 0.13f, -11.f, 11.f), off = want - a.vel.x + eDrift;
                        hold.lean = std::abs(off) > (h > 40 ? 2.5f : 1.0f) ? (off > 0 ? 1.f : -1.f) : 0.f;
                        hold.burn = -a.vel.y > a.safeFall(h) * k.brave || (hold.lean != 0 && std::abs(off) > 4 && a.vel.y < -4);
                        return hold;
                    });
                    n[int(l.end)]++; if (l.end == End::Crash) whys[int(l.why)]++; sum += double(l.time);
                }
                std::printf("  %s: %d clean, %d rough, %d crashes of 200; %.0f s (missed %d, fall %d, drift %d, lean %d, lost %d)\n", k.name, n[1], n[2], n[3], sum / 200, whys[1], whys[2], whys[3], whys[4], whys[5]);
                CHECK(n[3] * 100 <= k.mostCrashes * 200); CHECK(n[1] > 20);
            }
        }},
        {"landing: on twenty maps the site is in sight and the autopilot reaches it over the real ground", [] {
            const GameData d = GameData::load(RF_SOURCE_DIR "/data");
            float steepest = 0;
            for (u64 seed = 1; seed <= 20; seed++) {
                const Sim s(d, {seed, 0, true, false, true, 1, 1});
                Ground g; g.build(s.terrain(), seed);
                const Approach a(g, toMetres(s.buildings()[0].pos), rules());
                steepest = std::max(steepest, a.pitch);
                const auto ground = [&](float x) { return a.ground(g, x); };
                const Landing l = fly(Landing(rules(), a.from), [&](const Landing& n) { return autopilot(n, n.above(ground)); }, 1.f / 60, ground);
                if (l.end != End::Clean || a.pitch > 0.8f) std::printf("  map %d: end %d, why %d, at %.0f m, camera %.2f\n", int(seed), int(l.end), int(l.why), double(l.pos.x), double(a.pitch));
                CHECK(l.end == End::Clean); CHECK(a.pitch < 0.9f);
            }
            std::printf("  steepest view %.2f\n", double(steepest));
        }},
        {"landing: bad rules are refused with a sentence", [] {
            std::ifstream f(RF_SOURCE_DIR "/data/landing.ini"); const std::string good{std::istreambuf_iterator<char>(f), {}};
            const auto says = [&](const char* from, const char* to) { std::string t = good; const size_t at = t.find(from); if (at == std::string::npos) return std::string("?"); t.replace(at, std::string(from).size(), to); try { (void)LandingRules::parse(t); } catch (const std::runtime_error& e) { return std::string(e.what()); } return std::string(); };
            CHECK(says("fuel_s = 45", "").find("fuel_s is missing") != std::string::npos);
            CHECK(says("fuel_s = 45", "fuel_s = 4x").find("fuel_s must be") != std::string::npos);
            CHECK(says("thrust_cm_s2 = 950", "thrust_cm_s2 = 300").find("too weak") != std::string::npos);
        }},
    }, argc, argv);
}

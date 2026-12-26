#include "check.h"
#include "client/voyage.h"
#include <cmath>
#include <cstdio>
#include <deque>
#include <functional>
#include <stdexcept>
#include <string>
using namespace rf;
using End = Launch::End;
using Part = Launch::Part;
static const VoyageRules& rules() { static const VoyageRules r = VoyageRules::load(RF_SOURCE_DIR "/data"); return r; }
static Launch fly(Launch l, const std::function<Stick(const Launch&)>& hand, float dt = 1.f / 60) { for (int i = 0; i < 40000 && l.end == End::Flying; i++) l.update(dt, hand(l)); return l; }
static Launch lifted(u64 seed = 1) { Launch l(rules().launch, seed); l.update(0.1f, {}); while (l.part != Part::First) l.update(1.f / 60, {0, true}); return l; }
int main(int argc, char** argv) {
    return runTests({
        {"launch: the pilot reaches space in about a minute, at any frame rate", [] {
            for (u64 seed = 1; seed <= 30; seed++) {
                const Launch l = fly(Launch(rules().launch, seed), launchPilot, seed % 3 == 0 ? 1.f / 30 : seed % 3 == 1 ? 1.f / 60 : 1.f / 144);
                if (seed <= 3) std::printf("  %.0f s, %.0f km up, %.0f km across, %.1f km/s, %.0f%% of the second stage left\n", double(l.time), double(l.pos.y / 1000), double(l.pos.x / 1000), double(l.speed / 1000), double(l.fuel * 100));
                CHECK(l.end == End::Space && l.part == Part::Second && l.time > 40 && l.time < 75);
            }
        }},
        {"launch: it waits for a fresh press, counts down, and only then lifts", [] {
            Launch l(rules().launch);
            for (int i = 0; i < 300; i++) l.update(1.f / 60, {0, true});
            CHECK(l.part == Part::Ready);                       // held from the page before
            l.update(1.f / 60, {}); l.update(1.f / 60, {0, true});
            CHECK(l.part == Part::Countdown && l.pos.y == 0);
            for (int i = 0; i < int(rules().launch.countdown * 60) - 10; i++) l.update(1.f / 60, {});
            CHECK(l.part == Part::Countdown && l.pos.y == 0 && l.engine > 0.5f);
            for (int i = 0; i < 60; i++) l.update(1.f / 60, {});
            CHECK(l.part == Part::First && l.pos.y > 0);
        }},
        {"launch: letting go loses the rocket, but not at once; leaning over loses it sooner", [] {
            const Launch idle = fly(lifted(), [](const Launch&) { return Stick{}; }), left = fly(lifted(), [](const Launch&) { return Stick{-1, false}; });
            std::printf("  hands off: lost after %.0f s; hard left: %.0f s\n", double(idle.time), double(left.time));
            CHECK(idle.end == End::Lost && idle.time > 12 && left.end == End::Lost && left.time < idle.time);
        }},
        {"launch: the empty stage waits for Space, and is dropped by itself in the end", [] {
            const auto toDrop = [] { Launch l = lifted(); while (l.part == Part::First && l.end == End::Flying) l.update(1.f / 60, launchPilot(l)); return l; };
            Launch a = toDrop(); CHECK(a.part == Part::Drop && a.fuel <= 0);
            a.update(1.f / 60, {}); a.update(1.f / 60, {0, true}); CHECK(a.part == Part::Second);
            Launch b = toDrop(); float t = 0; while (b.part == Part::Drop) { b.update(1.f / 60, {}); t += 1.f / 60; }
            CHECK(std::abs(t - rules().launch.dropAfter) < 0.1f && b.part == Part::Second);
        }},
        // People: they see late, press whole keys only, and misjudge the path
        {"launch: ordinary players mostly make it at the first try", [] {
            struct Kind { const char* name; float late, wrong; int mostLost; } kinds[] = {{"careful", 0.25f, 0.10f, 6}, {"clumsy", 0.40f, 0.22f, 50}};
            for (const Kind& k : kinds) {
                int lost = 0;
                for (u64 seed = 1; seed <= 200; seed++) {
                    Rng dice{seed * 91};
                    const auto rnd = [&] { return float(dice.next() >> 40) / float(1 << 24) * 2 - 1; };
                    std::deque<Launch> seen; float next = 0; Stick hold;
                    const Launch l = fly(lifted(seed), [&](const Launch& now) {
                        seen.push_back(now);
                        if (float(seen.size()) > k.late * 60) seen.pop_front();
                        const Launch& a = seen.front();
                        if (now.time < next) return hold;
                        next = now.time + 0.12f + 0.10f * (rnd() + 1);
                        const float aim = a.path(a.time) - std::clamp(a.off * 0.7f, -0.3f, 0.3f) + rnd() * k.wrong, d = aim - a.lean;
                        hold = {std::abs(d) > 0.07f ? (d > 0 ? 1.f : -1.f) : 0.f, false};
                        return hold;
                    });
                    lost += l.end == End::Lost;
                }
                std::printf("  %s: %d of 200 lost\n", k.name, lost);
                CHECK(lost <= k.mostLost);
            }
        }},
        {"trip: held on course it is on time; left alone it still arrives, later", [] {
            for (float dt : {1.f / 30, 1.f / 60, 1.f / 144}) {
                Trip good(rules().trip), idle(rules().trip), wild(rules().trip);
                int out = 0;
                while (!good.there() && good.time < 500) { good.update(dt, tripPilot(good)); out += !good.onCourse(); }
                while (!idle.there() && idle.time < 500) idle.update(dt, 0);
                while (!wild.there() && wild.time < 500) wild.update(dt, 1);
                std::printf("  %.0f days with the pilot, %.0f alone, %.0f steering into the void\n", double(good.days()), double(idle.days()), double(wild.days()));
                CHECK(good.there() && out == 0 && std::abs(good.days() - rules().trip.days) < 2);
                CHECK(idle.there() && wild.there() && idle.days() > good.days() + 5 && wild.days() < good.days() * 2.2f);
            }
        }},
        {"voyage: bad numbers are refused with a message", [] {
            for (const char* bad : {"[launch]\ncountdown_s = x\n", "[trip]\ndays = 3\n", ""}) { bool said = false; try { (void)VoyageRules::parse(bad); } catch (const std::runtime_error& e) { said = std::string(e.what()).find("voyage.ini") != std::string::npos; } CHECK(said); }
        }},
    }, argc, argv);
}

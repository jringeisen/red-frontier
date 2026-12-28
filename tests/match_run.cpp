// Plays whole matches without a window, the computer running every colony.
// Usage: match_run SEED LEVEL [RIVALS] [MINUTES] [v]
#include "sim/sim.h"
#include <chrono>
#include <cstdio>
#include <cstdlib>
using namespace rf;
int main(int argc, char** argv) {
    if (argc < 3) return 2;
    const GameData d = GameData::load(RF_SOURCE_DIR "/data");
    SimConfig cfg;
    cfg.seed = std::strtoull(argv[1], nullptr, 10); cfg.level = std::atoi(argv[2]);
    cfg.colony = cfg.match = cfg.watch = true;
    cfg.rivals = argc > 3 ? std::atoi(argv[3]) : 2;
    const int minutes = argc > 4 ? std::atoi(argv[4]) : 90;
    Sim s(d, cfg);
    int lost[4] = {}, why[4] = {}, aged[4][8] = {}, taken = 0, showers = 0, dusty = 0; double came[kStages] = {}, firstRain = 0;
    double worst = 0, all = 0; int slow[4] = {};
    const int most = minutes * 60 * kTicksPerSecond;
    int t = 0;
    for (; t < most && s.result().how == Win::None; t++) {
        const auto a = std::chrono::steady_clock::now();
        s.step();
        const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - a).count();
        worst = std::max(worst, ms); all += ms; slow[0] += ms > 4; slow[1] += ms > 8; slow[2] += ms > 16; slow[3] += ms > 33;
        for (const Event& e : s.takeEvents()) {
            if (e.type == EventType::Lost) { lost[e.player]++; why[e.detail]++; }
            if (e.type == EventType::AgeReached) aged[e.player][e.detail] = t / 20;
            if (e.type == EventType::StageReached) came[e.object] = t / 1200.0;
            if (e.type == EventType::RainBegan) { showers++; if (e.object) firstRain = t / 1200.0; }
            dusty += e.type == EventType::StormBegan;
            taken += e.type == EventType::SiteTaken;
        }
        if (argc > 5 && t % 6000 == 5999) {
            int n[4] = {}, grown = 0; for (const Plant& p : s.plants()) { n[p.kind]++; grown += p.growth == 255; }
            std::printf("%3d min: air %d per mille, plants %d/%d/%d squares, %d grown; giving", t / 1200 + 1, s.air(), n[1], n[2], n[3], grown);
            for (u8 p = 0; p < s.players(); p++) std::printf(" %d", s.leaves(p).air);
            std::printf("; water %d mm\n", int(s.waterFallen() / kSupply));
        }
        if (argc > 5 && t % 6000 == 5999) for (u8 p = 0; p < s.players(); p++) {
            const Colony& c = s.colony(p);
            int n = 0, r = 0, f = 0; for (const Building& b : s.buildings()) n += b.owner == p; for (const Unit& u : s.units()) if (u.owner == p) (s.flies(u) ? f : r)++;
            int dep[3] = {}, left[3] = {}, open[3] = {}, dig = 0, idle = 0, kinds[16] = {}; for (const Deposit& q : s.deposits()) { dep[q.kind] += q.amount > 0; left[q.kind] += q.amount; open[q.kind] += q.amount > 0 && !q.extractor && s.explored(p, q.pos); }
            for (const Building& b : s.buildings()) if (b.owner == p) { kinds[b.type]++; dig += b.deposit && b.running == Running::Working; } for (const Unit& u : s.units()) idle += u.owner == p && u.work.job == Job::None;
            std::printf("     has"); for (size_t k = 1; k < d.buildings.size(); k++) std::printf(" %s %d", d.buildings[k].id.substr(0, 5).c_str(), kinds[k]); std::printf("; digging %d, idle %d; deposits %d/%d/%d left %d/%d/%d open to it %d/%d/%d\n", dig, idle, dep[0], dep[1], dep[2], left[0], left[1], left[2], open[0], open[1], open[2]);
            std::printf("  %2d min, colony %d: age %d, %d people, %d buildings, %d rovers, %d drones, stock %d/%d/%d of %d, food %d, air %d, power %d/%d, techs %d, terraform %d, blocked %d\n", t / 1200 + 1, p, c.age, c.people, n, r, f, c.whole(Ice), c.whole(Regolith), c.whole(Metals), c.capacity, c.wholeFood(), c.wholeOxygen(), c.powerUse, c.powerMake, c.techCount(), int(c.terraform / kSupply), int(s.canAdvance(p)));
        }
    }
    static const char* const how[] = {"no winner", "terraforming", "people", "key sites", "last one left"};
    std::printf("map %d, %s: %s by colony %d after %d min; sites changed hands %d times; step %.2f ms, slowest %.1f; %016llx\n", int(cfg.seed), d.match.levels[size_t(cfg.level)].name.c_str(), how[int(s.result().how)], int(s.result().winner), t / 1200, taken, all / t, worst, (unsigned long long)s.hash());
    for (u8 p = 0; p < s.players(); p++) std::printf("  colony %d: ages at %d/%d/%d s, %d people, lost %d, terraform %d\n", p, aged[p][1], aged[p][2], aged[p][3], s.colony(p).people, lost[p], int(s.colony(p).terraform / kSupply));
    std::printf("  climate, min: moss %.1f clouds %.1f bushes %.1f rain %.1f (fell %.1f) trees %.1f thunder %.1f; air %d, %d showers, %d dust storms, %d mm\n", came[SMoss], came[SClouds], came[SBushes], came[SRain], firstRain, came[STrees], came[SThunder], s.air(), showers, dusty, int(s.waterFallen() / kSupply));
    std::printf("  steps over 4/8/16/33 ms: %d/%d/%d/%d of %d\n", slow[0], slow[1], slow[2], slow[3], t);
    if (lost[0] + lost[1] + lost[2] + lost[3]) std::printf("  causes: air %d water %d food %d cold %d\n", why[0], why[1], why[2], why[3]);
}

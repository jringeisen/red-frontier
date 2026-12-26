// Sends 500 rovers across many random maps. Usage: crowd_sweep FIRST LAST
#include "sim/sim.h"
#include <algorithm>
#include <cstdio>
#include <cstdlib>
using namespace rf;
int main(int argc, char** argv) {
    if (argc < 3) return 2;
    const GameData d = GameData::load(RF_SOURCE_DIR "/data");
    bool ok = true;
    for (int seed = std::atoi(argv[1]); seed <= std::atoi(argv[2]); seed++) {
        Sim s(d, {u64(seed), 500});
        const Terrain& t = s.terrain();
        const Vec2i st = t.start(), k = Terrain::cellOf(st);
        Command c;
        for (const Unit& u : s.units()) c.units.push_back(u.id);
        c.target = {st.x < kWorldSize / 2 ? kWorldSize * 4 / 5 : kWorldSize / 5, st.y < kWorldSize / 2 ? kWorldSize * 4 / 5 : kWorldSize / 5};
        const Vec2i goal = Terrain::cellCentre(t.nearestInRegion(c.target, t.region(Terrain::cellIndex(k.x, k.y))));
        s.queue(c);
        int tick = 0, moving = 0, most = 0, far = 0, worst = 0;
        do {
            s.step();
            moving = 0;
            for (const Unit& u : s.units()) moving += u.state == UnitState::Moving;
            if (!most && moving <= 25) most = tick;
        } while (moving && ++tick < 9000);
        for (const Unit& u : s.units()) { far += dist(u.pos, u.slot) > 25 * kMetre; worst = std::max(worst, dist(u.pos, u.slot)); }
        std::printf("map %d: %d m, 95%% parked after %d s, all after %d s, %d stopped over 25 m short (worst %d m)%s\n", seed, dist(st, goal) / kMetre, most / 20, tick / 20, far, worst / kMetre, moving ? "  NEVER SETTLED" : "");
        ok = ok && !moving && far <= 10; // at most 2% may give up early
    }
    return ok ? 0 : 1;
}

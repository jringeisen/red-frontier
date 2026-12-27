// What becomes of a colony once the air of Mars can be breathed: domes come down one after the other, and homes like those
// on Earth go up in their place. Only to look at: a home does all that a dome did. It follows from the air alone, so it is
// the same for everybody and need not be saved.
#pragma once
#include "sim/fixed.h"

namespace rf {
class City {
public:
    static constexpr int kStyles = 3;             // family houses, town houses, apartments
    static constexpr i32 kBreathable = 1000;      // per mille
    static constexpr int kSpread = 45, kDown = 4, kUp = 10; // seconds: until the last dome begins, for a dome to come down, for homes to go up
    bool look(i32 air, u32 tick);                 // after every step. True at the moment when the air has become breathable
    void found() { known_ = open_ = done_ = true; } // everything stands already
    void forget() { *this = City{}; }             // another game
    bool open() const { return open_; }
    struct Stand { float dome = 1, homes = 0; };  // the part of each that stands, 0..1; never both
    Stand stand(u32 id, double tick) const;
    float buried(double tick) const;              // how far the pipes have sunk into the ground, 0..1
    static int style(Vec2i at);                   // which homes go up in this place
private:
    bool known_ = false, open_ = false, done_ = false; // done: it was so when the game was opened, and nothing is left to be seen of it
    u32 since_ = 0;
};
} // namespace rf

// The story of a colony: a chapter for every age, and what to do next in it. Worked out from the state of the game alone, so
// that nothing has to be saved and any game, also an old one, finds its place. Only for the screen: the rules know nothing of it.
#pragma once
#include "sim/sim.h"
#include <string>
#include <vector>

namespace rf {
struct Goal {
    std::string text, why;
    i64 have = 0, want = 1;                   // reached when have >= want; shown as numbers when want > 1
    std::string building;                     // what to build for it, to point at in the build menu
    bool wait = false;                        // comes by itself: anything else to do is shown first
    bool open = true;                         // can be worked on now
    bool percent = false;
    bool done() const { return have >= want; }
};
struct Told { bool chosen = true, digging = true; }; // what the player has done that the rules do not know: rovers chosen, or sent to work
struct ChapterText { const char *name, *question, *won, *next; }; // won, next: for the card when it begins

constexpr int kChapters = 6;
const ChapterText& chapterText(int chapter);
int chapterOf(const Sim& s, u8 player);       // 0 .. kChapters - 1
std::vector<Goal> goalsOf(const Sim& s, u8 player, Told told = {});
std::string waitsFor(const Sim& s, u8 player); // what a city has to have before anybody else comes; empty: nothing is missing
i32 cityCrowd(const Sim& s);                  // so many people the space age needs; in a team, all of them together
std::string shipSays(const Sim& s, u8 player); // how it goes with the supplies for the ship; empty before there is a launch site
int nextGoal(const std::vector<Goal>& goals); // -1: all are reached
int yearOf(const Sim& s);                     // years go by with the days, and faster while the air thickens
constexpr int kFirstYear = 2091;
} // namespace rf

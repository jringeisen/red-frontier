// Saved games and settings on disk. No window needed.
#pragma once
#include "sim/bytes.h"
#include <string>
#include <vector>

namespace rf {
enum class SaveKind : u8 { Own, Automatic, Quick };
struct SaveInfo { // what the list shows
    SaveKind kind = SaveKind::Own;
    i64 when = 0;             // milliseconds since 1970
    u64 seed = 0;
    u32 tick = 0;
    u8 players = 0;
    i32 people = 0;
    std::string age;
    bool team = false;        // a shared game, which all can go on with; found in the match itself
    std::string file;         // full path; not in the file itself
};
struct SaveFile { SaveInfo info; u64 rules = 0; Bytes sim, view; }; // view: camera, groups, what is remembered of the map
// All throw std::runtime_error with a sentence for the player.
void writeSave(const std::string& path, const SaveFile& s); // the old file stays until the new one is complete
SaveFile readSave(const std::string& path);
std::vector<SaveInfo> listSaves(const std::string& dir);     // newest first; damaged files are left out
std::string savePath(const std::string& dir, SaveKind kind, i64 now); // where the next one goes. Three automatic ones take turns

struct Settings {
    int volume = 2;           // 0 off, 1 low, 2 full
    bool edgeScroll = true, fullscreen = false, large = false, low = false, guide = true; // large: bigger interface. low: simpler graphics. guide: the line with the next goal is unfolded
    bool tray = true;                         // the row of buildings is open
    int map = 1;                              // the small map: 0 folded away, 1 small, 2 large
    int beginning = 2;                        // of a solo match: 2 on Earth, 1 at the landing, 0 on Mars
    std::string name = "Player", address;
    void load(const std::string& path); // what is missing or odd keeps its usual value
    bool save(const std::string& path) const;
};
} // namespace rf

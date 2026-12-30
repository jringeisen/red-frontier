#include "client/savefile.h"
#include "sim/sim.h"
#include <algorithm>
#include <bit>
#include <charconv>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <sstream>

namespace rf {
namespace fs = std::filesystem;
static constexpr u32 kMagic = 0x56534652; // "RFSV"
static fs::path at(const std::string& p) { return fs::path(std::u8string(p.begin(), p.end())); }
static std::string text(const fs::path& p) { const auto s = p.u8string(); return {s.begin(), s.end()}; }
template <class A> static void archive(A& a, SaveInfo& i) { a(i.kind); a(i.when); a(i.seed); a(i.tick); a(i.players); a(i.people); a(i.age); }

static bool putFile(const std::string& path, const char* data, size_t n) {
    std::error_code ec;
    fs::create_directories(at(path).parent_path(), ec);
    const fs::path half = at(path + ".new");
    { std::ofstream f(half, std::ios::binary | std::ios::trunc); f.write(data, static_cast<std::streamsize>(n)); f.close(); if (!f) { fs::remove(half, ec); return false; } }
    fs::rename(half, at(path), ec);
    return !ec;
}
void writeSave(const std::string& path, const SaveFile& s) {
    Writer w;
    w.put(kMagic);
    SaveInfo i = s.info;
    archive(w, i);
    w.put(s.rules); w.block(s.sim); w.block(s.view);
    w.put(digestOf(w.out));
    if (!putFile(path, reinterpret_cast<const char*>(w.out.data()), w.out.size())) throw std::runtime_error("The game could not be saved. Is the disk full?");
}
SaveFile readSave(const std::string& path) {
    std::ifstream f(at(path), std::ios::binary);
    if (!f) throw std::runtime_error("The saved game is not there any more");
    const Bytes b{std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>()};
    try {
        if (b.size() < 12) throw std::runtime_error("short");
        Reader end{std::span(b).last(8)};
        if (end.get<u64>() != digestOf(std::span(b).first(b.size() - 8))) throw std::runtime_error("changed");
        Reader r{std::span(b).first(b.size() - 8)};
        SaveFile s;
        if (r.get<u32>() != kMagic) throw std::runtime_error("not a save");
        archive(r, s.info);
        if (s.info.kind > SaveKind::Quick) throw std::runtime_error("bad data");
        r(s.rules); s.sim = r.block(50u << 20); s.view = r.block(10u << 20);
        s.info.file = path;
        s.info.team = savedByTeam(s.sim);
        return s;
    } catch (const std::runtime_error&) { throw std::runtime_error("The saved game is damaged"); }
}
std::vector<SaveInfo> listSaves(const std::string& dir) {
    std::vector<SaveInfo> v;
    std::error_code ec;
    for (fs::directory_iterator i(at(dir), ec), end; !ec && i != end; i.increment(ec)) {
        if (i->path().extension() != ".rfsave") continue;
        try { v.push_back(readSave(text(i->path())).info); } catch (const std::runtime_error&) {}
    }
    std::sort(v.begin(), v.end(), [](const SaveInfo& a, const SaveInfo& b) { return a.when != b.when ? a.when > b.when : a.file > b.file; });
    return v;
}
std::string savePath(const std::string& dir, SaveKind kind, i64 now) {
    std::error_code ec;
    if (kind == SaveKind::Quick) return dir + "/quick.rfsave";
    if (kind == SaveKind::Automatic) { // the oldest of three gives way
        std::string best;
        i64 oldest = INT64_MAX;
        for (int i = 1; i <= 3; i++) {
            const std::string p = dir + "/auto-" + std::to_string(i) + ".rfsave";
            i64 t = -1;
            try { t = readSave(p).info.when; } catch (const std::runtime_error&) {}
            if (t < oldest) { oldest = t; best = p; }
        }
        return best;
    }
    for (int n = 0;; n++) if (const std::string p = dir + "/game-" + std::to_string(now) + (n ? "-" + std::to_string(n) : "") + ".rfsave"; !fs::exists(at(p), ec)) return p;
}

int Settings::toOpen() const { return std::max(0, std::popcount(reached) - std::popcount(regions)); }
bool Settings::reach(size_t region, bool launch) {
    if (region >= 16) return false;
    const u32 bit = 1u << (region * 2 + launch);
    if (reached & bit) return false;
    reached |= bit;
    return true;
}
void Settings::load(const std::string& path) {
    std::ifstream f(at(path));
    for (std::string l; std::getline(f, l);) {
        if (!l.empty() && l.back() == '\r') l.pop_back();
        const size_t e = l.find('=');
        if (e == std::string::npos) continue;
        const std::string k = l.substr(0, e), v = l.substr(e + 1);
        const bool on = v == "1";
        if (k == "volume" && v.size() == 1 && v[0] >= '0' && v[0] <= '2') volume = v[0] - '0';
        else if (k == "edge_scroll") edgeScroll = on;
        else if (k == "fullscreen") fullscreen = on;
        else if (k == "large") large = on;
        else if (k == "low_graphics") low = on;
        else if (k == "goals") guide = on;
        else if (k == "tray") tray = on;
        else if (k == "map" && v.size() == 1 && v[0] >= '0' && v[0] <= '2') map = v[0] - '0';
        else if (k == "beginning" && v.size() == 1 && v[0] >= '0' && v[0] <= '2') beginning = v[0] - '0';
        else if (k == "counted") counted = on;
        else if (k == "reached" || k == "regions") std::from_chars(v.data(), v.data() + v.size(), k == "reached" ? reached : regions);
        else if (k == "name" && !v.empty()) name = v.substr(0, 14);
        else if (k == "address") address = v.substr(0, 40);
    }
}
bool Settings::save(const std::string& path) const {
    std::ostringstream o;
    o << "volume=" << volume << "\nreached=" << reached << "\nregions=" << regions << "\ncounted=" << counted << "\nedge_scroll=" << edgeScroll << "\nfullscreen=" << fullscreen << "\nlarge=" << large << "\nlow_graphics=" << low << "\ngoals=" << guide << "\ntray=" << tray << "\nmap=" << map << "\nbeginning=" << beginning << "\nname=" << name << "\naddress=" << address << "\n";
    return putFile(path, o.str().data(), o.str().size());
}
} // namespace rf

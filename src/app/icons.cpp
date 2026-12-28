// The pictures of buildings, piles and the drone in the menus, taken of the game's own models: --icons FILE.png. The flat symbols stay as they are
// Each model is drawn on black and on white; the difference tells how much of the background shows through.
#include "app/game.h"
#include "client/launchsite.h"
#include "stb_image.h"
#include <algorithm>
#include <cmath>
#include <cstdio>

namespace rf {
int makeIcons(Renderer& r, const std::string& assets, const std::string& file) {
    constexpr int kSide = 1200, kCell = 192, kRow = 5;
    struct Icon { int cell; const char* model; };
    static const Icon icons[] = {{0, "lander"}, {1, "solar"}, {2, "extractor"}, {3, "greenhouse"}, {4, "refinery"}, {5, "storage"}, {6, "dome"}, {7, "dep_ice"}, {8, "dep_regolith"}, {9, "dep_metals"},
        {14, "battery"}, {15, "garage"}, {16, "lab"}, {17, "pad"}, {18, "atmosphere"}, {30, "reactor"}, {32, "dronepad"}, {33, "drone"}, {34, "pump"}, {35, "home_villas"}, {36, "city_lander"}, {37, "city_greenhouse"},
        {38, "city_storage"}, {39, "city_battery"}, {40, "city_refinery"}, {41, "city_garage"}, {42, "city_lab"}, {44, "marina"}, {45, "airport"}, {46, "school"}, {47, "clinic"}, {48, "orchard"}, {49, "launchsite"}};
    int w = 0, h = 0, n = 0;
    stbi_uc* old = stbi_load((assets + "/ui/icons.png").c_str(), &w, &h, &n, 4);
    if (!old) fatal("Missing assets/ui/icons.png");
    std::vector<uint8_t> sheet(old, old + size_t(w) * size_t(h) * 4);
    stbi_image_free(old);

    const Ground ground{};
    r.studio = 1; r.showUi = false; r.renderScale = 1; r.back.kind = Backdrop::Pad; // no red dust and no red light from below
    r.air = Atmosphere{}; r.air.sunDir = {0.10f, 0.72f, 0.68f}; r.air.sun = glm::vec3(1.0f, 0.95f, 0.88f) * 4.6f; r.air.ambient = glm::vec3(1.5f); r.air.glow = 0; r.air.haze = 0;
    r.air.low = {0.62f, 0.66f, 0.70f}; r.air.high = {0.40f, 0.50f, 0.62f};
    Camera cam;
    const auto shot = [&](float studio) {
        r.studio = studio;
        r.draw(cam, ground, kSide, kSide, 0, false);
        SDL_WaitForGPUIdle(r.gpu.dev);
        return r.pixels();
    };
    for (const Icon& icon : icons) {
        const int model = r.model(icon.model);
        if (model < 0) fatal(std::string("No model for the picture of ") + icon.model);
        const glm::vec3 at(512, 0, 512), team = kTeam[0];
        r.models.clear();
        const bool pile = icon.cell >= 7 && icon.cell <= 9, drone = icon.cell == 33;
        r.models.push_back({model, at, {0, 0, 0, 1}, pile ? glm::vec3(1) : team, 1, 800, true, true});
        const bool port = icon.cell == 45;
        if (port) { // seen from the runway, with a plane on it
            r.models[0].rot = {0, 1, 0, 0};
            const glm::vec3 p = at + glm::vec3(3, kPlaneDeck, -kRunwayZ);
            r.models.push_back({r.model("plane"), p, {0, 0, 0, 1}, team, 1, 800, false, true});
            for (float side : {-1.f, 1.f}) r.models.push_back({r.model("propeller"), p + glm::vec3(2.35f, 2.28f, side * 2.1f), {0.2f, 0, 0, 0.98f}, team, 1, 800, false, true});
        }
        if (icon.cell == 49) for (const char* top : {"launch_crane", "launch_arms"}) r.models.push_back({r.model(top), at + glm::vec3(kTowerX, 0, 0), {0, 0, 0, 1}, team, 1, 800, true, true});
        if (icon.cell == 49) for (int k = 0; k < kRocketParts; k++) r.models.push_back({r.model("rocket" + std::to_string(k)), at + glm::vec3(kRocketX, kRocketDeck, 0), {0, 0, 0, 1}, team, 1, 800, true, true});
        if (drone || icon.cell == 32) { // rotors; on the pad stands one drone
            const float size = drone ? 1.f : kDroneSize;
            const glm::vec3 foot = drone ? at : at + glm::vec3(2.75f, 0.53f, 2.75f);
            if (!drone) r.models.push_back({r.model("drone"), foot, {0, 0, 0, 1}, team, size});
            for (int k = 0; k < 4; k++) r.models.push_back({r.model("drone_rotor"), foot + glm::vec3(k & 1 ? kDroneArm : -kDroneArm, kDroneHub, k & 2 ? kDroneArm : -kDroneArm) * size, {0, std::sin(0.4f), 0, std::cos(0.4f)}, team, size});
        }
        std::vector<uint8_t> black, white, none;
        int x0 = 0, x1 = 0, y0 = 0, y1 = 0;
        float away = 60; const float mid = r.modelHeight(model) * 0.35f;
        for (int tries = 0; tries < 12; tries++) { // from far enough away for a calm perspective, and near enough to fill the picture
            const glm::vec3 look = at + glm::vec3(0, mid, 0);
            cam.film(look + glm::normalize(glm::vec3(22, 24, 26)) * away, look, {kSide, kSide});
            black = shot(1);
            x0 = y0 = kSide; x1 = y1 = -1;
            for (int y = 0; y < kSide; y++) for (int x = 0; x < kSide; x++) { const uint8_t* p = &black[size_t(y * kSide + x) * 4]; if (p[0] + p[1] + p[2] > 12) { x0 = std::min(x0, x); x1 = std::max(x1, x); y0 = std::min(y0, y); y1 = std::max(y1, y); } }
            const bool cut = x0 < 4 || y0 < 4 || x1 > kSide - 5 || y1 > kSide - 5;
            const float part = float(std::max(x1 - x0, y1 - y0)) / float(kSide);
            if (x1 < 0) fatal(std::string("Nothing to see of ") + icon.model);
            if (cut) away *= 1.6f; else if (part < 0.55f) away *= std::max(0.35f, part / 0.72f); else break;
        }
        white = shot(2);
        auto kept = std::move(r.models); r.models.clear(); none = shot(2);
        // Cut out a square round it and make it small
        const float side = float(std::max(x1 - x0, y1 - y0) + 1) * (port ? 0.42f : 1.05f), cx = float(x0 + x1 + 1) / 2, cy = float(y0 + y1 + 1) / 2, step = side / kCell;
        for (int j = 0; j < kCell; j++) for (int i = 0; i < kCell; i++) {
            glm::vec4 sum(0);
            constexpr int k = 5;
            for (int v = 0; v < k; v++) for (int u = 0; u < k; u++) {
                const int x = int(cx - side / 2 + (float(i) + (float(u) + 0.5f) / k) * step), y = int(cy - side / 2 + (float(j) + (float(v) + 0.5f) / k) * step);
                if (x < 0 || y < 0 || x >= kSide || y >= kSide) continue;
                const size_t o = size_t(y * kSide + x) * 4;
                const float seen = float(none[o] + none[o + 1] + none[o + 2]), a = std::clamp(1 - (float(white[o] + white[o + 1] + white[o + 2]) - float(black[o] + black[o + 1] + black[o + 2])) / std::max(1.f, seen), 0.f, 1.f);
                if (a > 0.02f) sum += glm::vec4(glm::vec3(black[o], black[o + 1], black[o + 2]), a);
            }
            uint8_t* to = &sheet[(size_t(icon.cell / kRow * kCell + j) * size_t(w) + size_t(icon.cell % kRow * kCell + i)) * 4];
            for (int c = 0; c < 3; c++) to[c] = uint8_t(std::clamp(sum[c] / std::max(sum.w, 1e-3f) + 0.5f, 0.f, 255.f)); // the sheet keeps the colour itself
            to[3] = uint8_t(sum.w / 25 * 255 + 0.5f);
        }
        std::printf("%-16s from %.0f m\n", icon.model, double(away));
    }
    const bool ok = Gpu::writePng(file, sheet, uint32_t(w), uint32_t(h), true);
    r.shutdown();
    return ok ? 0 : 1;
}
} // namespace rf

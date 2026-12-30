// Loading: .glb models and ground textures.
#include "app/renderer.h"
#include "stb_image.h"
#include <algorithm>
#include <cmath>
#include <cstring>
#include <map>
#include <thread>
#include <glm/gtc/type_ptr.hpp>
#define CGLTF_IMPLEMENTATION
#if defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Weverything"
#endif
#include "cgltf.h"
#if defined(__clang__)
#pragma clang diagnostic pop
#endif

namespace rf {
struct MeshVertex { glm::vec3 pos, normal; uint8_t color[4], mat[4]; glm::vec4 pivot; };
static_assert(sizeof(MeshVertex) == 48);

struct MeshData { std::vector<MeshVertex> v; std::vector<uint32_t> i; };

static uint8_t u8n(float f) { return static_cast<uint8_t>(std::clamp(f, 0.f, 1.f) * 255.f + 0.5f); }

// Appends a node's mesh, with its material folded into the vertices.
static void append(MeshData& out, const cgltf_node& node, float joint) {
    float m[16];
    cgltf_node_transform_world(&node, m);
    const glm::mat4 M = glm::make_mat4(m);
    const glm::vec4 pivot(m[12], m[13], m[14], joint);
    for (size_t p = 0; p < node.mesh->primitives_count; p++) {
        const cgltf_primitive& prim = node.mesh->primitives[p];
        const cgltf_accessor *pos = nullptr, *nor = nullptr, *col = nullptr;
        for (size_t a = 0; a < prim.attributes_count; a++) {
            const auto& at = prim.attributes[a];
            if (at.type == cgltf_attribute_type_position) pos = at.data;
            if (at.type == cgltf_attribute_type_normal) nor = at.data;
            if (at.type == cgltf_attribute_type_color && at.index == 0) col = at.data;
        }
        if (!pos || !nor || !prim.indices) continue;
        glm::vec3 base(0.6f), glow(0);
        float rough = 0.8f, metal = 0, strength = 1;
        bool team = false;
        uint8_t skin = 0;                         // what the surface is like, see mesh.frag
        if (const cgltf_material* mt = prim.material) {
            base = glm::make_vec3(mt->pbr_metallic_roughness.base_color_factor);
            rough = mt->pbr_metallic_roughness.roughness_factor; metal = mt->pbr_metallic_roughness.metallic_factor;
            glow = glm::make_vec3(mt->emissive_factor);
            if (mt->has_emissive_strength) strength = mt->emissive_strength.emissive_strength;
            const std::string name = mt->name ? mt->name : "";
            const size_t cut = name.find('@');
            team = name.substr(0, cut) == "team";
            if (cut != std::string::npos) {
                static const char* const skins[] = {"panel", "ribs", "concrete", "brick", "stucco", "slate", "paving", "round", "window", "turf", "leaves", "soil", "cells", "sand", "foil", "scorch", "worn", "cloth", "rock", "grit", "ice"}; // from 1, as in mesh.frag
                for (size_t k = 0; k < std::size(skins); k++) if (name.substr(cut + 1) == skins[k]) skin = static_cast<uint8_t>(k + 1);
                if (!skin) fatal("Unknown surface: " + name);
            }
        }
        const auto first = static_cast<uint32_t>(out.v.size());
        for (size_t k = 0; k < pos->count; k++) {
            MeshVertex v{};
            float t[4] = {1, 1, 1, 1};
            cgltf_accessor_read_float(pos, k, t, 3); v.pos = glm::vec3(M * glm::vec4(t[0], t[1], t[2], 1));
            cgltf_accessor_read_float(nor, k, t, 3); v.normal = glm::normalize(glm::mat3(M) * glm::vec3(t[0], t[1], t[2]));
            t[0] = 1;
            if (col) cgltf_accessor_read_float(col, k, t, 4);
            for (int c = 0; c < 3; c++) v.color[c] = u8n(std::sqrt(base[c]));
            v.color[3] = u8n(t[0]);
            v.mat[0] = u8n(rough); v.mat[1] = u8n(metal); v.mat[2] = u8n(std::max({glow.x, glow.y, glow.z}) * strength / 8.f); v.mat[3] = static_cast<uint8_t>(skin + (team ? 128 : 0));
            v.pivot = pivot;
            out.v.push_back(v);
        }
        for (size_t k = 0; k < prim.indices->count; k++) out.i.push_back(first + static_cast<uint32_t>(cgltf_accessor_read_index(prim.indices, k)));
    }
}

void Renderer::loadModels(const std::string& dir) {
    const auto open = [&](const char* file) {
        cgltf_options opt{};
        cgltf_data* d = nullptr;
        const std::string path = dir + "/models/" + file;
        if (cgltf_parse_file(&opt, path.c_str(), &d) != cgltf_result_success || cgltf_load_buffers(&opt, d, path.c_str()) != cgltf_result_success) fatal("Cannot read " + path);
        return d;
    };
    const auto upload = [&](const MeshData& m) {
        if (m.i.empty()) fatal("A model part is missing");
        return Mesh{gpu.buffer(SDL_GPU_BUFFERUSAGE_VERTEX, m.v.data(), m.v.size() * sizeof(MeshVertex)),
                    gpu.buffer(SDL_GPU_BUFFERUSAGE_INDEX, m.i.data(), m.i.size() * 4), static_cast<uint32_t>(m.i.size())};
    };
    cgltf_data* living = open("living.glb"); // rovers, trucks and people: parts that move are nodes of their own
    const auto moving = [&](const std::string& who, std::initializer_list<std::pair<const char*, float>> parts) {
        MeshData m;
        for (const auto& [part, joint] : parts) for (size_t n = 0; n < living->nodes_count; n++)
            if (living->nodes[n].mesh && living->nodes[n].name && std::string(living->nodes[n].name).starts_with(who + part)) append(m, living->nodes[n], joint);
        return upload(m);
    };
    for (int k = 0; k < 2; k++) for (int l = 0; l < 3; l++) rover_[k][l] = moving((k ? "truck_lod" : "rover_lod") + std::to_string(l), {{"_body", 0.f}, {"_wheel", 1.f}, {"_bed", 7.f}});
    static const char* const looks[] = {"suit_lod", "a_lod", "b_lod"};
    for (int k = 0; k < 3; k++) for (int l = 0; l < 2; l++) person_[k][l] = moving(looks[k] + std::to_string(l), {{"_body", 8.f}, {"_legL", 2.f}, {"_legR", 3.f}, {"_armL", 4.f}, {"_armR", 5.f}, {"_tool", 6.f}});
    cgltf_free(living);
    cgltf_data* rocks = open("rocks.glb");
    for (int v = 0; v < 5; v++) for (int l = 0; l < 3; l++) {
        MeshData m;
        const std::string want = "rock" + std::to_string(v) + "_lod" + std::to_string(l);
        for (size_t n = 0; n < rocks->nodes_count; n++) if (rocks->nodes[n].name && want == rocks->nodes[n].name) append(m, rocks->nodes[n], 0);
        rock_[v][l] = upload(m);
    }
    cgltf_free(rocks);
    cgltf_data* plants = open("plants.glb");
    static const char* const sorts[kSorts] = {"willow", "juniper", "heath", "pine", "birch", "spruce", "grass"}; // three bushes, three trees
    for (int v = 0; v < kSorts; v++) for (int l = 0; l < 3; l++) {
        MeshData m;
        const std::string want = std::string(sorts[v]) + "_lod" + std::to_string(l);
        for (size_t n = 0; n < plants->nodes_count; n++) if (plants->nodes[n].name && want == plants->nodes[n].name) append(m, plants->nodes[n], 0);
        plant_[v][l] = upload(m);
    }
    for (int v : {0, 1, 3, 4, 6}) { // some of them once more as ordinary models, for the pictures from Earth: "wild_birch"
        Model out;
        out.name = std::string("wild_") + sorts[v];
        for (int l = 0; l < 2; l++) {
            MeshData m;
            const std::string want = std::string(sorts[v]) + "_lod" + std::to_string(l);
            for (size_t n = 0; n < plants->nodes_count; n++) if (plants->nodes[n].name && want == plants->nodes[n].name) append(m, plants->nodes[n], 0);
            for (size_t k = 0, n = m.i.size(); k + 2 < n; k += 3) { const uint32_t a = m.i[k], b = m.i[k + 1], c = m.i[k + 2]; m.i.insert(m.i.end(), {a, c, b}); } // leaves are seen from both sides
            for (const MeshVertex& q : m.v) { out.radius = std::max(out.radius, glm::length(q.pos)); out.top = std::max(out.top, q.pos.y); }
            out.lod[l] = upload(m);
        }
        models_.push_back(std::move(out));
    }
    cgltf_free(plants);
    for (const char* file : {"outdoors.glb", "real.glb", "base.glb", "town.glb", "port.glb", "civic.glb", "launch.glb", "rocket.glb", "buildings.glb", "earth.glb", "drone.glb", "pump.glb", "city.glb", "modern.glb", "marina.glb", "airport.glb"}) {
    cgltf_data* base = open(file);
    for (size_t n = 0; n < base->nodes_count; n++) {
        const std::string name = base->nodes[n].name ? base->nodes[n].name : "";
        if (!name.ends_with("_lod0")) continue;
        Model out;
        out.name = name.substr(0, name.size() - 5);
        for (const char* part : {"_lod0", "_lod1", "_glass"}) {
            MeshData m;
            for (size_t k = 0; k < base->nodes_count; k++) if (base->nodes[k].name && out.name + part == base->nodes[k].name) append(m, base->nodes[k], 0);
            if (part[1] == 'g' && m.i.empty()) continue;
            (part[1] == 'g' ? out.glass : out.lod[part[4] - '0']) = upload(m);
            for (const MeshVertex& v : m.v) { out.radius = std::max(out.radius, glm::length(v.pos)); out.top = std::max(out.top, v.pos.y); }
        }
        models_.push_back(std::move(out));
    }
    cgltf_free(base);
    }
}

// Sets of pictures as layers of two textures: colour, and normal.xy with roughness and shade. even: colours are scaled so that their average is 0.4
static void loadSets(const Gpu& gpu, const std::string& dir, const std::vector<std::string>& names, const std::string& res, bool even, SDL_GPUTexture*& colours, SDL_GPUTexture*& reliefs) {
    std::vector<std::vector<uint8_t>> albedo(names.size()), detail(names.size());
    std::vector<int> sizes(names.size(), 0);
    std::vector<std::thread> jobs;
    for (size_t i = 0; i < names.size(); i++) jobs.emplace_back([&, i] {
        int w = 0, h = 0, n = 0, w2 = 0, h2 = 0, w3 = 0, h3 = 0;
        const std::string base = dir + "/textures/" + names[i];
        stbi_uc* d = stbi_load((base + "_diff_" + res + ".jpg").c_str(), &w, &h, &n, 4);
        stbi_uc* nr = stbi_load((base + "_nor_gl_" + res + ".jpg").c_str(), &w2, &h2, &n, 3);
        stbi_uc* arm = stbi_load((base + "_arm_" + res + ".jpg").c_str(), &w3, &h3, &n, 3);
        if (d && nr && arm && w == h && w2 == w && h2 == h && w3 == w && h3 == h) {
            const size_t px = size_t(w) * size_t(h);
            albedo[i].assign(d, d + px * 4);
            if (even) for (size_t c = 0; c < 3; c++) {
                double sum = 0;
                for (size_t k = 0; k < px; k++) sum += std::pow(d[k * 4 + c] / 255.0, 2.2);
                const double gain = 0.4 * double(px) / std::max(sum, 1e-6);
                uint8_t to[256];
                for (int v = 0; v < 256; v++) to[v] = u8n(float(std::pow(std::min(1.0, std::pow(v / 255.0, 2.2) * gain), 1 / 2.2)));
                for (size_t k = 0; k < px; k++) albedo[i][k * 4 + c] = to[d[k * 4 + c]];
            }
            detail[i].resize(px * 4);
            for (size_t k = 0; k < px; k++) {
                detail[i][k * 4] = nr[k * 3]; detail[i][k * 4 + 1] = nr[k * 3 + 1];
                detail[i][k * 4 + 2] = arm[k * 3 + 1]; detail[i][k * 4 + 3] = arm[k * 3];
            }
            sizes[i] = w;
        }
        stbi_image_free(d); stbi_image_free(nr); stbi_image_free(arm);
    });
    for (auto& j : jobs) j.join();
    std::vector<const void*> a, d;
    for (size_t i = 0; i < names.size(); i++) {
        if (!sizes[i] || sizes[i] != sizes[0]) fatal("Cannot use textures for " + names[i]);
        a.push_back(albedo[i].data()); d.push_back(detail[i].data());
    }
    const uint32_t size = uint32_t(sizes[0]);
    colours = gpu.texture2D(SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM_SRGB, size, size, a, 4, true);
    reliefs = gpu.texture2D(SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM, size, size, d, 4, true);
}
void Renderer::loadTextures(const std::string& dir) {
    loadSets(gpu, dir, {"gravelly_sand", "sandy_gravel_02", "red_laterite_soil_stones", "cliff_side"}, "2k", false, albedo_, detail_);
    loadSets(gpu, dir, {"blue_metal_plate", "box_profile_metal_sheet", "concrete_wall_008", "red_brick", "white_stucco", "roof_slates_03", "concrete_pavement"}, "1k", true, skin_, relief_);
}
} // namespace rf

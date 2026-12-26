// The drawn ground: the simulation's 2 m heights smoothed to 1 m, with small visual detail.
// Floating point is fine here; nothing in this file feeds back into the simulation.
#pragma once
#include "sim/terrain.h"
#include <glm/glm.hpp>
#include <vector>

namespace rf {
inline glm::vec2 toMetres(Vec2i p) { return {float(p.x) / kMetre, float(p.y) / kMetre}; }
inline Vec2i toSim(glm::vec2 m) { return {static_cast<i32>(m.x * kMetre), static_cast<i32>(m.y * kMetre)}; }

struct GroundVertex { glm::vec3 pos; glm::vec3 normal; float ao; };
struct RockInstance { glm::vec3 pos; float scale; glm::vec4 rot; glm::vec4 tint; int variant; };

class Ground {
public:
    static constexpr int kQuads = 1024, kSide = kQuads + 1; // 1 m apart
    static constexpr int kChunk = 64, kChunks = kQuads / kChunk;
    void build(const Terrain& t, u64 seed);

    float height(float x, float z) const;
    glm::vec3 normal(float x, float z) const;
    // First hit of a ray with the ground (or with the plane y = lowest point outside the map).
    bool raycast(glm::vec3 origin, glm::vec3 dir, glm::vec3& hit) const;

    std::vector<GroundVertex> verts;                       // kSide * kSide
    std::vector<GroundVertex> outerVerts;                  // scenery beyond the map edge
    std::vector<uint32_t> outerIndices;
    std::vector<RockInstance> pebbles[kChunks * kChunks];  // decoration only
    std::vector<RockInstance> boulders;                    // these do block movement
    struct Bounds { float lo, hi; } bounds[kChunks * kChunks];
    float lowest = 0, highest = 0;
    u64 made = 0;                                          // different for every map

    // Index lists shared by all chunks, relative to a chunk's first vertex. Edges always use
    // full detail, so neighbouring chunks at different levels meet without cracks.
    static std::vector<uint32_t> chunkIndices(int step);
private:
    float at(int x, int z) const { return h_[size_t(z) * kSide + size_t(x)]; }
    std::vector<float> h_;
};
} // namespace rf

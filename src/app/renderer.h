#pragma once
#include "app/gpu.h"
#include "client/camera.h"
#include <array>
#include <deque>
#include <string>

namespace rf {
struct UnitDraw { glm::vec3 pos; glm::vec4 rot; glm::vec3 color; float wheel; };
struct DecalVertex { glm::vec3 pos; glm::vec4 uvk; glm::vec4 color; };
struct DustSprite { glm::vec4 a, b; };
struct UiVertex { glm::vec2 pos, uv; uint32_t color; };

// Immediate-mode 2D: rectangles and text, in pixels.
class UiCanvas {
public:
    void load(const std::string& assetDir);
    void begin() { verts.clear(); }
    void rect(float x, float y, float w, float h, uint32_t rgba);
    void frame(float x, float y, float w, float h, float t, uint32_t rgba);
    float text(float x, float y, float size, uint32_t rgba, const std::string& utf8); // y = top. Returns width.
    float textWidth(float size, const std::string& utf8) const;
    std::vector<UiVertex> verts;
    std::vector<uint8_t> atlas; int aw = 0, ah = 0;
private:
    struct Glyph { float x, y, w, h, ox, oy, adv; bool ok = false; };
    const Glyph& glyph(uint32_t cp) const;
    std::array<Glyph, 128> ascii_{};
    std::vector<std::pair<uint32_t, Glyph>> extra_;
    float size_ = 48;
};
constexpr uint32_t rgba(uint32_t hex, float a = 1) { // 0xRRGGBB
    return ((hex >> 16) & 255) | (hex & 0xff00) | ((hex & 255) << 16) | (uint32_t(a * 255.f + .5f) << 24);
}

struct RenderStats { uint32_t triangles = 0, draws = 0, unitsDrawn = 0; };

class Renderer {
public:
    void init(SDL_Window* window, bool debug, const std::string& assetDir, const Ground& ground);
    void shutdown();
    void setVsync(bool on);
    float renderScale = 1; // size of the 3D picture relative to the window; the interface stays full size

    // Per frame
    std::vector<UnitDraw> units;
    std::vector<DecalVertex> decals;       // triangles
    std::vector<DustSprite> dust;
    UiCanvas ui;
    void addTrack(const DecalVertex quad[4]); // kept until overwritten; fades by itself

    // Draws into an internal image, then shows it in the window unless `present` is false.
    // Returns a fence when asked, for timing.
    SDL_GPUFence* draw(const Camera& cam, const Ground& ground, uint32_t w, uint32_t h, float time, bool present, bool wantFence = false);
    bool screenshot(const std::string& path) const; // of the last frame drawn
    const RenderStats& stats() const { return stats_; }
    Gpu gpu;

private:
    struct Mesh { SDL_GPUBuffer *vb = nullptr, *ib = nullptr; uint32_t indices = 0; };
    struct Dynamic { SDL_GPUBuffer* buf = nullptr; SDL_GPUTransferBuffer* tb = nullptr; uint32_t cap = 0; SDL_GPUBufferUsageFlags usage = SDL_GPU_BUFFERUSAGE_VERTEX; };
    struct FrameU { glm::mat4 viewProj, lightVP; glm::vec4 camPos, sunDir, sunColor, misc; };
    void makePipelines();
    void makeTargets(uint32_t w, uint32_t h);
    void loadModels(const std::string& dir);
    void loadTextures(const std::string& dir);
    void uploadDynamic(SDL_GPUCopyPass* cp, Dynamic& d, const void* data, size_t bytes);
    void fitShadow(const Camera& cam, const Ground& g, FrameU& f) const;
    void drawTerrain(SDL_GPUCommandBuffer* cb, SDL_GPURenderPass* rp, const Camera& cam, const Ground& g, const glm::mat4* lightVP);
    void drawRocks(SDL_GPURenderPass* rp, const Camera& cam, const Ground& g, const glm::mat4* lightVP);
    void drawUnits(SDL_GPURenderPass* rp, bool shadow);
    void drawIndexed(SDL_GPURenderPass* rp, const Mesh& m, uint32_t instances, uint32_t firstInstance);

    SDL_GPUGraphicsPipeline *pTerrain_{}, *pTerrainSh_{}, *pMesh_{}, *pMeshSh_{}, *pRock_{}, *pSky_{}, *pDecal_{}, *pDust_{}, *pDown_{}, *pUp_{}, *pPost_{}, *pUi_{};
    SDL_GPUSampler *sShadow_{}, *sAniso_{}, *sLinear_{};
    SDL_GPUTexture *shadow_{}, *albedo_{}, *detail_{}, *font_{}, *msColor_{}, *msDepth_{}, *hdr_{}, *final_{};
    std::vector<SDL_GPUTexture*> bloom_;
    std::vector<glm::uvec2> bloomSize_;
    uint32_t w_ = 0, h_ = 0, rw_ = 0, rh_ = 0; // window and 3D picture size
    Mesh terrainLod_[4], outer_, rover_[3], rock_[5][3];
    SDL_GPUBuffer *terrainVb_{}, *pebbleVb_{}, *boulderVb_{}, *trackVb_{}, *trackIb_{};
    struct Range { uint32_t first = 0, count = 0; };
    Range pebble_[Ground::kChunks * Ground::kChunks][5], boulder_[5];
    Dynamic dUnits_, dDecals_, dDust_, dUi_;
    uint32_t unitCount_[3]{}, unitFirst_[3]{}, unitShadowCount_ = 0, unitShadowFirst_ = 0;
    static constexpr uint32_t kTracks = 24000;
    uint32_t trackNext_ = 0, trackUsed_ = 0;
    std::vector<DecalVertex> trackNew_;
    RenderStats stats_;
};
} // namespace rf

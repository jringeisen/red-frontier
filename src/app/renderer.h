#pragma once
#include "app/gpu.h"
#include "client/camera.h"
#include <array>
#include <deque>
#include <string>

namespace rf {
struct UnitDraw { glm::vec3 pos; glm::vec4 rot; glm::vec3 color; float wheel; };
// Anything that is not a rover: buildings, deposits, pipes.
struct ModelDraw {
    int model; glm::vec3 pos; glm::vec4 rot; glm::vec3 color; float scale = 1;
    float top = 800;                     // nothing above this height is drawn (building in progress)
    bool lit = true, clean = false;      // lamps on; no red dust on it
    bool plan = false;                   // see-through preview
};
// One suited person. step: 10 * pose (0 stand, 1 walk, 2 dig, 3 carry) + 0..2 pi
struct PersonDraw { glm::vec3 pos; glm::vec4 rot; glm::vec3 color; float step; };
struct Lamp { glm::vec4 a, b; };         // x,z, reach, 1 = headlight; colour, direction
struct Atmosphere {                      // light of the moment; as it stands, a clear late afternoon
    glm::vec3 sunDir{-0.80f, 0.47f, -0.42f}, sun = glm::vec3(1.0f, 0.80f, 0.62f) * 5.2f, low{0.80f, 0.52f, 0.33f}, high{0.30f, 0.20f, 0.145f}, ambient{1};
    float glow = 1, stars = 0, storm = 0, lamps = 0, haze = 0.00085f, exposure = 1;
};
// Somewhere other than Mars: the whole background is painted by earth.frag, and Mars' ground is left out.
struct Backdrop {
    enum Kind { Mars, Pad, City, Dry, Space };
    float kind = Mars, height = 0;       // of the camera above the ground, km
    float smog = 0.3f, fire = 0;         // fire: how much the smoke is lit from below
    glm::vec2 shift{0};                  // metres from the drawn world to the real place
    float base = 0;                      // height of the shadows' middle in the drawn world
    struct Ball { glm::vec3 centre{0, 0, -1e3f}; float mars = 0; } ball[2]; // planets of radius 1, from the camera
    float spin = 0;
};
struct DecalVertex { glm::vec3 pos; glm::vec4 uvk; glm::vec4 color; };
struct DustSprite { glm::vec4 a, b; };
struct UiVertex { glm::vec2 pos, uv; uint32_t color; };

// Immediate-mode 2D: rectangles and text, in pixels.
class UiCanvas {
public:
    void load(const std::string& assetDir);
    void begin() { verts.clear(); pictureAt = SIZE_MAX; }
    void rect(float x, float y, float w, float h, uint32_t rgba);
    void frame(float x, float y, float w, float h, float t, uint32_t rgba);
    float text(float x, float y, float size, uint32_t rgba, const std::string& utf8); // y = top. Returns width.
    float textWidth(float size, const std::string& utf8) const;
    std::vector<UiVertex> verts;
    void icon(int n, float x, float y, float size, float alpha = 1, uint32_t rgb = 0xffffff); // from assets/ui/icons.png
    void line(glm::vec2 a, glm::vec2 b, float w, uint32_t rgba);
    void picture(float x, float y, float w, float h);   // the small map; one a frame
    size_t pictureAt = SIZE_MAX;
    std::vector<uint8_t> atlas; int aw = 0, ah = 0; // RGBA, colour multiplied by coverage
private:
    struct Glyph { float x, y, w, h, ox, oy, adv; bool ok = false; };
    const Glyph& glyph(uint32_t cp) const;
    std::array<Glyph, 128> ascii_{};
    std::vector<std::pair<uint32_t, Glyph>> extra_;
    float size_ = 48; int fontH_ = 0;
};
constexpr uint32_t rgba(uint32_t hex, float a = 1) { // 0xRRGGBB
    return ((hex >> 16) & 255) | (hex & 0xff00) | ((hex & 255) << 16) | (uint32_t(a * 255.f + .5f) << 24);
}

struct RenderStats { uint32_t triangles = 0, draws = 0, unitsDrawn = 0, people = 0; };

class Renderer {
public:
    void init(SDL_Window* window, bool debug, const std::string& assetDir, const Ground& ground);
    void shutdown();
    void setVsync(bool on);
    void setGround(const Ground& g);  // another map; draws must be given the ground set last
    u64 groundMade() const { return groundMade_; }
    float renderScale = 1; // size of the 3D picture relative to the window; the interface stays full size

    // Per frame
    std::vector<UnitDraw> units;
    std::vector<ModelDraw> models;
    std::vector<PersonDraw> people;
    std::vector<Lamp> lamps;
    Atmosphere air;
    Backdrop back;
    std::vector<DecalVertex> decals;       // triangles
    std::vector<DustSprite> dust;
    UiCanvas ui;
    static constexpr uint32_t kFogSide = 128, kMapSide = 256, kTownSide = 1024;
    void setFog(const std::vector<uint8_t>& rg) { fogNew_ = rg; }     // kFogSide squared: seen now, ever seen
    void setTown(const std::vector<uint8_t>& rgba) { townNew_ = rgba; } // one texel a metre: trodden, paved, green, burnt
    void setMap(const std::vector<uint8_t>& rgba) { mapNew_ = rgba; } // kMapSide squared: the small map
    int model(const std::string& name) const;   // -1 when there is none
    float modelHeight(int m) const { return models_[size_t(m)].top; }
    const void* drawnFor = nullptr;            // the game whose map and fog were sent last
    void clearTracks() { trackNext_ = trackUsed_ = 0; trackNew_.clear(); }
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
    struct FrameU { glm::mat4 viewProj, lightVP; glm::vec4 camPos, sunDir, sunColor, misc, skyLow, skyHigh, ambient, place, lightArea; };
    void makePipelines();
    void makeTargets(uint32_t w, uint32_t h);
    void loadModels(const std::string& dir);
    void loadTextures(const std::string& dir);
    void uploadDynamic(SDL_GPUCopyPass* cp, Dynamic& d, const void* data, size_t bytes);
    void fitShadow(const Camera& cam, const Ground& g, FrameU& f) const;
    void drawTerrain(SDL_GPUCommandBuffer* cb, SDL_GPURenderPass* rp, const Camera& cam, const Ground& g, const glm::mat4* lightVP);
    void drawRocks(SDL_GPURenderPass* rp, const Camera& cam, const Ground& g, const glm::mat4* lightVP);
    void drawUnits(SDL_GPURenderPass* rp, bool shadow);
    struct Model { std::string name; Mesh lod[2], glass; float radius = 0, top = 0; };
    struct Batch { const Mesh* mesh; uint32_t first, count; };
    void drawBatches(SDL_GPURenderPass* rp, const std::vector<Batch>& b);
    void drawIndexed(SDL_GPURenderPass* rp, const Mesh& m, uint32_t instances, uint32_t firstInstance);

    SDL_GPUGraphicsPipeline *pTerrain_{}, *pTerrainSh_{}, *pMesh_{}, *pRover_{}, *pMeshSh_{}, *pModelSh_{}, *pGlass_{}, *pRock_{}, *pSky_{}, *pEarth_{}, *pDecal_{}, *pDust_{}, *pDown_{}, *pUp_{}, *pPost_{}, *pUi_{}, *pLamp_{};
    SDL_GPUSampler *sShadow_{}, *sAniso_{}, *sLinear_{};
    SDL_GPUTexture *shadow_{}, *lampMap_{}, *fog_{}, *town_{}, *map_{}, *albedo_{}, *detail_{}, *font_{}, *msColor_{}, *msDepth_{}, *hdr_{}, *final_{};
    std::vector<SDL_GPUTexture*> bloom_;
    std::vector<glm::uvec2> bloomSize_;
    uint32_t w_ = 0, h_ = 0, rw_ = 0, rh_ = 0; // window and 3D picture size
    Mesh terrainLod_[4], outer_, rover_[3], suit_[2], rock_[5][3];
    SDL_GPUBuffer *terrainVb_{}, *pebbleVb_{}, *boulderVb_{}, *trackVb_{}, *trackIb_{};
    struct Range { uint32_t first = 0, count = 0; };
    Range pebble_[Ground::kChunks * Ground::kChunks][5], boulder_[5];
    Dynamic dUnits_, dDecals_, dDust_, dUi_, dLamps_;
    uint32_t unitCount_[3]{}, unitFirst_[3]{}, unitShadowCount_ = 0, unitShadowFirst_ = 0;
    std::vector<Model> models_;
    std::vector<Batch> solid_, clear_, cast_, crew_, crewCast_; // this frame's models: solid parts, see-through parts, shadows
    static constexpr uint32_t kTracks = 24000;
    u64 groundMade_ = 0;
    uint32_t trackNext_ = 0, trackUsed_ = 0;
    std::vector<DecalVertex> trackNew_;
    std::vector<uint8_t> fogNew_, mapNew_, townNew_;
    RenderStats stats_;
};
} // namespace rf

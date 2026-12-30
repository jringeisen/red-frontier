#pragma once
#include "app/gpu.h"
#include "client/brooks.h"
#include "client/camera.h"
#include <array>
#include <deque>
#include <string>

namespace rf {
struct UnitDraw { glm::vec3 pos; glm::vec4 rot; glm::vec3 color; float wheel; bool truck = false; float tip = 0; }; // tip: how far the bed of a truck is raised, in radians
// Anything that is not a rover: buildings, deposits, pipes.
struct ModelDraw {
    int model; glm::vec3 pos; glm::vec4 rot; glm::vec3 color; float scale = 1;
    float top = 800;                     // nothing above this height is drawn (building in progress)
    bool lit = true, clean = false;      // lamps on; no red dust on it
    bool plan = false;                   // see-through preview
    bool home = false;                   // a home of the green Mars: kept free of red dust altogether
    bool street = false;                 // stands in a city: its slab is concrete, not baked red soil
    float fine = 130;                    // with all its small parts from this many pixels on
};
// One person. look: 0 in a space suit, 1 and 2 in everyday clothes. step: 10 * pose (0 stand, 1 walk, 2 dig, 3 carry) + 0..2 pi
constexpr float kStep = 4.0f; // how far step goes on a metre, for somebody of size 1: matches the stride in mesh.vert, or feet would slide
struct PersonDraw { glm::vec3 pos; glm::vec4 rot; glm::vec3 color; float step; int look = 0; float size = 1; }; // size: children are smaller
struct Lamp { glm::vec4 a, b; };         // x,z, reach, 1 = headlight; colour, direction
struct Atmosphere {                      // light of the moment; as it stands, a clear late afternoon
    glm::vec3 sunDir{-0.80f, 0.47f, -0.42f}, sun = glm::vec3(1.0f, 0.80f, 0.62f) * 5.2f, low{0.80f, 0.52f, 0.33f}, high{0.30f, 0.20f, 0.145f}, ambient{1};
    float glow = 1, stars = 0, storm = 0, lamps = 0, haze = 0.00085f, exposure = 1;
};
// Somewhere other than Mars: the whole background is painted by earth.frag, and Mars' ground is left out.
struct Backdrop {
    enum Kind { Mars, Pad, City, Dry, Space, Home }; // Home: Mars turned green, from the air
    float kind = Mars, height = 0;       // of the camera above the ground, km
    float smog = 0.3f, fire = 0;         // fire: how much the smoke is lit from below
    glm::vec2 shift{0};                  // metres from the drawn world to the real place
    float base = 0;                      // height of the shadows' middle in the drawn world
    struct Ball { glm::vec3 centre{0, 0, 1e3f}; float kind = 0; } ball[2]; // planets of radius 1, from the camera (unused ones wait behind it). 0 Earth, 1 Mars, 2 green Mars, 3 Saturn, 4 Titan, 5 to 6 Earth growing green
    float spin = 0;
};
// A Mars that comes alive. All zero is the red Mars, which then costs nothing extra.
struct Living { float air = 0, cloud = 0, rain = 0, thunder = 0; }; // 0..1 each. The picture eases towards them
struct PlantCell { uint8_t kind = 0, growth = 0, grass = 0; }; // a square of 8 m. kind: 0 none, 1 moss, 2 bushes, 3 trees; grass: how well it grows there besides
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
    void box(float x, float y, float w, float h, float r, uint32_t top, uint32_t bottom);         // round corners, smooth edges
    void ring(float x, float y, float w, float h, float r, float t, uint32_t top, uint32_t bottom); // the outline of one
    void shadow(float x, float y, float w, float h, float r, float blur, float alpha);
    // Everything that floats over the scene looks alike. s: size of the interface. accent: colour of a line on top, or down the left side
    void panel(float x, float y, float w, float h, float s, float alpha, uint32_t accent = 0, bool left = false);
    void button(float x, float y, float w, float h, float s, uint32_t colour, bool over);
    void fade(float x, float y, float w, float h, uint32_t left, uint32_t right);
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

struct RenderStats { uint32_t triangles = 0, draws = 0, unitsDrawn = 0, people = 0, plants = 0; };

class Renderer {
public:
    void init(SDL_Window* window, bool debug, const std::string& assetDir, const Ground& ground);
    void shutdown();
    void setVsync(bool on);
    void setGround(const Ground& g);  // another map; draws must be given the ground set last
    u64 groundMade() const { return groundMade_; }
    bool contactShade = true;             // soft shade where things meet
    void setLow(bool on);                 // less work for a slower computer: 2x smoothing, no soft shade, simpler models sooner. Goes well with AutoScale::kLow
    float studio = 0;                     // above 0: nothing behind the models but black (1) or white (2), for icons.cpp
    float renderScale = 1; // size of the 3D picture relative to the window; the interface stays full size

    // Per frame
    float streets = 0;                    // 0 to 1: paved ways become streets with pavements
    std::vector<UnitDraw> units;
    std::vector<ModelDraw> models;
    std::vector<PersonDraw> people;
    std::vector<Lamp> lamps;
    Atmosphere air;
    glm::vec3 soil{1}, skyTint{1};       // the region of Mars
    Backdrop back;
    std::vector<DecalVertex> decals;       // triangles
    std::vector<DustSprite> dust;
    UiCanvas ui;
    bool showUi = true;                    // off for pictures without the interface
    static constexpr uint32_t kFogSide = 128, kMapSide = 256, kTownSide = 1024;
    void setFog(const std::vector<uint8_t>& rg) { fogNew_ = rg; }     // kFogSide squared: seen now, ever seen
    void setTown(const std::vector<uint8_t>& rgba) { townNew_ = rgba; } // one texel a metre: trodden, paved, green, burnt
    void setMap(const std::vector<uint8_t>& rgba) { mapNew_ = rgba; } // kMapSide squared: the small map
    int model(const std::string& name) const;   // -1 when there is none
    float modelHeight(int m) const { return models_[size_t(m)].top; }
    // What grows and flows. Kept until set again or until the ground changes; send it only when it changed.
    static constexpr uint32_t kPlantSide = 128, kWaterSide = 512;
    static constexpr float kDry = -1e4f;
    Living climate;                            // set at will, also every frame
    void snapClimate() { climateNew_ = true; } // no easing the next time: after loading a game
    void clearPlants(std::vector<glm::vec4> keepOut) { if (cells_.empty() && cellsNew_.empty()) return; keepOut_ = std::move(keepOut); plantsStale_ = true; } // only where nothing grows has changed
    void setPlants(std::vector<PlantCell> cells, std::vector<glm::vec4> keepOut = {}); // kPlantSide squared; keepOut: nothing grows in these x0, z0, x1, z1
    void setWater(std::vector<float> surface, std::vector<Stream> rivers);              // kWaterSide squared: height of the surface in metres, or kDry. Both empty: no water
    float carved(float x, float z) const {     // how far a river has cut into the drawn ground here, in metres
        if (carve_.empty() || x < 0 || z < 0 || x >= float(Ground::kQuads) || z >= float(Ground::kQuads)) return 0;
        const int ix = int(x), iz = int(z);
        const auto at = [&](int i, int k) { return carve_[size_t(k) * Ground::kSide + size_t(i)]; };
        return glm::mix(glm::mix(at(ix, iz), at(ix + 1, iz), x - float(ix)), glm::mix(at(ix, iz + 1), at(ix + 1, iz + 1), x - float(ix)), z - float(iz));
    }
    static float lightning(float time, float thunder, float* since = nullptr);         // 0..1; since: seconds since the last flash began, for the sound
    const void* drawnFor = nullptr;            // the game whose map and fog were sent last
    void clearTracks() { trackNext_ = trackUsed_ = 0; trackNew_.clear(); }
    void addTrack(const DecalVertex quad[4]); // kept until overwritten; fades by itself

    // Draws into an internal image, then shows it in the window unless `present` is false.
    // Returns a fence when asked, for timing.
    SDL_GPUFence* draw(const Camera& cam, const Ground& ground, uint32_t w, uint32_t h, float time, bool present, bool wantFence = false);
    std::vector<uint8_t> picture() const { return gpu.readback(final_, w_, h_); } // RGBA
    bool screenshot(const std::string& path) const; // of the last frame drawn
    std::vector<uint8_t> pixels() const;            // the same, RGBA from the top left
    const RenderStats& stats() const { return stats_; }
    Gpu gpu;

private:
    struct Mesh { SDL_GPUBuffer *vb = nullptr, *ib = nullptr; uint32_t indices = 0; };
    struct Dynamic { SDL_GPUBuffer* buf = nullptr; SDL_GPUTransferBuffer* tb = nullptr; uint32_t cap = 0; SDL_GPUBufferUsageFlags usage = SDL_GPU_BUFFERUSAGE_VERTEX; };
    struct FrameU { glm::mat4 viewProj, lightVP; glm::vec4 camPos, sunDir, sunColor, misc, skyLow, skyHigh, ambient, place, lightArea, life, life2, soil; };
    bool low_ = false;
    std::vector<SDL_GPUGraphicsPipeline*> made_; // all of them
    SDL_GPUSampleCount smoothing() const { return low_ ? SDL_GPU_SAMPLECOUNT_2 : SDL_GPU_SAMPLECOUNT_4; }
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
    // living.cpp: plants, weather and water
    void initLiving();
    void clearLiving();
    static std::vector<uint8_t> allDry();                        // the ground changed
    void updateClimate(float time, float zoom, Atmosphere& a);
    void updateWater(const Ground& g);
    void updatePlants(const Ground& g);
    void uploadPebbles(const Ground& g);
    void drawPlants(SDL_GPURenderPass* rp, const Camera& cam, const Ground& g, const glm::mat4* lightVP);

    SDL_GPUGraphicsPipeline *pSeen_{}, *pSeenGround_{}, *pContact_{}, *pContactBlur_{}, *pTerrain_{}, *pTerrainSh_{}, *pMesh_{}, *pRover_{}, *pMeshSh_{}, *pModelSh_{}, *pGlass_{}, *pRock_{}, *pSky_{}, *pEarth_{}, *pEarthNear_{}, *pSpace_{}, *pDecal_{}, *pDust_{}, *pDown_{}, *pUp_{}, *pPost_{}, *pUi_{}, *pLamp_{}, *pLand_{}, *pPlant_{}, *pPlantSh_{}, *pWater_{}, *pRain_{};
    SDL_GPUSampler *sShadow_{}, *sAniso_{}, *sLinear_{}, *sPoint_{};
    SDL_GPUTexture *shadow_{}, *lampMap_{}, *fog_{}, *town_{}, *map_{}, *albedo_{}, *detail_{}, *font_{}, *msColor_{}, *msDepth_{}, *hdr_{}, *final_{}, *deepMap_{}, *coverMap_{}, *ripple_{}, *skin_{}, *relief_{}, *seen_{}, *seenDepth_{}, *contact_{}, *contactRaw_{}, *open_{};
    std::vector<SDL_GPUTexture*> bloom_;
    std::vector<glm::uvec2> bloomSize_;
    uint32_t w_ = 0, h_ = 0, rw_ = 0, rh_ = 0; // window and 3D picture size
    Mesh terrainLod_[4], outer_, rover_[2][3], person_[3][2], rock_[5][3];
    SDL_GPUBuffer *terrainVb_{}, *pebbleVb_{}, *boulderVb_{}, *trackVb_{}, *trackIb_{};
    struct Range { uint32_t first = 0, count = 0; };
    Range pebble_[Ground::kChunks * Ground::kChunks][5], boulder_[5];
    Dynamic dUnits_, dDecals_, dDust_, dUi_, dLamps_;
    uint32_t unitCount_[2][3]{}, unitFirst_[2][3]{}, unitShadowCount_[2][3]{}, unitShadowFirst_[2][3]{}; // rovers, trucks
    std::vector<Model> models_;
    std::vector<Batch> solid_, clear_, cast_, crew_, crewCast_; // this frame's models: solid parts, see-through parts, shadows
    static constexpr uint32_t kTracks = 24000;
    u64 groundMade_ = 0;
    uint32_t trackNext_ = 0, trackUsed_ = 0;
    std::vector<DecalVertex> trackNew_;
    std::vector<uint8_t> fogNew_, mapNew_, townNew_;
    // Living Mars
    static constexpr int kPatch = 32, kPatches = Ground::kQuads / kPatch, kSorts = 7, kTuft = 6; // plants are kept by squares of 32 m; three bushes, three trees, tufts of grass
    struct PlantInstance { glm::vec4 a, b; };  // place, size; turn, tint, moment of the sway, -
    Living now_; bool climateNew_ = true; float wet_ = 0, flash_ = 0, lastTime_ = 0;
    Mesh plant_[kSorts][3], water_;
    std::vector<PlantCell> cells_, cellsNew_;
    std::vector<glm::vec4> keepOut_;
    std::vector<std::vector<glm::vec4>> stood_; // the same by patches, as last used
    std::vector<std::array<std::vector<PlantInstance>, kSorts>> grown_;
    std::vector<PlantInstance> plantsNew_;
    std::vector<Range> plantRange_[kSorts];
    Dynamic dPlants_;
    uint32_t plantCount_ = 0;
    bool plantsStale_ = false, plantsAll_ = false, waterStale_ = false;
    std::vector<float> surface_, deep_, carve_;  // deep_: metres of water over each vertex of the drawn ground, below 0 on land; carve_: how far rivers cut into it
    std::vector<Stream> rivers_;
    bool sceneryCut_ = false;                  // rivers run on beyond the edge of the map
    std::vector<uint8_t> deepNew_, coverNew_;
    std::vector<glm::ivec3> cut_;              // rows of the ground changed for rivers: z, first x, last x
    RenderStats stats_;
};
} // namespace rf

#include "app/renderer.h"
#include <algorithm>
#include <cstring>
#include <glm/gtc/matrix_transform.hpp>

namespace rf {
static constexpr auto kHdr = SDL_GPU_TEXTUREFORMAT_R16G16B16A16_FLOAT;
static constexpr auto kDepth = SDL_GPU_TEXTUREFORMAT_D32_FLOAT;
static constexpr auto kFinal = SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM;
static constexpr uint32_t kShadowSize = 4096;
static constexpr uint32_t kLampSize = 1024;
static constexpr int kBloomLevels = 5;
static constexpr auto kSeen = SDL_GPU_TEXTUREFORMAT_R32_FLOAT, kShade = SDL_GPU_TEXTUREFORMAT_R8_UNORM;
struct MeshInstance { glm::vec4 pos, rot, tint; };

void Renderer::init(SDL_Window* window, bool debug, const std::string& dir, const Ground& g) {
    gpu.init(window, debug);
    loadTextures(dir);
    loadModels(dir);
    ui.load(dir);
    font_ = gpu.texture2D(SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM, uint32_t(ui.aw), uint32_t(ui.ah), {ui.atlas.data()}, 4, true);

    SDL_GPUSamplerCreateInfo si{};
    si.min_filter = si.mag_filter = SDL_GPU_FILTER_LINEAR;
    si.mipmap_mode = SDL_GPU_SAMPLERMIPMAPMODE_LINEAR;
    si.max_lod = 16;
    si.address_mode_u = si.address_mode_v = si.address_mode_w = SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE;
    sLinear_ = SDL_CreateGPUSampler(gpu.dev, &si);
    SDL_GPUSamplerCreateInfo near = si;
    near.min_filter = near.mag_filter = SDL_GPU_FILTER_NEAREST;
    sPoint_ = SDL_CreateGPUSampler(gpu.dev, &near);
    SDL_GPUSamplerCreateInfo sh = si;
    sh.enable_compare = true;
    sh.compare_op = SDL_GPU_COMPAREOP_LESS_OR_EQUAL;
    sShadow_ = SDL_CreateGPUSampler(gpu.dev, &sh);
    si.address_mode_u = si.address_mode_v = si.address_mode_w = SDL_GPU_SAMPLERADDRESSMODE_REPEAT;
    si.enable_anisotropy = true;
    si.max_anisotropy = 8;
    sAniso_ = SDL_CreateGPUSampler(gpu.dev, &si);
    SDL_GPUTextureCreateInfo ti{};
    ti.format = kDepth; ti.width = ti.height = kShadowSize; ti.layer_count_or_depth = ti.num_levels = 1;
    ti.usage = SDL_GPU_TEXTUREUSAGE_DEPTH_STENCIL_TARGET | SDL_GPU_TEXTUREUSAGE_SAMPLER;
    shadow_ = SDL_CreateGPUTexture(gpu.dev, &ti);
    ti.format = kHdr; ti.width = ti.height = kLampSize; ti.usage = SDL_GPU_TEXTUREUSAGE_COLOR_TARGET | SDL_GPU_TEXTUREUSAGE_SAMPLER;
    lampMap_ = SDL_CreateGPUTexture(gpu.dev, &ti);
    const std::vector<uint8_t> white(size_t(kMapSide) * kMapSide * 4, 255);
    fog_ = gpu.texture2D(SDL_GPU_TEXTUREFORMAT_R8G8_UNORM, kFogSide, kFogSide, {white.data()}, 2, false);
    map_ = gpu.texture2D(SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM, kMapSide, kMapSide, {white.data()}, 4, false);
    town_ = gpu.texture2D(SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM, kTownSide, kTownSide, {std::vector<uint8_t>(size_t(kTownSide) * kTownSide * 4, 0).data()}, 4, false);
    open_ = gpu.texture2D(SDL_GPU_TEXTUREFORMAT_R8_UNORM, 4, 4, {white.data()}, 1, false);
    if (!lampMap_ || !sLinear_ || !sShadow_ || !sAniso_ || !shadow_) fatal("Shadow map");
    makePipelines();

    for (int l = 0; l < 4; l++) {
        const auto idx = Ground::chunkIndices(1 << l);
        terrainLod_[l] = {nullptr, gpu.buffer(SDL_GPU_BUFFERUSAGE_INDEX, idx.data(), idx.size() * 4), uint32_t(idx.size())};
    }
    initLiving();
    setGround(g);
    trackVb_ = gpu.buffer(SDL_GPU_BUFFERUSAGE_VERTEX, nullptr, size_t(kTracks) * 4 * sizeof(DecalVertex));
    std::vector<uint32_t> ti2;
    for (uint32_t i = 0; i < kTracks; i++) for (uint32_t k : {0u, 1u, 2u, 1u, 3u, 2u}) ti2.push_back(i * 4 + k);
    trackIb_ = gpu.buffer(SDL_GPU_BUFFERUSAGE_INDEX, ti2.data(), ti2.size() * 4);
}

void Renderer::setGround(const Ground& g) {
    for (SDL_GPUBuffer* old : {terrainVb_, outer_.vb, outer_.ib, boulderVb_}) if (old) SDL_ReleaseGPUBuffer(gpu.dev, old); // kept until frames under way are done
    groundMade_ = g.made;
    clearLiving();
    trackNext_ = trackUsed_ = 0; trackNew_.clear();
    terrainVb_ = gpu.buffer(SDL_GPU_BUFFERUSAGE_VERTEX, g.verts.data(), g.verts.size() * sizeof(GroundVertex));
    outer_ = {gpu.buffer(SDL_GPU_BUFFERUSAGE_VERTEX, g.outerVerts.data(), g.outerVerts.size() * sizeof(GroundVertex)),
              gpu.buffer(SDL_GPU_BUFFERUSAGE_INDEX, g.outerIndices.data(), g.outerIndices.size() * 4), uint32_t(g.outerIndices.size())};
    uploadPebbles(g);
    std::vector<MeshInstance> inst;
    for (int v = 0; v < 5; v++) {
        boulder_[v].first = uint32_t(inst.size());
        for (const auto& r : g.boulders) if (r.variant == v) inst.push_back({glm::vec4(r.pos, r.scale), r.rot, r.tint});
        boulder_[v].count = uint32_t(inst.size()) - boulder_[v].first;
    }
    boulderVb_ = gpu.buffer(SDL_GPU_BUFFERUSAGE_VERTEX, inst.data(), inst.size() * sizeof(MeshInstance));
}
void Renderer::uploadPebbles(const Ground& g) { // stones lie on the bed where a river has cut in
    if (pebbleVb_) SDL_ReleaseGPUBuffer(gpu.dev, pebbleVb_);
    const auto pack = [&](const RockInstance& r) {
        const float cut = carve_.empty() ? 0 : carve_[size_t(r.pos.z + .5f) * Ground::kSide + size_t(r.pos.x + .5f)];
        return MeshInstance{glm::vec4(r.pos - glm::vec3(0, cut, 0), r.scale), r.rot, r.tint};
    };
    std::vector<MeshInstance> inst;
    for (int c = 0; c < Ground::kChunks * Ground::kChunks; c++) for (int v = 0; v < 5; v++) {
        pebble_[c][v].first = uint32_t(inst.size());
        for (const auto& r : g.pebbles[c]) if (r.variant == v) inst.push_back(pack(r));
        pebble_[c][v].count = uint32_t(inst.size()) - pebble_[c][v].first;
    }
    pebbleVb_ = gpu.buffer(SDL_GPU_BUFFERUSAGE_VERTEX, inst.data(), inst.size() * sizeof(MeshInstance));
}

void Renderer::setVsync(bool on) {
    if (!gpu.win) return;
    auto mode = SDL_GPU_PRESENTMODE_VSYNC;
    if (!on && SDL_WindowSupportsGPUPresentMode(gpu.dev, gpu.win, SDL_GPU_PRESENTMODE_IMMEDIATE)) mode = SDL_GPU_PRESENTMODE_IMMEDIATE;
    SDL_SetGPUSwapchainParameters(gpu.dev, gpu.win, SDL_GPU_SWAPCHAINCOMPOSITION_SDR, mode);
}

void Renderer::setLow(bool on) {
    if (on == low_) return;
    low_ = on;
    if (!gpu.dev || made_.empty()) return;
    SDL_WaitForGPUIdle(gpu.dev);
    for (SDL_GPUGraphicsPipeline* p : made_) SDL_ReleaseGPUGraphicsPipeline(gpu.dev, p);
    made_.clear();
    makePipelines();
    rw_ = 0; // the picture is made anew too
}
void Renderer::makePipelines() {
    using A = SDL_GPUVertexAttribute;
    const auto F3 = SDL_GPU_VERTEXELEMENTFORMAT_FLOAT3, F4 = SDL_GPU_VERTEXELEMENTFORMAT_FLOAT4, F2 = SDL_GPU_VERTEXELEMENTFORMAT_FLOAT2, U4 = SDL_GPU_VERTEXELEMENTFORMAT_UBYTE4_NORM;
    struct Desc {
        const char *vs, *fs; ShaderCounts vc, fc;
        std::vector<SDL_GPUVertexBufferDescription> buffers; std::vector<A> attrs;
        SDL_GPUTextureFormat color; bool msaa, depthTest, depthWrite, blend; bool shadow = false; bool cull = false;
        SDL_GPUPrimitiveType prim = SDL_GPU_PRIMITIVETYPE_TRIANGLELIST; bool add = false; bool depth = false; // depth: tested against distance without 4x smoothing
    };
    const auto make = [&](const Desc& d) {
        SDL_GPUGraphicsPipelineCreateInfo pi{};
        pi.vertex_shader = gpu.shader(d.vs, d.vc);
        pi.fragment_shader = gpu.shader(d.fs, d.fc);
        pi.vertex_input_state = {d.buffers.data(), uint32_t(d.buffers.size()), d.attrs.data(), uint32_t(d.attrs.size())};
        pi.primitive_type = d.prim;
        pi.rasterizer_state.cull_mode = d.cull ? SDL_GPU_CULLMODE_BACK : SDL_GPU_CULLMODE_NONE;
        pi.rasterizer_state.front_face = SDL_GPU_FRONTFACE_COUNTER_CLOCKWISE;
        pi.rasterizer_state.enable_depth_clip = true;
        if (d.shadow) { pi.rasterizer_state.enable_depth_bias = true; pi.rasterizer_state.depth_bias_slope_factor = 1.6f; pi.rasterizer_state.depth_bias_constant_factor = 1.f; }
        pi.multisample_state.sample_count = d.msaa ? smoothing() : SDL_GPU_SAMPLECOUNT_1;
        SDL_GPUColorTargetDescription ct{};
        ct.format = d.color;
        if (d.blend) {
            auto& b = ct.blend_state;
            b.enable_blend = true;
            b.color_blend_op = b.alpha_blend_op = SDL_GPU_BLENDOP_ADD;
            b.src_color_blendfactor = SDL_GPU_BLENDFACTOR_SRC_ALPHA; b.dst_color_blendfactor = SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_ALPHA;
            b.src_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE; b.dst_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_ALPHA;
            if (d.add) b.dst_color_blendfactor = SDL_GPU_BLENDFACTOR_ONE;
        }
        if (!d.shadow) { pi.target_info.color_target_descriptions = &ct; pi.target_info.num_color_targets = 1; }
        if (d.shadow || d.msaa || d.depth) {
            pi.target_info.has_depth_stencil_target = true;
            pi.target_info.depth_stencil_format = kDepth;
            pi.depth_stencil_state.enable_depth_test = d.depthTest;
            pi.depth_stencil_state.enable_depth_write = d.depthWrite;
            pi.depth_stencil_state.compare_op = d.shadow ? SDL_GPU_COMPAREOP_LESS : SDL_GPU_COMPAREOP_GREATER_OR_EQUAL; // reversed depth in the main view
        }
        SDL_GPUGraphicsPipeline* p = SDL_CreateGPUGraphicsPipeline(gpu.dev, &pi);
        if (!p) fatal(std::string("Pipeline ") + d.vs + " / " + d.fs);
        SDL_ReleaseGPUShader(gpu.dev, pi.vertex_shader);
        SDL_ReleaseGPUShader(gpu.dev, pi.fragment_shader);
        made_.push_back(p);
        return p;
    };
    const std::vector<SDL_GPUVertexBufferDescription> tb{{0, sizeof(GroundVertex), SDL_GPU_VERTEXINPUTRATE_VERTEX, 0}};
    const std::vector<A> ta{{0, 0, F3, 0}, {1, 0, F4, 12}};
    const std::vector<SDL_GPUVertexBufferDescription> mb{{0, 48, SDL_GPU_VERTEXINPUTRATE_VERTEX, 0}, {1, sizeof(MeshInstance), SDL_GPU_VERTEXINPUTRATE_INSTANCE, 0}};
    const std::vector<A> ma{{0, 0, F3, 0}, {1, 0, F3, 12}, {2, 0, U4, 24}, {3, 0, U4, 28}, {4, 0, F4, 32}, {5, 1, F4, 0}, {6, 1, F4, 16}, {7, 1, F4, 32}};
    pTerrain_ = make({"terrain.vert", "terrain.frag", {0, 1}, {7, 1}, tb, ta, kHdr, true, true, true, false});
    pTerrainSh_ = make({"terrain.vert", "empty.frag", {0, 1}, {}, tb, ta, kHdr, false, true, true, false, true});
    pLand_ = make({"terrain.vert", "terrainlive.frag", {0, 1}, {9, 1}, tb, ta, kHdr, true, true, true, false});
    pMesh_ = make({"mesh.vert", "mesh.frag", {0, 1}, {6, 1}, mb, ma, kHdr, true, true, true, false, false, true});
    pMeshSh_ = make({"mesh.vert", "empty.frag", {0, 1}, {}, mb, ma, kHdr, false, true, true, false, true});
    pRover_ = make({"mesh.vert", "rover.frag", {0, 1}, {2, 1}, mb, ma, kHdr, true, true, true, false, false, true});
    pModelSh_ = make({"mesh.vert", "modelshadow.frag", {0, 1}, {}, mb, ma, kHdr, false, true, true, false, true});
    const auto TL = SDL_GPU_PRIMITIVETYPE_TRIANGLELIST;
    pSeen_ = make({"mesh.vert", "depthout.frag", {0, 1}, {}, mb, ma, kSeen, false, true, true, false, false, true, TL, false, true});
    pSeenGround_ = make({"terrain.vert", "depthground.frag", {0, 1}, {}, tb, ta, kSeen, false, true, true, false, false, false, TL, false, true});
    pContact_ = make({"fullscreen.vert", "contact.frag", {}, {1, 1}, {}, {}, kShade, false, false, false, false});
    pContactBlur_ = make({"fullscreen.vert", "contactblur.frag", {}, {2, 1}, {}, {}, kShade, false, false, false, false});
    pGlass_ = make({"mesh.vert", "glass.frag", {0, 1}, {1, 1}, mb, ma, kHdr, true, true, false, true});
    pRock_ = make({"mesh.vert", "rock.frag", {0, 1}, {5, 1}, mb, ma, kHdr, true, true, true, false, false, true});
    pSky_ = make({"fullscreen.vert", "sky.frag", {}, {0, 2}, {}, {}, kHdr, true, true, false, false});
    pEarth_ = make({"fullscreen.vert", "earth.frag", {}, {2, 2}, {}, {}, kHdr, true, true, false, false});
    pEarthNear_ = make({"fullscreen.vert", "earth_near.frag", {}, {4, 2}, {}, {}, kHdr, true, true, false, false});
    pSpace_ = make({"fullscreen.vert", "earth_space.frag", {}, {0, 2}, {}, {}, kHdr, true, true, false, false});
    pDecal_ = make({"decal.vert", "decal.frag", {0, 1}, {0, 1}, {{0, sizeof(DecalVertex), SDL_GPU_VERTEXINPUTRATE_VERTEX, 0}}, {{0, 0, F3, 0}, {1, 0, F4, 12}, {2, 0, F4, 28}}, kHdr, true, true, false, true});
    pDust_ = make({"dust.vert", "dust.frag", {0, 1}, {0, 0}, {{0, sizeof(DustSprite), SDL_GPU_VERTEXINPUTRATE_INSTANCE, 0}}, {{0, 0, F4, 0}, {1, 0, F4, 16}}, kHdr, true, true, false, true, false, false, SDL_GPU_PRIMITIVETYPE_TRIANGLESTRIP});
    pLamp_ = make({"lamp.vert", "lamp.frag", {0, 1}, {0, 0}, {{0, sizeof(Lamp), SDL_GPU_VERTEXINPUTRATE_INSTANCE, 0}}, {{0, 0, F4, 0}, {1, 0, F4, 16}}, kHdr, false, false, false, true, false, false, SDL_GPU_PRIMITIVETYPE_TRIANGLESTRIP, true});
    pDown_ = make({"fullscreen.vert", "bloomdown.frag", {}, {1, 1}, {}, {}, kHdr, false, false, false, false});
    pUp_ = make({"fullscreen.vert", "bloomup.frag", {}, {1, 1}, {}, {}, kHdr, false, false, false, true});
    pPost_ = make({"fullscreen.vert", "post.frag", {}, {2, 1}, {}, {}, kFinal, false, false, false, false});
    pUi_ = make({"ui.vert", "ui.frag", {0, 1}, {1, 0}, {{0, sizeof(UiVertex), SDL_GPU_VERTEXINPUTRATE_VERTEX, 0}}, {{0, 0, F2, 0}, {1, 0, F2, 8}, {2, 0, U4, 16}}, kFinal, false, false, false, true});
    const std::vector<SDL_GPUVertexBufferDescription> pb{{0, 48, SDL_GPU_VERTEXINPUTRATE_VERTEX, 0}, {1, sizeof(PlantInstance), SDL_GPU_VERTEXINPUTRATE_INSTANCE, 0}};
    const std::vector<A> pa{{0, 0, F3, 0}, {1, 0, F3, 12}, {2, 0, U4, 24}, {3, 1, F4, 0}, {4, 1, F4, 16}};
    pPlant_ = make({"plant.vert", "plant.frag", {0, 1}, {3, 1}, pb, pa, kHdr, true, true, true, false});
    pPlantSh_ = make({"plant.vert", "empty.frag", {0, 1}, {}, pb, pa, kHdr, false, true, true, false, true});
    pWater_ = make({"water.vert", "water.frag", {0, 1}, {5, 1}, {{0, 20, SDL_GPU_VERTEXINPUTRATE_VERTEX, 0}}, {{0, 0, F3, 0}, {1, 0, F2, 12}}, kHdr, true, true, false, true});
    pRain_ = make({"rain.vert", "rain.frag", {0, 1}, {0, 0}, {}, {}, kHdr, true, true, false, true, false, false, SDL_GPU_PRIMITIVETYPE_TRIANGLESTRIP});
}

void Renderer::makeTargets(uint32_t w, uint32_t h) {
    const uint32_t rw = std::max(16u, uint32_t(float(w) * renderScale + .5f)), rh = std::max(16u, uint32_t(float(h) * renderScale + .5f));
    if (w == w_ && h == h_ && rw == rw_ && rh == rh_) return;
    SDL_WaitForGPUIdle(gpu.dev);
    for (SDL_GPUTexture* t : {msColor_, msDepth_, hdr_, final_, seen_, seenDepth_, contact_, contactRaw_}) if (t) SDL_ReleaseGPUTexture(gpu.dev, t);
    for (SDL_GPUTexture* t : bloom_) SDL_ReleaseGPUTexture(gpu.dev, t);
    bloom_.clear(); bloomSize_.clear();
    w_ = w; h_ = h; rw_ = rw; rh_ = rh;
    const auto make = [&](SDL_GPUTextureFormat f, SDL_GPUTextureUsageFlags u, uint32_t tw, uint32_t th, SDL_GPUSampleCount s) {
        SDL_GPUTextureCreateInfo ti{};
        ti.format = f; ti.usage = u; ti.width = tw; ti.height = th; ti.layer_count_or_depth = ti.num_levels = 1; ti.sample_count = s;
        SDL_GPUTexture* t = SDL_CreateGPUTexture(gpu.dev, &ti);
        if (!t) fatal("Render target");
        return t;
    };
    const auto CT = SDL_GPU_TEXTUREUSAGE_COLOR_TARGET, SM = SDL_GPU_TEXTUREUSAGE_SAMPLER;
    msColor_ = make(kHdr, CT, rw, rh, smoothing());
    msDepth_ = make(kDepth, SDL_GPU_TEXTUREUSAGE_DEPTH_STENCIL_TARGET, rw, rh, smoothing());
    hdr_ = make(kHdr, CT | SM, rw, rh, SDL_GPU_SAMPLECOUNT_1);
    final_ = make(kFinal, CT | SM, w, h, SDL_GPU_SAMPLECOUNT_1);
    const uint32_t sw = (rw + 1) / 2, sh = (rh + 1) / 2;
    seen_ = make(kSeen, CT | SM, sw, sh, SDL_GPU_SAMPLECOUNT_1);
    seenDepth_ = make(kDepth, SDL_GPU_TEXTUREUSAGE_DEPTH_STENCIL_TARGET, sw, sh, SDL_GPU_SAMPLECOUNT_1);
    contact_ = make(kShade, CT | SM, sw, sh, SDL_GPU_SAMPLECOUNT_1); contactRaw_ = make(kShade, CT | SM, sw, sh, SDL_GPU_SAMPLECOUNT_1);
    for (int i = 0; i < kBloomLevels; i++) {
        const glm::uvec2 s(std::max(1u, rw >> (i + 1)), std::max(1u, rh >> (i + 1)));
        bloomSize_.push_back(s);
        bloom_.push_back(make(kHdr, CT | SM, s.x, s.y, SDL_GPU_SAMPLECOUNT_1));
    }
}

void Renderer::uploadDynamic(SDL_GPUCopyPass* cp, Dynamic& d, const void* data, size_t bytes) {
    if (!bytes) return;
    if (d.cap < bytes) {
        if (d.buf) { SDL_ReleaseGPUBuffer(gpu.dev, d.buf); SDL_ReleaseGPUTransferBuffer(gpu.dev, d.tb); }
        d.cap = uint32_t(bytes + bytes / 2 + 4096);
        d.buf = gpu.buffer(d.usage, nullptr, d.cap);
        SDL_GPUTransferBufferCreateInfo ti{SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD, d.cap, 0};
        d.tb = SDL_CreateGPUTransferBuffer(gpu.dev, &ti);
    }
    void* p = SDL_MapGPUTransferBuffer(gpu.dev, d.tb, true);
    if (!p) fatal("Map");
    std::memcpy(p, data, bytes);
    SDL_UnmapGPUTransferBuffer(gpu.dev, d.tb);
    SDL_GPUTransferBufferLocation src{d.tb, 0};
    SDL_GPUBufferRegion dst{d.buf, 0, uint32_t(bytes)};
    SDL_UploadToGPUBuffer(cp, &src, &dst, true);
}

void Renderer::addTrack(const DecalVertex q[4]) { trackNew_.insert(trackNew_.end(), q, q + 4); }

void Renderer::fitShadow(const Camera& cam, const Ground& g, FrameU& f) const {
    // Cover the ground in view, but not all the way to the horizon.
    const glm::vec3 sun = glm::normalize(glm::vec3(f.sunDir));
    const auto at = [&](float x, float z) { return back.kind > 0 ? back.base : g.height(x, z); };
    const float reach = cam.dist * 2.4f + 70;
    glm::vec2 lo(1e9f), hi(-1e9f);
    for (float y : {0.f, 0.5f, 1.f}) for (float x : {0.f, 0.5f, 1.f}) {
        const glm::vec3 d = cam.ray({x * cam.viewport.x, y * cam.viewport.y});
        float t = d.y < -0.01f ? (cam.eye.y - at(cam.focus.x, cam.focus.y) + 6) / -d.y : reach;
        t = std::min(t, reach);
        const glm::vec3 p = cam.eye + d * t;
        lo = glm::min(lo, glm::vec2(p.x, p.z)); hi = glm::max(hi, glm::vec2(p.x, p.z));
    }
    const glm::vec2 mid = (lo + hi) * 0.5f;
    float radius = glm::length(hi - lo) * 0.5f + 8;
    radius = std::exp2(std::ceil(std::log2(radius) * 4) / 4);           // few distinct sizes, so edges do not crawl
    const glm::vec3 centre(mid.x, at(mid.x, mid.y), mid.y);
    const glm::mat4 look = glm::lookAt(glm::vec3(0), -sun, glm::vec3(0, 1, 0));
    glm::vec3 c = glm::vec3(look * glm::vec4(centre, 1));
    const float texel = 2 * radius / float(kShadowSize);
    c.x = std::floor(c.x / texel) * texel; c.y = std::floor(c.y / texel) * texel;
    const float depth = radius + 160;
    f.lightVP = glm::orthoRH_ZO(c.x - radius, c.x + radius, c.y - radius, c.y + radius, -c.z - depth, -c.z + depth) * look;
    f.sunDir.w = 1.f / float(kShadowSize);
    f.sunColor.w = texel;
}

static bool inLight(const glm::mat4& vp, glm::vec3 c, float r) {
    const glm::vec4 p = vp * glm::vec4(c, 1);
    const float k = glm::length(glm::vec3(vp[0][0], vp[1][0], vp[2][0])) * r + 1;
    return std::abs(p.x) < k && std::abs(p.y) < k;
}
void Renderer::drawIndexed(SDL_GPURenderPass* rp, const Mesh& m, uint32_t n, uint32_t first) {
    SDL_DrawGPUIndexedPrimitives(rp, m.indices, n, 0, 0, first);
    stats_.triangles += m.indices / 3 * n; stats_.draws++;
}
void Renderer::drawTerrain(SDL_GPUCommandBuffer*, SDL_GPURenderPass* rp, const Camera& cam, const Ground& g, const glm::mat4* light) {
    SDL_GPUBufferBinding vb{terrainVb_, 0};
    SDL_BindGPUVertexBuffers(rp, 0, &vb, 1);
    for (int l = 0; l < 4; l++) {
        bool bound = false;
        for (int z = 0; z < Ground::kChunks; z++) for (int x = 0; x < Ground::kChunks; x++) {
            const auto& b = g.bounds[z * Ground::kChunks + x];
            const glm::vec3 c((float(x) + .5f) * Ground::kChunk, (b.lo + b.hi) / 2, (float(z) + .5f) * Ground::kChunk);
            const float r = std::hypot(Ground::kChunk * 0.7072f, (b.hi - b.lo) / 2);
            const float px = cam.pixelsPerMetre(c), d = glm::length(c - cam.eye) - r;
            int lod = d < 60 || px > 26 ? 0 : px > 11 ? 0 : px > 5 ? 1 : px > 2.4f ? 2 : 3;
            // Shadows use the same level as the picture; a mismatch shows up as black blocks on cliffs.
            if (lod != l || !(light ? inLight(*light, c, r) : cam.visible(c, r))) continue;
            if (!bound) { SDL_GPUBufferBinding ib{terrainLod_[l].ib, 0}; SDL_BindGPUIndexBuffer(rp, &ib, SDL_GPU_INDEXELEMENTSIZE_32BIT); bound = true; }
            SDL_DrawGPUIndexedPrimitives(rp, terrainLod_[l].indices, 1, 0, (z * Ground::kSide + x) * Ground::kChunk, 0);
            stats_.triangles += terrainLod_[l].indices / 3; stats_.draws++;
        }
    }
    if (!light) {
        SDL_GPUBufferBinding v{outer_.vb, 0}, i{outer_.ib, 0};
        SDL_BindGPUVertexBuffers(rp, 0, &v, 1);
        SDL_BindGPUIndexBuffer(rp, &i, SDL_GPU_INDEXELEMENTSIZE_32BIT);
        drawIndexed(rp, outer_, 1, 0);
    }
}
void Renderer::drawRocks(SDL_GPURenderPass* rp, const Camera& cam, const Ground& g, const glm::mat4* light) {
    const auto bind = [&](const Mesh& m, SDL_GPUBuffer* inst) {
        SDL_GPUBufferBinding b[2] = {{m.vb, 0}, {inst, 0}}, i{m.ib, 0};
        SDL_BindGPUVertexBuffers(rp, 0, b, 2);
        SDL_BindGPUIndexBuffer(rp, &i, SDL_GPU_INDEXELEMENTSIZE_32BIT);
    };
    // Boulders: few, so one level for all of them, chosen by zoom
    const float bp = cam.pixelsPerMetre(cam.target);
    const int bl = std::min(2, (bp > 30 ? 0 : bp > 7 ? 1 : 2) + (light ? 1 : 0));
    for (int v = 0; v < 5; v++) if (boulder_[v].count) { bind(rock_[v][bl], boulderVb_); drawIndexed(rp, rock_[v][bl], boulder_[v].count, boulder_[v].first); }
    // Small stones by map chunk; dropped where they would be smaller than a pixel or two
    struct Pick { int chunk, lod; };
    static thread_local std::vector<Pick> picks;
    picks.clear();
    for (int z = 0; z < Ground::kChunks; z++) for (int x = 0; x < Ground::kChunks; x++) {
        const int c = z * Ground::kChunks + x;
        const glm::vec3 p((float(x) + .5f) * Ground::kChunk, (g.bounds[c].lo + g.bounds[c].hi) / 2, (float(z) + .5f) * Ground::kChunk);
        const float r = Ground::kChunk * 0.75f + (g.bounds[c].hi - g.bounds[c].lo) / 2;
        const float d = std::max(1.f, glm::length(p - cam.eye) - r), px = cam.viewport.y / (2 * std::tan(Camera::kFov / 2) * d);
        if (px < (light ? 14 : 6) || !cam.visible(p, r) || (light && !inLight(*light, p, r))) continue;
        picks.push_back({c, std::min(2, (px > 90 ? 1 : 2) + (light ? 1 : 0))});
    }
    for (int v = 0; v < 5; v++) for (int l = 1; l < 3; l++) {
        bool bound = false;
        for (const Pick& p : picks) {
            const Range r = pebble_[p.chunk][v];
            if (p.lod != l || !r.count) continue;
            if (!bound) { bind(rock_[v][l], pebbleVb_); bound = true; }
            drawIndexed(rp, rock_[v][l], r.count, r.first);
        }
    }
}
void Renderer::drawUnits(SDL_GPURenderPass* rp, bool sh) {
    for (int k = 0; k < 2; k++) for (int l = 0; l < 3; l++) {
        const uint32_t n = sh ? unitShadowCount_[k][l] : unitCount_[k][l], first = sh ? unitShadowFirst_[k][l] : unitFirst_[k][l];
        if (!n) continue;
        const Mesh& mesh = rover_[k][l];
        SDL_GPUBufferBinding b[2] = {{mesh.vb, 0}, {dUnits_.buf, 0}}, i{mesh.ib, 0};
        SDL_BindGPUVertexBuffers(rp, 0, b, 2);
        SDL_BindGPUIndexBuffer(rp, &i, SDL_GPU_INDEXELEMENTSIZE_32BIT);
        drawIndexed(rp, mesh, n, first);
    }
}

void Renderer::drawBatches(SDL_GPURenderPass* rp, const std::vector<Batch>& all) {
    for (const Batch& q : all) {
        SDL_GPUBufferBinding b[2] = {{q.mesh->vb, 0}, {dUnits_.buf, 0}}, i{q.mesh->ib, 0};
        SDL_BindGPUVertexBuffers(rp, 0, b, 2);
        SDL_BindGPUIndexBuffer(rp, &i, SDL_GPU_INDEXELEMENTSIZE_32BIT);
        drawIndexed(rp, *q.mesh, q.count, q.first);
    }
}
int Renderer::model(const std::string& name) const {
    for (size_t i = 0; i < models_.size(); i++) if (models_[i].name == name) return int(i);
    return -1;
}

SDL_GPUFence* Renderer::draw(const Camera& cam, const Ground& g, uint32_t w, uint32_t h, float time, bool present, bool wantFence) {
    makeTargets(std::max(w, 16u), std::max(h, 16u));
    stats_ = {};
    const bool alive = back.kind <= 0;
    if (alive && waterStale_) updateWater(g);
    if (alive && plantsStale_) updatePlants(g);
    Atmosphere sky = air;
    if (alive) { sky.low *= skyTint; sky.high *= skyTint; }
    if (alive) updateClimate(time, cam.dist, sky);
    SDL_GPUDevice* dev = gpu.dev;
    SDL_GPUCommandBuffer* cb = SDL_AcquireGPUCommandBuffer(dev);
    if (!cb) fatal("Command buffer");

    FrameU f{};
    f.viewProj = cam.viewProj;
    f.camPos = glm::vec4(cam.eye, time);
    f.sunDir = glm::vec4(glm::normalize(sky.sunDir), 0);
    f.sunColor = glm::vec4(sky.sun, 0);
    f.misc = {sky.haze, 1.f / float(rw_), 1.f / float(rh_), sky.exposure};
    f.skyLow = glm::vec4(sky.low, sky.glow); f.skyHigh = glm::vec4(sky.high, sky.stars); f.ambient = glm::vec4(sky.ambient, sky.storm); f.place = {back.kind > 0 ? 1.f : 0.f, back.fire, alive ? streets : 0, studio};
    f.lightArea = {cam.focus.x, cam.focus.y, 1.f / std::clamp(cam.dist * 2.4f + 50, 80.f, 800.f), lamps.empty() ? 0.f : air.lamps};
    if (alive) { f.life = {now_.cloud, now_.rain, wet_, flash_}; f.life2 = {5.6f, 2.4f, now_.air, 0}; } // wind in m/s
    f.soil = glm::vec4(alive ? soil : glm::vec3(1), 0);
    fitShadow(cam, g, f);

    const float sooner = low_ ? 0.36f : 1.f; // simpler vehicles at a third of the distance; buildings show it more, so theirs come later
    // Sort units into detail levels by size on screen; shadows need everything near the view.
    std::vector<MeshInstance> inst, lod[2][3], shadowInst[2][3];
    for (const UnitDraw& u : units) {
        const MeshInstance m{glm::vec4(u.pos, 1 + u.tip * 0.001f), u.rot, glm::vec4(u.color, u.wheel)}; // see mesh.vert: the raised bed travels in the size
        const glm::vec3 c = u.pos + glm::vec3(0, 1.4f, 0);
        const float px = cam.pixelsPerMetre(c) * 5 * sooner;
        if (inLight(f.lightVP, c, 5)) shadowInst[u.truck][px > 260 ? 1 : 2].push_back(m); // a simpler shape will do for shadows
        if (!cam.visible(c, 3.6f)) continue;
        lod[u.truck][px > 330 ? 0 : px > 60 ? 1 : 2].push_back(m);
    }
    for (int k = 0; k < 2; k++) {
        for (int l = 0; l < 3; l++) { const auto& v = lod[k][l]; unitFirst_[k][l] = uint32_t(inst.size()); unitCount_[k][l] = uint32_t(v.size()); inst.insert(inst.end(), v.begin(), v.end()); stats_.unitsDrawn += unitCount_[k][l]; }
        for (int l = 0; l < 3; l++) { const auto& v = shadowInst[k][l]; unitShadowFirst_[k][l] = uint32_t(inst.size()); unitShadowCount_[k][l] = uint32_t(v.size()); inst.insert(inst.end(), v.begin(), v.end()); }
    }
    // People: left out where they would be a speck
    crew_.clear(); crewCast_.clear();
    static thread_local std::vector<MeshInstance> folk[3][3]; // by look: near, far, shadow
    for (auto& a : folk) for (auto& v : a) v.clear();
    for (const PersonDraw& p : people) {
        const glm::vec3 c = p.pos + glm::vec3(0, 1, 0);
        const float px = cam.pixelsPerMetre(c) * 2;
        if (px < 9 || !cam.visible(c, 2)) continue;
        const MeshInstance m{glm::vec4(p.pos, 1.12f * p.size), p.rot, glm::vec4(p.color, p.step)};
        auto& a = folk[size_t(p.look)];
        a[px > 75 ? 0 : 1].push_back(m);
        if (px > 16) a[2].push_back(m);
        stats_.people++;
    }
    for (size_t k = 0; k < 3; k++) for (size_t l = 0; l < 3; l++) if (const auto& v = folk[k][l]; !v.empty()) {
        (l < 2 ? crew_ : crewCast_).push_back({&person_[k][l ? 1 : 0], uint32_t(inst.size()), uint32_t(v.size())});
        inst.insert(inst.end(), v.begin(), v.end());
    }
    // The same for buildings, deposits and pipes, grouped by model
    solid_.clear(); clear_.clear(); cast_.clear();
    static thread_local std::vector<std::array<std::vector<MeshInstance>, 5>> groups; // near, far, glass, plan, shadow
    groups.resize(models_.size());
    for (auto& a : groups) for (auto& b : a) b.clear();
    for (const ModelDraw& d : models) {
        const Model& m = models_[size_t(d.model)];
        const float r = m.radius * d.scale;
        const glm::vec3 c = d.pos + glm::vec3(0, r * 0.3f, 0);
        const MeshInstance mi{glm::vec4(d.pos, d.scale), d.rot, glm::vec4(d.color, 100 + std::min(d.top, 800.f) + (d.lit ? 1000.f : 0.f) + (d.clean ? 2000.f : 0.f) + (d.plan ? 4000.f : 0.f) + (d.home ? 8000.f : 0.f) + (d.street ? 16000.f : 0.f))};
        auto& a = groups[size_t(d.model)];
        if (!d.plan && inLight(f.lightVP, c, r)) a[4].push_back(mi);
        if (!cam.visible(c, r)) continue;
        if (d.plan) { a[3].push_back(mi); continue; }
        a[cam.pixelsPerMetre(c) * r * (low_ ? 0.6f : 1.f) > d.fine ? 0 : 1].push_back(mi);
        if (m.glass.indices) a[2].push_back(mi);
    }
    for (size_t k = 0; k < models_.size(); k++) for (size_t j = 0; j < 5; j++) {
        const auto& v = groups[k][j];
        if (v.empty()) continue;
        const Mesh* mesh = j == 2 ? &models_[k].glass : &models_[k].lod[j == 0 ? 0 : 1];
        (j < 2 ? solid_ : j < 4 ? clear_ : cast_).push_back({mesh, uint32_t(inst.size()), uint32_t(v.size())});
        inst.insert(inst.end(), v.begin(), v.end());
    }

    SDL_GPUCopyPass* cp = SDL_BeginGPUCopyPass(cb);
    uploadDynamic(cp, dUnits_, inst.data(), inst.size() * sizeof(MeshInstance));
    uploadDynamic(cp, dDecals_, decals.data(), decals.size() * sizeof(DecalVertex));
    uploadDynamic(cp, dDust_, dust.data(), dust.size() * sizeof(DustSprite));
    if (f.lightArea.w > 0) uploadDynamic(cp, dLamps_, lamps.data(), lamps.size() * sizeof(Lamp));
    uploadDynamic(cp, dUi_, ui.verts.data(), ui.verts.size() * sizeof(UiVertex));
    const auto picture = [&](SDL_GPUTexture* t, uint32_t side, std::vector<uint8_t>& px) {
        if (px.empty()) return;
        SDL_GPUTransferBufferCreateInfo ti{SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD, uint32_t(px.size()), 0};
        SDL_GPUTransferBuffer* tb = SDL_CreateGPUTransferBuffer(dev, &ti);
        void* p = SDL_MapGPUTransferBuffer(dev, tb, false);
        if (!p) fatal("Map");
        std::memcpy(p, px.data(), px.size());
        SDL_UnmapGPUTransferBuffer(dev, tb);
        SDL_GPUTextureTransferInfo src{tb, 0, side, side};
        SDL_GPUTextureRegion dst{};
        dst.texture = t; dst.w = dst.h = side; dst.d = 1;
        SDL_UploadToGPUTexture(cp, &src, &dst, true);
        SDL_ReleaseGPUTransferBuffer(dev, tb);
        px.clear();
    };
    picture(fog_, kFogSide, fogNew_);
    picture(town_, kTownSide, townNew_);
    picture(map_, kMapSide, mapNew_);
    picture(deepMap_, Ground::kQuads, deepNew_);
    picture(coverMap_, kPlantSide, coverNew_);
    uploadDynamic(cp, dPlants_, plantsNew_.data(), plantsNew_.size() * sizeof(PlantInstance)); plantsNew_.clear();
    if (!trackNew_.empty()) {
        const uint32_t n = std::min<uint32_t>(uint32_t(trackNew_.size() / 4), kTracks), bytes = n * 4 * uint32_t(sizeof(DecalVertex));
        SDL_GPUTransferBufferCreateInfo ti{SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD, bytes, 0};
        SDL_GPUTransferBuffer* tb = SDL_CreateGPUTransferBuffer(dev, &ti);
        std::memcpy(SDL_MapGPUTransferBuffer(dev, tb, false), trackNew_.data(), bytes);
        SDL_UnmapGPUTransferBuffer(dev, tb);
        for (uint32_t done = 0; done < n;) { // may wrap round the ring
            const uint32_t k = std::min(n - done, kTracks - trackNext_), q = 4 * uint32_t(sizeof(DecalVertex));
            SDL_GPUTransferBufferLocation src{tb, done * q};
            SDL_GPUBufferRegion dst{trackVb_, trackNext_ * q, k * q};
            SDL_UploadToGPUBuffer(cp, &src, &dst, false);
            trackNext_ = (trackNext_ + k) % kTracks; done += k;
            trackUsed_ = std::min(kTracks, trackUsed_ + k);
        }
        SDL_ReleaseGPUTransferBuffer(dev, tb);
        trackNew_.clear();
    }
    SDL_EndGPUCopyPass(cp);

    { // Sun shadows
        SDL_GPUDepthStencilTargetInfo dt{};
        dt.texture = shadow_; dt.clear_depth = 1; dt.load_op = SDL_GPU_LOADOP_CLEAR; dt.store_op = SDL_GPU_STOREOP_STORE; dt.cycle = true;
        dt.stencil_load_op = SDL_GPU_LOADOP_DONT_CARE; dt.stencil_store_op = SDL_GPU_STOREOP_DONT_CARE;
        FrameU s = f;
        s.viewProj = f.lightVP;
        SDL_PushGPUVertexUniformData(cb, 0, &s, sizeof s);
        SDL_GPURenderPass* rp = SDL_BeginGPURenderPass(cb, nullptr, 0, &dt);
        const bool mars = back.kind <= 0;
        if (mars) { SDL_BindGPUGraphicsPipeline(rp, pTerrainSh_); drawTerrain(cb, rp, cam, g, &f.lightVP); }
        SDL_BindGPUGraphicsPipeline(rp, pMeshSh_);
        if (mars) drawRocks(rp, cam, g, &f.lightVP);
        drawUnits(rp, true);
        drawBatches(rp, crewCast_);
        SDL_BindGPUGraphicsPipeline(rp, pModelSh_);
        drawBatches(rp, cast_);
        if (mars && plantCount_) { SDL_BindGPUGraphicsPipeline(rp, pPlantSh_); drawPlants(rp, cam, g, &f.lightVP); }
        SDL_EndGPURenderPass(rp);
    }
    if (f.lightArea.w > 0) { // Lamps, from above
        SDL_GPUColorTargetInfo ct{};
        ct.texture = lampMap_; ct.load_op = SDL_GPU_LOADOP_CLEAR; ct.store_op = SDL_GPU_STOREOP_STORE; ct.cycle = true;
        SDL_PushGPUVertexUniformData(cb, 0, &f, sizeof f);
        SDL_GPURenderPass* rp = SDL_BeginGPURenderPass(cb, &ct, 1, nullptr);
        SDL_BindGPUGraphicsPipeline(rp, pLamp_);
        SDL_GPUBufferBinding vb{dLamps_.buf, 0};
        SDL_BindGPUVertexBuffers(rp, 0, &vb, 1);
        SDL_DrawGPUPrimitives(rp, 4, uint32_t(lamps.size()), 0, 0); stats_.draws++;
        SDL_EndGPURenderPass(rp);
    }
    const bool shady = contactShade && !low_ && back.kind <= 0;
    if (shady) { // What the camera sees, at half size, and from it the soft shade where things meet
        SDL_GPUColorTargetInfo ct{};
        ct.texture = seen_; ct.load_op = SDL_GPU_LOADOP_CLEAR; ct.store_op = SDL_GPU_STOREOP_STORE; ct.cycle = true;
        SDL_GPUDepthStencilTargetInfo dt{};
        dt.texture = seenDepth_; dt.clear_depth = 0; dt.load_op = SDL_GPU_LOADOP_CLEAR; dt.store_op = SDL_GPU_STOREOP_DONT_CARE; dt.cycle = true;
        dt.stencil_load_op = SDL_GPU_LOADOP_DONT_CARE; dt.stencil_store_op = SDL_GPU_STOREOP_DONT_CARE;
        SDL_PushGPUVertexUniformData(cb, 0, &f, sizeof f);
        SDL_GPURenderPass* rp = SDL_BeginGPURenderPass(cb, &ct, 1, &dt);
        SDL_BindGPUGraphicsPipeline(rp, pSeen_);
        drawUnits(rp, false); drawBatches(rp, crew_); drawBatches(rp, solid_); drawRocks(rp, cam, g, nullptr);
        SDL_BindGPUGraphicsPipeline(rp, pSeenGround_);
        drawTerrain(cb, rp, cam, g, nullptr);
        SDL_EndGPURenderPass(rp);
        const auto pass = [&](SDL_GPUGraphicsPipeline* p, SDL_GPUTexture* dst, std::initializer_list<SDL_GPUTexture*> src, const void* u, size_t bytes) {
            SDL_GPUColorTargetInfo to{};
            to.texture = dst; to.load_op = SDL_GPU_LOADOP_DONT_CARE; to.store_op = SDL_GPU_STOREOP_STORE; to.cycle = true;
            SDL_PushGPUFragmentUniformData(cb, 0, u, uint32_t(bytes));
            SDL_GPURenderPass* q = SDL_BeginGPURenderPass(cb, &to, 1, nullptr);
            SDL_BindGPUGraphicsPipeline(q, p);
            std::vector<SDL_GPUTextureSamplerBinding> b;
            for (SDL_GPUTexture* t : src) b.push_back({t, sPoint_});
            SDL_BindGPUFragmentSamplers(q, 0, b.data(), uint32_t(b.size()));
            SDL_DrawGPUPrimitives(q, 3, 1, 0, 0);
            SDL_EndGPURenderPass(q);
        };
        const float sw = float((rw_ + 1) / 2), sh = float((rh_ + 1) / 2);
        const struct { glm::mat4 inv; glm::vec4 eye, px; } u{glm::inverse(cam.viewProj), glm::vec4(cam.eye, sh / (2 * std::tan(Camera::kFov / 2))), {1 / sw, 1 / sh, sw, sh}};
        pass(pContact_, contactRaw_, {seen_}, &u, sizeof u);
        pass(pContactBlur_, contact_, {contactRaw_, seen_}, &u.px, sizeof u.px);
    }
    { // World
        SDL_GPUColorTargetInfo ct{};
        ct.texture = msColor_; ct.load_op = studio > 0 ? SDL_GPU_LOADOP_CLEAR : SDL_GPU_LOADOP_DONT_CARE; if (studio > 1) ct.clear_color = {2, 2, 2, 1}; ct.store_op = SDL_GPU_STOREOP_RESOLVE; ct.resolve_texture = hdr_; ct.cycle = true; ct.cycle_resolve_texture = true;
        SDL_GPUDepthStencilTargetInfo dt{};
        dt.texture = msDepth_; dt.clear_depth = 0; dt.load_op = SDL_GPU_LOADOP_CLEAR; dt.store_op = SDL_GPU_STOREOP_DONT_CARE; dt.cycle = true;
        dt.stencil_load_op = SDL_GPU_LOADOP_DONT_CARE; dt.stencil_store_op = SDL_GPU_STOREOP_DONT_CARE;
        SDL_PushGPUVertexUniformData(cb, 0, &f, sizeof f);
        SDL_PushGPUFragmentUniformData(cb, 0, &f, sizeof f);
        SDL_GPURenderPass* rp = SDL_BeginGPURenderPass(cb, &ct, 1, &dt);
        const SDL_GPUTextureSamplerBinding tex[8] = {{shadow_, sShadow_}, {albedo_, sAniso_}, {detail_, sAniso_}, {lampMap_, sLinear_}, {fog_, sLinear_}, {town_, sLinear_}, {deepMap_, sLinear_}, {coverMap_, sLinear_}}, few[6] = {tex[0], tex[3], tex[4], {shady ? contact_ : open_, sLinear_}, {skin_, sAniso_}, {relief_, sAniso_}};
        SDL_BindGPUGraphicsPipeline(rp, pRover_);
        SDL_BindGPUFragmentSamplers(rp, 0, few, 2);
        drawUnits(rp, false);
        drawBatches(rp, crew_);
        SDL_BindGPUGraphicsPipeline(rp, pMesh_);
        SDL_BindGPUFragmentSamplers(rp, 0, few, 6);
        drawBatches(rp, solid_);
        const bool mars = back.kind <= 0;
        if (mars) {
        SDL_BindGPUGraphicsPipeline(rp, pRock_);
        SDL_BindGPUFragmentSamplers(rp, 0, tex, 5);
        drawRocks(rp, cam, g, nullptr);
        if (plantCount_) { SDL_BindGPUGraphicsPipeline(rp, pPlant_); SDL_BindGPUFragmentSamplers(rp, 0, few, 3); drawPlants(rp, cam, g, nullptr); }
        const bool land = !cells_.empty() || !deep_.empty() || wet_ > 0.004f; // the plain ground otherwise
        SDL_BindGPUGraphicsPipeline(rp, land ? pLand_ : pTerrain_);
        SDL_BindGPUFragmentSamplers(rp, 0, tex, land ? 8 : 6);
        SDL_BindGPUFragmentSamplers(rp, land ? 8 : 6, &few[3], 1);
        drawTerrain(cb, rp, cam, g, nullptr);
        }
        const bool space = back.kind == float(Backdrop::Space), close = !space && back.kind != float(Backdrop::Home) && back.height < 1.5f;
        SDL_BindGPUGraphicsPipeline(rp, mars ? pSky_ : space ? pSpace_ : close ? pEarthNear_ : pEarth_);
        const glm::mat4 inv = glm::inverse(cam.viewProj);
        if (mars) SDL_PushGPUFragmentUniformData(cb, 1, &inv, sizeof inv);
        else {
            const struct { glm::mat4 inv; glm::vec4 what, where, ball[2]; } u{inv, {back.kind, back.height, 2 * std::tan(Camera::kFov / 2) / float(rh_), back.smog}, {back.shift.x, back.shift.y, back.spin, f.lightArea.w},
                {glm::vec4(back.ball[0].centre, back.ball[0].kind), glm::vec4(back.ball[1].centre, back.ball[1].kind)}};
            SDL_PushGPUFragmentUniformData(cb, 1, &u, sizeof u);
            const SDL_GPUTextureSamplerBinding et[4] = {tex[0], tex[3], tex[1], tex[2]};
            if (!space) SDL_BindGPUFragmentSamplers(rp, 0, et, close ? 4 : 2);
        }
        if (studio <= 0) SDL_DrawGPUPrimitives(rp, 3, 1, 0, 0);
        SDL_BindGPUGraphicsPipeline(rp, pDecal_);
        if (trackUsed_ && mars) {
            SDL_GPUBufferBinding vb{trackVb_, 0}, ib{trackIb_, 0};
            SDL_BindGPUVertexBuffers(rp, 0, &vb, 1);
            SDL_BindGPUIndexBuffer(rp, &ib, SDL_GPU_INDEXELEMENTSIZE_32BIT);
            SDL_DrawGPUIndexedPrimitives(rp, trackUsed_ * 6, 1, 0, 0, 0); stats_.draws++; stats_.triangles += trackUsed_ * 2;
        }
        if (mars && water_.indices) {
            const SDL_GPUTextureSamplerBinding wt[5] = {tex[0], {ripple_, sAniso_}, tex[6], tex[3], tex[4]};
            SDL_BindGPUGraphicsPipeline(rp, pWater_);
            SDL_BindGPUFragmentSamplers(rp, 0, wt, 5);
            SDL_GPUBufferBinding vb{water_.vb, 0}, ib{water_.ib, 0};
            SDL_BindGPUVertexBuffers(rp, 0, &vb, 1);
            SDL_BindGPUIndexBuffer(rp, &ib, SDL_GPU_INDEXELEMENTSIZE_32BIT);
            drawIndexed(rp, water_, 1, 0);
            SDL_BindGPUGraphicsPipeline(rp, pDecal_);
        }
        if (!decals.empty()) {
            SDL_GPUBufferBinding vb{dDecals_.buf, 0};
            SDL_BindGPUVertexBuffers(rp, 0, &vb, 1);
            SDL_DrawGPUPrimitives(rp, uint32_t(decals.size()), 1, 0, 0); stats_.draws++; stats_.triangles += uint32_t(decals.size() / 3);
        }
        if (!clear_.empty()) { SDL_BindGPUGraphicsPipeline(rp, pGlass_); SDL_BindGPUFragmentSamplers(rp, 0, &tex[4], 1); drawBatches(rp, clear_); }
        if (!dust.empty()) {
            SDL_BindGPUGraphicsPipeline(rp, pDust_);
            SDL_GPUBufferBinding vb{dDust_.buf, 0};
            SDL_BindGPUVertexBuffers(rp, 0, &vb, 1);
            SDL_DrawGPUPrimitives(rp, 4, uint32_t(dust.size()), 0, 0); stats_.draws++; stats_.triangles += uint32_t(dust.size() * 2);
        }
        if (mars && now_.rain > 0.01f) {
            const uint32_t drops = uint32_t(5000 * std::min(1.f, now_.rain));
            SDL_BindGPUGraphicsPipeline(rp, pRain_);
            SDL_DrawGPUPrimitives(rp, 4, drops, 0, 0); stats_.draws++; stats_.triangles += drops * 2;
        }
        SDL_EndGPURenderPass(rp);
    }
    const auto full = [&](SDL_GPUGraphicsPipeline* p, SDL_GPUTexture* dst, std::initializer_list<SDL_GPUTexture*> src, glm::vec4 u, SDL_GPULoadOp load) {
        SDL_GPUColorTargetInfo ct{};
        ct.texture = dst; ct.load_op = load; ct.store_op = SDL_GPU_STOREOP_STORE; ct.cycle = load != SDL_GPU_LOADOP_LOAD;
        SDL_PushGPUFragmentUniformData(cb, 0, &u, sizeof u);
        SDL_GPURenderPass* rp = SDL_BeginGPURenderPass(cb, &ct, 1, nullptr);
        SDL_BindGPUGraphicsPipeline(rp, p);
        std::vector<SDL_GPUTextureSamplerBinding> b;
        for (SDL_GPUTexture* t : src) b.push_back({t, sLinear_});
        SDL_BindGPUFragmentSamplers(rp, 0, b.data(), uint32_t(b.size()));
        SDL_DrawGPUPrimitives(rp, 3, 1, 0, 0);
        SDL_EndGPURenderPass(rp);
    };
    for (size_t i = 0; i < bloom_.size(); i++) {
        const glm::vec2 s = i ? glm::vec2(bloomSize_[i - 1]) : glm::vec2(rw_, rh_);
        full(pDown_, bloom_[i], {i ? bloom_[i - 1] : hdr_}, {1 / s.x, 1 / s.y, i ? 0 : 1, 0}, SDL_GPU_LOADOP_DONT_CARE);
    }
    for (size_t i = bloom_.size() - 1; i-- > 0;) { // blended half and half into the next size up
        const glm::vec2 s(bloomSize_[i + 1]);
        full(pUp_, bloom_[i], {bloom_[i + 1]}, {1 / s.x, 1 / s.y, 0, 0}, SDL_GPU_LOADOP_LOAD);
    }
    full(pPost_, final_, {hdr_, bloom_[0]}, {0.74f * air.exposure, studio > 0 ? 1.f : 0.f, 0, 0}, SDL_GPU_LOADOP_DONT_CARE);
    if (showUi && !ui.verts.empty()) {
        SDL_GPUColorTargetInfo ct{};
        ct.texture = final_; ct.load_op = SDL_GPU_LOADOP_LOAD; ct.store_op = SDL_GPU_STOREOP_STORE;
        const glm::vec4 u(1.f / float(w_), 1.f / float(h_), 0, 0);
        SDL_PushGPUVertexUniformData(cb, 0, &u, sizeof u);
        SDL_GPURenderPass* rp = SDL_BeginGPURenderPass(cb, &ct, 1, nullptr);
        SDL_BindGPUGraphicsPipeline(rp, pUi_);
        SDL_GPUBufferBinding vb{dUi_.buf, 0};
        SDL_BindGPUVertexBuffers(rp, 0, &vb, 1);
        SDL_GPUTextureSamplerBinding t{font_, sLinear_};
        SDL_BindGPUFragmentSamplers(rp, 0, &t, 1);
        const uint32_t all = uint32_t(ui.verts.size()), at = uint32_t(std::min<size_t>(ui.pictureAt, all));
        SDL_DrawGPUPrimitives(rp, at, 1, 0, 0);
        if (at < all) { // the small map has its own picture
            const SDL_GPUTextureSamplerBinding m{map_, sLinear_};
            SDL_BindGPUFragmentSamplers(rp, 0, &m, 1);
            SDL_DrawGPUPrimitives(rp, 6, 1, at, 0);
            SDL_BindGPUFragmentSamplers(rp, 0, &t, 1);
            if (all > at + 6) SDL_DrawGPUPrimitives(rp, all - at - 6, 1, at + 6, 0);
        }
        SDL_EndGPURenderPass(rp);
    }
    if (present && gpu.win) {
        SDL_GPUTexture* sc = nullptr;
        uint32_t sw = 0, sh = 0;
        if (SDL_WaitAndAcquireGPUSwapchainTexture(cb, gpu.win, &sc, &sw, &sh) && sc) {
            SDL_GPUBlitInfo bi{};
            bi.source.texture = final_; bi.source.w = w_; bi.source.h = h_;
            bi.destination.texture = sc; bi.destination.w = sw; bi.destination.h = sh;
            bi.load_op = SDL_GPU_LOADOP_DONT_CARE; bi.filter = SDL_GPU_FILTER_LINEAR;
            SDL_BlitGPUTexture(cb, &bi);
        }
    }
    if (wantFence) return SDL_SubmitGPUCommandBufferAndAcquireFence(cb);
    if (!SDL_SubmitGPUCommandBuffer(cb)) fatal("Submit");
    return nullptr;
}

std::vector<uint8_t> Renderer::pixels() const { return gpu.readback(final_, w_, h_); }
bool Renderer::screenshot(const std::string& path) const { return final_ && Gpu::writePng(path, gpu.readback(final_, w_, h_), w_, h_); }

void Renderer::shutdown() { gpu.shutdown(); } // the device owns everything created from it
} // namespace rf

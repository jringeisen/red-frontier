// Proves the shader path end to end: HLSL -> native shader, uniforms, two textures, readback.
#include "app/gpu.h"
#include <cstdio>
#include <cstdlib>
#include <glm/glm.hpp>
using namespace rf;
int main(int argc, char** argv) {
    SDL_SetHint(SDL_HINT_MAC_BACKGROUND_APP, "1");
    if (!SDL_Init(SDL_INIT_VIDEO)) fatal("SDL_Init");
    Gpu g;
    g.init(nullptr, true);
    const uint32_t red = 0xff0000ff, green = 0xff00ff00;
    auto fmt = SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM;
    SDL_GPUTexture* a = g.texture2D(fmt, 1, 1, {&red}, 4, false);
    SDL_GPUTexture* b = g.texture2D(fmt, 1, 1, {&green}, 4, false);
    SDL_GPUTextureCreateInfo ti{};
    ti.format = fmt; ti.width = ti.height = 64; ti.layer_count_or_depth = 1; ti.num_levels = 1;
    ti.usage = SDL_GPU_TEXTUREUSAGE_COLOR_TARGET;
    SDL_GPUTexture* rt = SDL_CreateGPUTexture(g.dev, &ti);
    const float v[] = {-1,-1,0,1, 1,-1,1,1, -1,1,0,0, 1,1,1,0};
    SDL_GPUBuffer* vb = g.buffer(SDL_GPU_BUFFERUSAGE_VERTEX, v, sizeof v);
    SDL_GPUGraphicsPipelineCreateInfo pi{};
    pi.vertex_shader = g.shader("smoke.vert", {0, 1});
    pi.fragment_shader = g.shader("smoke.frag", {2, 1});
    SDL_GPUVertexBufferDescription vd{0, 16, SDL_GPU_VERTEXINPUTRATE_VERTEX, 0};
    SDL_GPUVertexAttribute at[] = {{0,0,SDL_GPU_VERTEXELEMENTFORMAT_FLOAT2,0},{1,0,SDL_GPU_VERTEXELEMENTFORMAT_FLOAT2,8}};
    pi.vertex_input_state = {&vd, 1, at, 2};
    pi.primitive_type = SDL_GPU_PRIMITIVETYPE_TRIANGLESTRIP;
    SDL_GPUColorTargetDescription cd{}; cd.format = fmt;
    pi.target_info.color_target_descriptions = &cd; pi.target_info.num_color_targets = 1;
    SDL_GPUGraphicsPipeline* p = SDL_CreateGPUGraphicsPipeline(g.dev, &pi);
    if (!p) fatal("pipeline");
    SDL_GPUSamplerCreateInfo si{};
    SDL_GPUSampler* s = SDL_CreateGPUSampler(g.dev, &si);
    SDL_GPUCommandBuffer* cb = SDL_AcquireGPUCommandBuffer(g.dev);
    glm::mat4 m(1.f); m[3][1] = 1.f;            // shift up by half: tests matrix layout
    glm::vec4 tint(0.5f, 1, 1, 1);
    SDL_PushGPUVertexUniformData(cb, 0, &m, sizeof m);
    SDL_PushGPUFragmentUniformData(cb, 0, &tint, sizeof tint);
    SDL_GPUColorTargetInfo ct{}; ct.texture = rt; ct.clear_color = {0,0,1,1}; ct.load_op = SDL_GPU_LOADOP_CLEAR;
    SDL_GPURenderPass* rp = SDL_BeginGPURenderPass(cb, &ct, 1, nullptr);
    SDL_BindGPUGraphicsPipeline(rp, p);
    SDL_GPUBufferBinding bb{vb, 0}; SDL_BindGPUVertexBuffers(rp, 0, &bb, 1);
    SDL_GPUTextureSamplerBinding tb[] = {{a, s}, {b, s}}; SDL_BindGPUFragmentSamplers(rp, 0, tb, 2);
    SDL_DrawGPUPrimitives(rp, 4, 1, 0, 0);
    SDL_EndGPURenderPass(rp);
    SDL_SubmitGPUCommandBuffer(cb);
    auto px = g.readback(rt, 64, 64);
    if (argc > 1) Gpu::writePng(argv[1], px, 64, 64);
    auto at4 = [&](int x, int y) { return &px[size_t(y * 64 + x) * 4]; };
    const uint8_t *tl = at4(8, 8), *tr = at4(56, 8), *bl = at4(8, 56);
    std::printf("TL %d,%d,%d TR %d,%d,%d BL %d,%d,%d\n", tl[0],tl[1],tl[2],tr[0],tr[1],tr[2],bl[0],bl[1],bl[2]);
    const bool ok = abs(tl[0]-128) < 3 && tl[1] == 0 && tr[1] == 255 && tr[0] == 0 && bl[2] == 255;
    g.shutdown();
    std::puts(ok ? "gpu smoke OK" : "gpu smoke FAILED");
    return ok ? 0 : 1;
}

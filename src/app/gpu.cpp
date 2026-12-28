#include "app/gpu.h"
#include "stb_image_write.h"
#include <algorithm>
#include <cstring>

namespace rf {

void fatal(const std::string& what) {
    std::string msg = what + ": " + SDL_GetError();
    SDL_LogCritical(SDL_LOG_CATEGORY_APPLICATION, "%s", msg.c_str());
    std::exit(1);
}

void Gpu::init(SDL_Window* window, bool debug) {
    dev = SDL_CreateGPUDevice(SDL_GPU_SHADERFORMAT_MSL | SDL_GPU_SHADERFORMAT_DXIL, debug, nullptr);
    if (!dev) fatal("Could not open the graphics device");
    win = window;
    if (win && !SDL_ClaimWindowForGPUDevice(dev, win)) fatal("Could not attach the window");
}

void Gpu::shutdown() {
    if (!dev) return;
    SDL_WaitForGPUIdle(dev);
    if (win) SDL_ReleaseWindowFromGPUDevice(dev, win);
    SDL_DestroyGPUDevice(dev);
    dev = nullptr;
}

SDL_GPUShader* Gpu::shader(const std::string& name, ShaderCounts counts) const {
    const bool msl = (SDL_GetGPUShaderFormats(dev) & SDL_GPU_SHADERFORMAT_MSL) != 0;
    const std::string file = name + (msl ? ".msl" : ".dxil");
    const char* base = SDL_GetBasePath();
    size_t size = 0;
    void* code = SDL_LoadFile((std::string(base ? base : "") + "shaders/" + file).c_str(), &size);
    if (!code && *RF_SHADER_DIR) code = SDL_LoadFile((std::string(RF_SHADER_DIR "/") + file).c_str(), &size);
    if (!code) fatal("Missing shader " + file);
    SDL_GPUShaderCreateInfo ci{};
    ci.code = static_cast<const Uint8*>(code);
    ci.code_size = size;
    ci.entrypoint = msl ? "main0" : "main"; // SPIRV-Cross renames main for Metal
    ci.format = msl ? SDL_GPU_SHADERFORMAT_MSL : SDL_GPU_SHADERFORMAT_DXIL;
    ci.stage = name.ends_with(".vert") ? SDL_GPU_SHADERSTAGE_VERTEX : SDL_GPU_SHADERSTAGE_FRAGMENT;
    ci.num_samplers = counts.samplers;
    ci.num_uniform_buffers = counts.uniforms;
    SDL_GPUShader* s = SDL_CreateGPUShader(dev, &ci);
    SDL_free(code);
    if (!s) fatal("Shader " + name);
    return s;
}

SDL_GPUBuffer* Gpu::buffer(SDL_GPUBufferUsageFlags usage, const void* data, size_t bytes) const {
    SDL_GPUBufferCreateInfo bi{};
    bi.usage = usage;
    bi.size = static_cast<Uint32>(std::max<size_t>(bytes, 16));
    SDL_GPUBuffer* b = SDL_CreateGPUBuffer(dev, &bi);
    if (!b) fatal("Buffer");
    if (data && bytes) {
        SDL_GPUTransferBufferCreateInfo ti{SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD, bi.size, 0};
        SDL_GPUTransferBuffer* tb = SDL_CreateGPUTransferBuffer(dev, &ti);
        void* p = SDL_MapGPUTransferBuffer(dev, tb, false);
        if (!p) fatal("Map");
        std::memcpy(p, data, bytes);
        SDL_UnmapGPUTransferBuffer(dev, tb);
        SDL_GPUCommandBuffer* cb = SDL_AcquireGPUCommandBuffer(dev);
        SDL_GPUCopyPass* cp = SDL_BeginGPUCopyPass(cb);
        SDL_GPUTransferBufferLocation src{tb, 0};
        SDL_GPUBufferRegion dst{b, 0, static_cast<Uint32>(bytes)};
        SDL_UploadToGPUBuffer(cp, &src, &dst, false);
        SDL_EndGPUCopyPass(cp);
        SDL_SubmitGPUCommandBuffer(cb);
        SDL_ReleaseGPUTransferBuffer(dev, tb);
    }
    return b;
}

SDL_GPUTexture* Gpu::texture2D(SDL_GPUTextureFormat fmt, uint32_t w, uint32_t h, const std::vector<const void*>& layers,
                               uint32_t bpp, bool mips, bool forceArray) const {
    SDL_GPUTextureCreateInfo ti{};
    const bool array = forceArray || layers.size() > 1;
    ti.type = array ? SDL_GPU_TEXTURETYPE_2D_ARRAY : SDL_GPU_TEXTURETYPE_2D;
    ti.format = fmt;
    ti.usage = SDL_GPU_TEXTUREUSAGE_SAMPLER | (mips ? SDL_GPU_TEXTUREUSAGE_COLOR_TARGET : 0u);
    ti.width = w;
    ti.height = h;
    ti.layer_count_or_depth = static_cast<Uint32>(layers.size());
    ti.num_levels = 1;
    if (mips) for (uint32_t m = std::max(w, h); m > 1; m >>= 1) ti.num_levels++;
    SDL_GPUTexture* t = SDL_CreateGPUTexture(dev, &ti);
    if (!t) fatal("Texture");
    const uint32_t bytes = w * h * bpp;
    SDL_GPUTransferBufferCreateInfo bi{SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD, bytes * ti.layer_count_or_depth, 0};
    SDL_GPUTransferBuffer* tb = SDL_CreateGPUTransferBuffer(dev, &bi);
    auto* p = static_cast<uint8_t*>(SDL_MapGPUTransferBuffer(dev, tb, false));
    if (!p) fatal("Map texture");
    for (size_t i = 0; i < layers.size(); i++) std::memcpy(p + i * bytes, layers[i], bytes);
    SDL_UnmapGPUTransferBuffer(dev, tb);
    SDL_GPUCommandBuffer* cb = SDL_AcquireGPUCommandBuffer(dev);
    SDL_GPUCopyPass* cp = SDL_BeginGPUCopyPass(cb);
    for (uint32_t i = 0; i < layers.size(); i++) {
        SDL_GPUTextureTransferInfo src{tb, i * bytes, w, h};
        SDL_GPUTextureRegion dst{};
        dst.texture = t;
        dst.layer = i;
        dst.w = w;
        dst.h = h;
        dst.d = 1;
        SDL_UploadToGPUTexture(cp, &src, &dst, false);
    }
    SDL_EndGPUCopyPass(cp);
    if (mips) SDL_GenerateMipmapsForGPUTexture(cb, t);
    SDL_SubmitGPUCommandBuffer(cb);
    SDL_ReleaseGPUTransferBuffer(dev, tb);
    return t;
}

std::vector<uint8_t> Gpu::readback(SDL_GPUTexture* tex, uint32_t w, uint32_t h) const {
    SDL_GPUTransferBufferCreateInfo bi{SDL_GPU_TRANSFERBUFFERUSAGE_DOWNLOAD, w * h * 4, 0};
    SDL_GPUTransferBuffer* tb = SDL_CreateGPUTransferBuffer(dev, &bi);
    SDL_GPUCommandBuffer* cb = SDL_AcquireGPUCommandBuffer(dev);
    SDL_GPUCopyPass* cp = SDL_BeginGPUCopyPass(cb);
    SDL_GPUTextureRegion src{};
    src.texture = tex;
    src.w = w;
    src.h = h;
    src.d = 1;
    SDL_GPUTextureTransferInfo dst{tb, 0, w, h};
    SDL_DownloadFromGPUTexture(cp, &src, &dst);
    SDL_EndGPUCopyPass(cp);
    SDL_GPUFence* f = SDL_SubmitGPUCommandBufferAndAcquireFence(cb);
    SDL_WaitForGPUFences(dev, true, &f, 1);
    SDL_ReleaseGPUFence(dev, f);
    std::vector<uint8_t> out(size_t(w) * h * 4);
    void* p = SDL_MapGPUTransferBuffer(dev, tb, false);
    if (!p) fatal("Map readback");
    std::memcpy(out.data(), p, out.size());
    SDL_UnmapGPUTransferBuffer(dev, tb);
    SDL_ReleaseGPUTransferBuffer(dev, tb);
    return out;
}

bool Gpu::writePng(const std::string& path, const std::vector<uint8_t>& rgba, uint32_t w, uint32_t h, bool clear) {
    std::vector<uint8_t> opaque = rgba;
    if (!clear) for (size_t i = 3; i < opaque.size(); i += 4) opaque[i] = 255;
    return stbi_write_png(path.c_str(), int(w), int(h), 4, opaque.data(), int(w * 4)) != 0;
}

} // namespace rf

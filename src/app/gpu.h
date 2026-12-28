// Thin helpers over SDL_GPU: shader loading, uploads, readback.
#pragma once
#include <SDL3/SDL.h>
#include <cstdint>
#include <string>
#include <vector>

namespace rf {

[[noreturn]] void fatal(const std::string& what);

struct ShaderCounts { uint32_t samplers = 0, uniforms = 0; };

class Gpu {
public:
    // window may be null (offscreen only).
    void init(SDL_Window* window, bool debug);
    void shutdown();

    SDL_GPUShader* shader(const std::string& name, ShaderCounts counts) const; // "terrain.vert"
    SDL_GPUBuffer* buffer(SDL_GPUBufferUsageFlags usage, const void* data, size_t bytes) const;
    // pixels: tightly packed layers, mip 0. Mips are generated when levels > 1.
    SDL_GPUTexture* texture2D(SDL_GPUTextureFormat fmt, uint32_t w, uint32_t h, const std::vector<const void*>& layers,
                              uint32_t bytesPerPixel, bool mips, bool forceArray = false) const;
    std::vector<uint8_t> readback(SDL_GPUTexture* tex, uint32_t w, uint32_t h) const; // RGBA8 only
    static bool writePng(const std::string& path, const std::vector<uint8_t>& rgba, uint32_t w, uint32_t h, bool clear = false); // clear: keeps what is see-through

    SDL_GPUDevice* dev = nullptr;
    SDL_Window* win = nullptr;
};

} // namespace rf

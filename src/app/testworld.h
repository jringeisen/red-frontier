#pragma once
#include "app/renderer.h"

namespace rf {
// green 0..1000: how far Mars has come. rain 0..1, with thunder above 0.7. keepOut as in Renderer::setPlants.
void greenWorld(Renderer& r, const Terrain& t, const Ground& g, int green, float rain, std::vector<glm::vec4> keepOut);
} // namespace rf

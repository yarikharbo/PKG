#pragma once

#include "VirtualGrid.h"

#include <cstdint>
#include <string>
#include <vector>

namespace scenes {

struct SceneLayer {
    SceneLayer(int width, int height, std::uint32_t color)
        : grid(width, height), argb(color) {}

    VirtualGrid grid;
    std::uint32_t argb = 0xFFFFFFFF; // 0xAARRGGBB
};

struct Scene {
    std::string id;
    std::string title;
    int width = 321;
    int height = 241;
    std::uint32_t backgroundTop = 0xFFFFFFFF;
    std::uint32_t backgroundBottom = 0xFFFFFFFF;
    std::vector<SceneLayer> layers;
};

std::vector<std::string> ids();
std::string title(const std::string& id);
Scene build(const std::string& id);

} // namespace scenes

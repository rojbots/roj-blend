#pragma once

#include "../scene/SceneTypes.h"
#include <cstdint>
#include <string>

namespace blendcraft {

struct LoadModelResult {
    bool ok = false;
    std::string error;
    ModelAsset asset;
};

class BlendSceneLoader {
public:
    static LoadModelResult loadFromFile(const std::string& filePath, int maxTextureSize = 1024);
    static LoadModelResult loadFromBuffer(const uint8_t* data, size_t size,
                                          const std::string& displayName,
                                          int maxTextureSize = 1024);
};

} // namespace blendcraft

#pragma once

#include <string>

namespace blendcraft {

struct VulkanProbeResult {
    bool supported = false;
    uint32_t apiVersion = 0;
    std::string deviceName = "Unavailable";
};

class VulkanProbe {
public:
    static VulkanProbeResult probe();
};

} // namespace blendcraft

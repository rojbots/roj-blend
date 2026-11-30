#pragma once

#include "../scene/SceneManager.h"
#include "../perf/AdaptiveQuality.h"
#include "VulkanProbe.h"
#include <chrono>
#include <cstdint>

namespace blendcraft {

class RenderEngine {
public:
    RenderEngine();
    ~RenderEngine();

    bool initializeGl();
    void resize(int width, int height);
    void renderFrame(SceneManager& scene);
    void releaseGpuResources(SceneManager& scene);
    void setLightingPreset(int preset) { lightingPreset_ = preset; }

    AdaptiveQualityController& adaptiveQuality() { return adaptive_; }
    PerfTelemetry telemetry() const { return telemetry_; }

private:
    void ensureShadowMap(int size);
    void ensureOffscreenFbo(int width, int height);
    void uploadModelIfNeeded(SceneModelInstance& inst);
    void deleteModelGpu(SceneModelInstance& inst);
    void drawMeshPart(const MeshPart& part, int lodLevel);

    uint32_t pbrProg_ = 0;
    uint32_t shadowProg_ = 0;
    uint32_t gridProg_ = 0;
    uint32_t blitProg_ = 0;

    uint32_t gridVao_ = 0;
    uint32_t gridVbo_ = 0;
    uint32_t emptyVao_ = 0;

    // Shadow map FBO
    uint32_t shadowFbo_ = 0;
    uint32_t shadowTex_ = 0;
    int shadowMapSize_ = 0;

    // Offscreen Dynamic Resolution FBO
    uint32_t offscreenFbo_ = 0;
    uint32_t offscreenColorTex_ = 0;
    uint32_t offscreenDepthRbo_ = 0;
    int offscreenW_ = 0;
    int offscreenH_ = 0;

    int viewportW_ = 1280;
    int viewportH_ = 720;
    int lightingPreset_ = 0; // 0 = Daylight, 1 = Studio, 2 = Sunset
    bool glInitialized_ = false;

    AdaptiveQualityController adaptive_;
    VulkanProbeResult vulkanInfo_;
    PerfTelemetry telemetry_;

    std::chrono::steady_clock::time_point lastFrameTime_;
    bool hasLastFrame_ = false;
};

} // namespace blendcraft

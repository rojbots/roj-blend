#pragma once

#include "../scene/SceneTypes.h"

namespace blendcraft {

class AdaptiveQualityController {
public:
    void setSettings(const QualitySettings& s) { settings_ = s; }
    const QualitySettings& settings() const { return settings_; }

    // Called once per frame with actual frame time in ms and whether user is actively touching/orbiting
    void onFrame(float frameTimeMs, bool userInteracting);

    float activeResolutionScale() const { return activeResScale_; }
    int activeLodLevel() const { return activeLodLevel_; }
    bool shadowsEnabledThisFrame() const { return shadowsThisFrame_; }
    float smoothedFps() const { return smoothedFps_; }
    float smoothedFrameMs() const { return smoothedFrameMs_; }

private:
    QualitySettings settings_;
    float smoothedFrameMs_ = 16.6f;
    float smoothedFps_ = 60.0f;
    float activeResScale_ = 0.9f;
    int activeLodLevel_ = 0;
    bool shadowsThisFrame_ = true;
    float idleRecoveryTimer_ = 0.0f;
};

} // namespace blendcraft

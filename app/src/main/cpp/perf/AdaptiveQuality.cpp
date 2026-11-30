#include "AdaptiveQuality.h"

#include <algorithm>

namespace blendcraft {

void AdaptiveQualityController::onFrame(float frameTimeMs, bool userInteracting) {
    float clampedMs = std::clamp(frameTimeMs, 1.0f, 200.0f);
    smoothedFrameMs_ = smoothedFrameMs_ * 0.88f + clampedMs * 0.12f;
    smoothedFps_ = 1000.0f / std::max(1.0f, smoothedFrameMs_);

    float targetMs = 1000.0f / static_cast<float>(std::max(24, settings_.targetFps));
    float baseScale = std::clamp(settings_.internalResolutionScale, 0.5f, 1.0f);

    if (!settings_.adaptiveQuality) {
        activeResScale_ = baseScale;
        activeLodLevel_ = (settings_.lodBias > 0) ? (settings_.lodBias - 1) : 0;
        shadowsThisFrame_ = (settings_.shadowQuality > 0);
        return;
    }

    // Subtle, non-jarring dynamic scaling:
    // 1. During active camera motion, allow slight resolution softening (min 0.72x of base) to keep 60fps silky
    // 2. When user stops touching, smoothly restore crisp full quality over ~0.35s
    if (userInteracting) {
        idleRecoveryTimer_ = 0.0f;
        if (smoothedFrameMs_ > targetMs * 1.15f) {
            activeResScale_ = std::max(0.62f, activeResScale_ - 0.025f);
        } else {
            float targetInteractScale = std::max(0.75f, baseScale * 0.90f);
            activeResScale_ += (targetInteractScale - activeResScale_) * 0.12f;
        }
    } else {
        idleRecoveryTimer_ += clampedMs * 0.001f;
        if (smoothedFrameMs_ > targetMs * 1.25f) {
            // Device GPU under heavy load: step down gently without destroying visual quality
            activeResScale_ = std::max(0.60f, activeResScale_ - 0.015f);
        } else if (smoothedFrameMs_ < targetMs * 0.88f && idleRecoveryTimer_ > 0.2f) {
            // Headroom available: smoothly restore up to user's configured resolution scale
            activeResScale_ = std::min(baseScale, activeResScale_ + 0.02f);
        }
    }

    // Adaptive LOD level selection (respecting manual override if lodBias > 0)
    if (settings_.lodBias > 0) {
        activeLodLevel_ = std::clamp(settings_.lodBias - 1, 0, 2);
    } else if (smoothedFrameMs_ > targetMs * 1.45f) {
        activeLodLevel_ = 2;
    } else if (smoothedFrameMs_ > targetMs * 1.18f || (userInteracting && smoothedFrameMs_ > targetMs * 1.05f)) {
        activeLodLevel_ = 1;
    } else {
        activeLodLevel_ = 0;
    }

    // Keep shadows enabled unless preset disables them or device drops severely below 22fps
    shadowsThisFrame_ = (settings_.shadowQuality > 0) && (smoothedFps_ > 22.0f || !userInteracting);
}

} // namespace blendcraft

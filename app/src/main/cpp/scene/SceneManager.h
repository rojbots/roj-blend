#pragma once

#include "SceneTypes.h"
#include <memory>
#include <mutex>
#include <string>
#include <vector>

namespace blendcraft {

struct OrbitCamera {
    Vec3 target{0.0f, 1.0f, 0.0f};
    float yawRad = 0.65f;
    float pitchRad = 0.35f;
    float distance = 8.5f;
    float fovDeg = 48.0f;

    // Inertia velocities for smooth touch feel
    float yawVel = 0.0f;
    float pitchVel = 0.0f;
    bool isInteracting = false;

    Vec3 eyePosition() const {
        float cp = std::cos(pitchRad);
        return {
            target.x + distance * cp * std::sin(yawRad),
            target.y + distance * std::sin(pitchRad),
            target.z + distance * cp * std::cos(yawRad)
        };
    }

    Mat4 viewMatrix() const {
        return Mat4::lookAt(eyePosition(), target, {0, 1, 0});
    }

    Mat4 projectionMatrix(float aspect) const {
        return Mat4::perspective(fovDeg * kDegToRad, aspect, 0.05f, 300.0f);
    }

    void update(float dt) {
        if (!isInteracting) {
            yawRad += yawVel * dt;
            pitchRad = std::clamp(pitchRad + pitchVel * dt, -1.45f, 1.45f);
            float damp = std::exp(-8.5f * dt);
            yawVel *= damp;
            pitchVel *= damp;
            if (std::fabs(yawVel) < 1e-4f) yawVel = 0.0f;
            if (std::fabs(pitchVel) < 1e-4f) pitchVel = 0.0f;
        }
    }

    Ray screenPointToRay(float normX, float normY, float aspect) const {
        // normX, normY in [0..1] from top-left
        float ndcX = normX * 2.0f - 1.0f;
        float ndcY = 1.0f - normY * 2.0f;
        Mat4 invVP = (projectionMatrix(aspect) * viewMatrix()).inverse();
        Vec3 nearPt = invVP.transformPoint({ndcX, ndcY, -1.0f});
        Vec3 farPt = invVP.transformPoint({ndcX, ndcY, 1.0f});
        return {nearPt, (farPt - nearPt).normalized()};
    }
};

class SceneManager {
public:
    int addModelFromFile(const std::string& filePath, const std::string& displayName,
                         int maxTexSize, std::string& outError);
    bool removeModel(int modelId);
    void clearScene();

    SceneModelInstance* findModel(int modelId);
    const std::vector<std::unique_ptr<SceneModelInstance>>& models() const { return models_; }
    std::vector<std::unique_ptr<SceneModelInstance>>& modelsMutable() { return models_; }

    int selectedModelId() const { return selectedModelId_; }
    void setSelectedModelId(int id) { selectedModelId_ = id; }

    // Camera & touch controls
    OrbitCamera& camera() { return camera_; }
    const OrbitCamera& camera() const { return camera_; }
    void orbitCamera(float dxNorm, float dyNorm, float sensitivity);
    void panCamera(float dxNorm, float dyNorm, float sensitivity);
    void zoomCamera(float scaleFactor, float sensitivity);
    void focusOnModel(int modelId);
    void resetCamera();

    // Picking & moving models on XZ plane
    int pickModelAt(float normX, float normY, float aspect);
    void dragSelectedModelOnPlane(float dxNorm, float dyNorm, float aspect, bool verticalAxis);

    // Model transform & edits
    void setModelTransform(int modelId, Vec3 pos, Vec3 rotDeg, Vec3 scale);
    void setModelVisible(int modelId, bool visible);
    void setPartVisible(int modelId, int partIndex, bool visible);
    void setPartColorOverride(int modelId, int partIndex, bool enabled, Vec4 rgba);
    void setMaterialProperties(int modelId, int matIndex, Vec4 rgba, float roughness, float metallic, float alpha);
    void applyMaterialPreset(int modelId, int matIndex, int presetId);

    // Animation & bone posing
    void setAnimationPlaying(int modelId, bool playing);
    void restartAnimation(int modelId);
    void setAnimationSpeed(int modelId, float speed);
    void setAnimationClip(int modelId, int clipIndex);
    void setBoneUserPose(int modelId, int boneIndex, Vec3 eulerDeg);
    void resetAllBonePoses(int modelId);

    void update(float deltaSec);

    // Serializes current scene state to JSON for Kotlin UI
    std::string exportSceneJson() const;

    std::mutex& mutex() { return mutex_; }

private:
    std::mutex mutex_;
    std::vector<std::unique_ptr<SceneModelInstance>> models_;
    int nextModelId_ = 1;
    int selectedModelId_ = -1;
    OrbitCamera camera_;
};

} // namespace blendcraft

#include "SceneManager.h"
#include "AnimationSystem.h"
#include "../blend/BlendSceneLoader.h"

#include <algorithm>
#include <cmath>
#include <sstream>

namespace blendcraft {

namespace {

std::string jsonEscape(const std::string& s) {
    std::string out;
    out.reserve(s.size() + 8);
    for (char c : s) {
        if (c == '"') out += "\\\"";
        else if (c == '\\') out += "\\\\";
        else if (c == '\n') out += "\\n";
        else if (c == '\r') out += "\\r";
        else if (static_cast<unsigned char>(c) >= 0x20) out += c;
    }
    return out;
}

} // namespace

int SceneManager::addModelFromFile(const std::string& filePath, const std::string& displayName,
                                   int maxTexSize, std::string& outError) {
    auto res = BlendSceneLoader::loadFromFile(filePath, maxTexSize);
    if (!res.ok) {
        outError = res.error;
        return -1;
    }

    std::lock_guard<std::mutex> lock(mutex_);
    auto inst = std::make_unique<SceneModelInstance>();
    inst->id = nextModelId_++;
    inst->displayName = displayName.empty() ? res.asset.name : displayName;
    inst->asset = std::move(res.asset);

    // Smart placement: first model at origin, subsequent models spaced cleanly around center
    size_t existingCount = models_.size();
    if (existingCount > 0) {
        float angle = static_cast<float>(existingCount - 1) * 1.15f;
        float radius = 2.4f + 0.6f * static_cast<float>((existingCount - 1) / 4);
        inst->position = {std::cos(angle) * radius, 0.0f, std::sin(angle) * radius};
    }

    // Place bottom of bounding box cleanly on Y=0 ground if it sits below or floating slightly
    if (inst->asset.localBounds.valid() && existingCount > 0) {
        float minY = inst->asset.localBounds.minPt.y;
        if (std::fabs(minY) > 0.01f && minY < 1.0f) {
            inst->position.y = -minY;
        }
    }

    if (!inst->asset.skeleton.clips.empty()) {
        inst->activeClipIndex = 0;
        inst->playingAnimation = true;
        AnimationSystem::updateModelAnimation(*inst, 0.0f);
    }

    int assignedId = inst->id;
    models_.push_back(std::move(inst));
    selectedModelId_ = assignedId;

    if (models_.size() == 1) {
        // Auto-frame first loaded model
        const auto& b = models_[0]->worldBounds();
        if (b.valid()) {
            camera_.target = b.center();
            camera_.distance = std::clamp(b.radius() * 2.5f, 2.5f, 35.0f);
        }
    }

    return assignedId;
}

bool SceneManager::removeModel(int modelId) {
    std::lock_guard<std::mutex> lock(mutex_);
    auto it = std::find_if(models_.begin(), models_.end(),
                           [modelId](const auto& m) { return m->id == modelId; });
    if (it == models_.end()) return false;
    models_.erase(it);
    if (selectedModelId_ == modelId) {
        selectedModelId_ = models_.empty() ? -1 : models_.back()->id;
    }
    return true;
}

void SceneManager::clearScene() {
    std::lock_guard<std::mutex> lock(mutex_);
    models_.clear();
    selectedModelId_ = -1;
}

SceneModelInstance* SceneManager::findModel(int modelId) {
    for (auto& m : models_) {
        if (m->id == modelId) return m.get();
    }
    return nullptr;
}

void SceneManager::orbitCamera(float dxNorm, float dyNorm, float sensitivity) {
    std::lock_guard<std::mutex> lock(mutex_);
    float scale = 3.2f * sensitivity;
    camera_.yawRad -= dxNorm * scale;
    camera_.pitchRad = std::clamp(camera_.pitchRad + dyNorm * scale, -1.45f, 1.45f);
    camera_.yawVel = -dxNorm * scale * 12.0f;
    camera_.pitchVel = dyNorm * scale * 12.0f;
}

void SceneManager::panCamera(float dxNorm, float dyNorm, float sensitivity) {
    std::lock_guard<std::mutex> lock(mutex_);
    Vec3 eye = camera_.eyePosition();
    Vec3 forward = (camera_.target - eye).normalized();
    Vec3 right = forward.cross({0, 1, 0}).normalized();
    Vec3 up = right.cross(forward).normalized();
    float panSpeed = camera_.distance * 1.15f * sensitivity;
    camera_.target += right * (-dxNorm * panSpeed) + up * (dyNorm * panSpeed);
}

void SceneManager::zoomCamera(float scaleFactor, float sensitivity) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (scaleFactor <= 0.01f) return;
    float factor = std::pow(scaleFactor, sensitivity);
    camera_.distance = std::clamp(camera_.distance / factor, 0.8f, 90.0f);
}

void SceneManager::focusOnModel(int modelId) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (auto* m = findModel(modelId)) {
        AABB b = m->worldBounds();
        if (b.valid()) {
            camera_.target = b.center();
            camera_.distance = std::clamp(b.radius() * 2.6f, 2.0f, 35.0f);
        }
    }
}

void SceneManager::resetCamera() {
    std::lock_guard<std::mutex> lock(mutex_);
    camera_.yawRad = 0.65f;
    camera_.pitchRad = 0.35f;
    camera_.yawVel = 0.0f;
    camera_.pitchVel = 0.0f;
    if (!models_.empty()) {
        AABB all;
        for (const auto& m : models_) {
            if (!m->visible) continue;
            AABB wb = m->worldBounds();
            if (wb.valid()) {
                all.expand(wb.minPt);
                all.expand(wb.maxPt);
            }
        }
        if (all.valid()) {
            camera_.target = all.center();
            camera_.distance = std::clamp(all.radius() * 2.4f, 3.0f, 40.0f);
            return;
        }
    }
    camera_.target = {0, 1.0f, 0};
    camera_.distance = 8.5f;
}

int SceneManager::pickModelAt(float normX, float normY, float aspect) {
    std::lock_guard<std::mutex> lock(mutex_);
    Ray ray = camera_.screenPointToRay(normX, normY, aspect);
    int bestId = -1;
    float bestT = 1e30f;

    for (const auto& m : models_) {
        if (!m->visible) continue;
        Mat4 wm = m->worldMatrix();
        // Test each visible part AABB for tighter accuracy than whole-model bounds
        for (const auto& p : m->asset.parts) {
            if (!p.visible) continue;
            AABB pb = p.localBounds.transformed(wm);
            float t = 0.0f;
            if (ray.intersectAABB(pb, t) && t < bestT) {
                bestT = t;
                bestId = m->id;
            }
        }
    }
    selectedModelId_ = bestId;
    return bestId;
}

void SceneManager::dragSelectedModelOnPlane(float dxNorm, float dyNorm, float aspect, bool verticalAxis) {
    std::lock_guard<std::mutex> lock(mutex_);
    auto* m = findModel(selectedModelId_);
    if (!m) return;
    (void)aspect;

    Vec3 eye = camera_.eyePosition();
    Vec3 forward = (camera_.target - eye);
    forward.y = 0.0f;
    forward = (forward.lengthSq() > 1e-4f) ? forward.normalized() : Vec3(0, 0, -1);
    Vec3 right = forward.cross({0, 1, 0}).normalized();
    float moveScale = camera_.distance * 1.25f;

    if (verticalAxis) {
        m->position.y -= dyNorm * moveScale;
    } else {
        m->position += right * (dxNorm * moveScale) + forward * (-dyNorm * moveScale);
    }
}

void SceneManager::setModelTransform(int modelId, Vec3 pos, Vec3 rotDeg, Vec3 scale) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (auto* m = findModel(modelId)) {
        m->position = pos;
        m->rotationDeg = rotDeg;
        m->scale = {std::max(0.05f, scale.x), std::max(0.05f, scale.y), std::max(0.05f, scale.z)};
    }
}

void SceneManager::setModelVisible(int modelId, bool visible) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (auto* m = findModel(modelId)) m->visible = visible;
}

void SceneManager::setPartVisible(int modelId, int partIndex, bool visible) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (auto* m = findModel(modelId)) {
        if (partIndex >= 0 && partIndex < static_cast<int>(m->asset.parts.size())) {
            m->asset.parts[partIndex].visible = visible;
        }
    }
}

void SceneManager::setPartColorOverride(int modelId, int partIndex, bool enabled, Vec4 rgba) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (auto* m = findModel(modelId)) {
        if (partIndex >= 0 && partIndex < static_cast<int>(m->asset.parts.size())) {
            m->asset.parts[partIndex].hasColorOverride = enabled;
            m->asset.parts[partIndex].colorOverride = rgba;
        }
    }
}

void SceneManager::setMaterialProperties(int modelId, int matIndex, Vec4 rgba, float roughness, float metallic, float alpha) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (auto* m = findModel(modelId)) {
        if (matIndex >= 0 && matIndex < static_cast<int>(m->asset.materials.size())) {
            auto& mat = m->asset.materials[matIndex];
            mat.baseColor = {rgba.x, rgba.y, rgba.z, alpha};
            mat.roughness = std::clamp(roughness, 0.04f, 1.0f);
            mat.metallic = std::clamp(metallic, 0.0f, 1.0f);
            mat.alpha = std::clamp(alpha, 0.05f, 1.0f);
            mat.transparent = (mat.alpha < 0.99f);
        }
    }
}

void SceneManager::applyMaterialPreset(int modelId, int matIndex, int presetId) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (auto* m = findModel(modelId)) {
        if (matIndex >= 0 && matIndex < static_cast<int>(m->asset.materials.size())) {
            auto& mat = m->asset.materials[matIndex];
            switch (presetId) {
                case 0: // Clay Matte
                    mat.roughness = 0.85f; mat.metallic = 0.0f; mat.alpha = 1.0f; mat.transparent = false; break;
                case 1: // Glossy Plastic
                    mat.roughness = 0.18f; mat.metallic = 0.0f; mat.alpha = 1.0f; mat.transparent = false; break;
                case 2: // Brushed Metal
                    mat.roughness = 0.25f; mat.metallic = 0.95f; mat.alpha = 1.0f; mat.transparent = false; break;
                case 3: // Frosted Glass
                    mat.roughness = 0.12f; mat.metallic = 0.05f; mat.alpha = 0.45f; mat.transparent = true; break;
                case 4: // Gold
                    mat.baseColor = {0.95f, 0.76f, 0.28f, 1.0f}; mat.roughness = 0.22f; mat.metallic = 1.0f; mat.alpha = 1.0f; mat.transparent = false; break;
            }
        }
    }
}

void SceneManager::setAnimationPlaying(int modelId, bool playing) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (auto* m = findModel(modelId)) m->playingAnimation = playing;
}

void SceneManager::restartAnimation(int modelId) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (auto* m = findModel(modelId)) {
        m->animationTimeSec = 0.0f;
        AnimationSystem::updateModelAnimation(*m, 0.0f);
    }
}

void SceneManager::setAnimationSpeed(int modelId, float speed) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (auto* m = findModel(modelId)) m->animationSpeed = std::clamp(speed, 0.1f, 3.0f);
}

void SceneManager::setAnimationClip(int modelId, int clipIndex) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (auto* m = findModel(modelId)) {
        if (clipIndex >= 0 && clipIndex < static_cast<int>(m->asset.skeleton.clips.size())) {
            m->activeClipIndex = clipIndex;
            m->animationTimeSec = 0.0f;
            AnimationSystem::updateModelAnimation(*m, 0.0f);
        }
    }
}

void SceneManager::setBoneUserPose(int modelId, int boneIndex, Vec3 eulerDeg) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (auto* m = findModel(modelId)) {
        if (boneIndex >= 0 && boneIndex < static_cast<int>(m->asset.skeleton.bones.size())) {
            m->asset.skeleton.bones[boneIndex].userPoseEulerDeg = eulerDeg;
            AnimationSystem::updateModelAnimation(*m, 0.0f);
        }
    }
}

void SceneManager::resetAllBonePoses(int modelId) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (auto* m = findModel(modelId)) {
        for (auto& b : m->asset.skeleton.bones) b.userPoseEulerDeg = {0, 0, 0};
        AnimationSystem::updateModelAnimation(*m, 0.0f);
    }
}

void SceneManager::update(float deltaSec) {
    std::lock_guard<std::mutex> lock(mutex_);
    camera_.update(deltaSec);
    for (auto& m : models_) {
        if (m->visible && !m->asset.skeleton.bones.empty()) {
            AnimationSystem::updateModelAnimation(*m, deltaSec);
        }
    }
}

std::string SceneManager::exportSceneJson() const {
    std::ostringstream ss;
    ss << "{\"selectedId\":" << selectedModelId_ << ",\"models\":[";
    for (size_t i = 0; i < models_.size(); ++i) {
        const auto& m = *models_[i];
        if (i > 0) ss << ",";
        ss << "{"
           << "\"id\":" << m.id
           << ",\"name\":\"" << jsonEscape(m.displayName) << "\""
           << ",\"blenderVersion\":\"" << jsonEscape(m.asset.blenderVersion) << "\""
           << ",\"compression\":\"" << jsonEscape(m.asset.compressionType) << "\""
           << ",\"visible\":" << (m.visible ? "true" : "false")
           << ",\"verts\":" << m.asset.totalVertices
           << ",\"tris\":" << m.asset.totalTriangles
           << ",\"pos\":[" << m.position.x << "," << m.position.y << "," << m.position.z << "]"
           << ",\"rot\":[" << m.rotationDeg.x << "," << m.rotationDeg.y << "," << m.rotationDeg.z << "]"
           << ",\"scale\":[" << m.scale.x << "," << m.scale.y << "," << m.scale.z << "]"
           << ",\"playing\":" << (m.playingAnimation ? "true" : "false")
           << ",\"speed\":" << m.animationSpeed
           << ",\"activeClip\":" << m.activeClipIndex;

        // Parts
        ss << ",\"parts\":[";
        for (size_t p = 0; p < m.asset.parts.size(); ++p) {
            const auto& pt = m.asset.parts[p];
            if (p > 0) ss << ",";
            ss << "{\"idx\":" << p
               << ",\"name\":\"" << jsonEscape(pt.name) << "\""
               << ",\"visible\":" << (pt.visible ? "true" : "false")
               << ",\"matIdx\":" << pt.materialIndex
               << ",\"override\":" << (pt.hasColorOverride ? "true" : "false")
               << ",\"color\":[" << pt.colorOverride.x << "," << pt.colorOverride.y << "," << pt.colorOverride.z << "]}";
        }
        ss << "]";

        // Materials
        ss << ",\"materials\":[";
        for (size_t mt = 0; mt < m.asset.materials.size(); ++mt) {
            const auto& mat = m.asset.materials[mt];
            if (mt > 0) ss << ",";
            ss << "{\"idx\":" << mt
               << ",\"name\":\"" << jsonEscape(mat.name) << "\""
               << ",\"color\":[" << mat.baseColor.x << "," << mat.baseColor.y << "," << mat.baseColor.z << "]"
               << ",\"roughness\":" << mat.roughness
               << ",\"metallic\":" << mat.metallic
               << ",\"alpha\":" << mat.alpha << "}";
        }
        ss << "]";

        // Bones
        ss << ",\"bones\":[";
        for (size_t b = 0; b < m.asset.skeleton.bones.size(); ++b) {
            const auto& bn = m.asset.skeleton.bones[b];
            if (b > 0) ss << ",";
            ss << "{\"idx\":" << b
               << ",\"name\":\"" << jsonEscape(bn.name) << "\""
               << ",\"pose\":[" << bn.userPoseEulerDeg.x << "," << bn.userPoseEulerDeg.y << "," << bn.userPoseEulerDeg.z << "]}";
        }
        ss << "]";

        // Clips
        ss << ",\"clips\":[";
        for (size_t c = 0; c < m.asset.skeleton.clips.size(); ++c) {
            const auto& cl = m.asset.skeleton.clips[c];
            if (c > 0) ss << ",";
            ss << "{\"idx\":" << c
               << ",\"name\":\"" << jsonEscape(cl.name) << "\""
               << ",\"frames\":" << (cl.frameEnd - cl.frameStart) << "}";
        }
        ss << "]}";
    }
    ss << "]}";
    return ss.str();
}

} // namespace blendcraft

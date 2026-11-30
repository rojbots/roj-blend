#pragma once

#include "../core/Math3D.h"
#include <cstdint>
#include <string>
#include <vector>

namespace blendcraft {

struct Vertex {
    Vec3 position;
    Vec3 normal{0, 1, 0};
    Vec2 uv{0, 0};
    uint16_t boneIndices[4] = {0, 0, 0, 0};
    float boneWeights[4] = {0.0f, 0.0f, 0.0f, 0.0f};
};

struct TextureData {
    std::string name;
    int width = 0;
    int height = 0;
    std::vector<uint8_t> rgba;
};

struct MaterialData {
    std::string name = "DefaultMaterial";
    Vec4 baseColor{0.78f, 0.78f, 0.80f, 1.0f};
    float metallic = 0.0f;
    float roughness = 0.55f;
    float alpha = 1.0f;
    Vec3 emission{0.0f, 0.0f, 0.0f};
    int albedoTextureIndex = -1;
    bool transparent = false;
};

struct MeshPart {
    std::string name;
    std::string objectName;
    int materialIndex = 0;
    bool visible = true;
    bool hasColorOverride = false;
    Vec4 colorOverride{1, 1, 1, 1};
    bool isSkinned = false;

    std::vector<Vertex> vertices;
    std::vector<uint32_t> indices;       // LOD 0 (full detail)
    std::vector<uint32_t> lod1Indices;   // LOD 1 (~50% triangles)
    std::vector<uint32_t> lod2Indices;   // LOD 2 (~25% triangles)
    AABB localBounds;

    // GPU handles (managed by RenderEngine)
    uint32_t vao = 0;
    uint32_t vbo = 0;
    uint32_t eboLod0 = 0;
    uint32_t eboLod1 = 0;
    uint32_t eboLod2 = 0;
    bool gpuUploaded = false;
};

struct BoneData {
    std::string name;
    int parentIndex = -1;
    Vec3 head{0, 0, 0};
    Vec3 tail{0, 1, 0};
    Mat4 restArmMatrix = Mat4::identity();     // Bone space -> Armature space (GL Y-up)
    Mat4 invBindMatrix = Mat4::identity();     // Armature space -> Bone space
    Mat4 restLocalMatrix = Mat4::identity();   // Relative to parent bone
    Vec3 userPoseEulerDeg{0, 0, 0};            // Interactive touch limb rotation override
};

struct Keyframe {
    float frame = 0.0f;
    float value = 0.0f;
};

struct BoneChannel {
    int boneIndex = -1;
    enum class Property { LocX, LocY, LocZ, RotQuatW, RotQuatX, RotQuatY, RotQuatZ, RotEulerX, RotEulerY, RotEulerZ, ScaleX, ScaleY, ScaleZ };
    Property property = Property::RotEulerX;
    std::vector<Keyframe> keyframes;
};

struct AnimationClip {
    std::string name;
    float frameStart = 0.0f;
    float frameEnd = 60.0f;
    float fps = 24.0f;
    std::vector<BoneChannel> channels;
};

struct SkeletonData {
    std::string armatureName;
    Mat4 armatureTransform = Mat4::identity();
    std::vector<BoneData> bones;
    std::vector<AnimationClip> clips;
    std::vector<Mat4> skinMatrices; // Computed every frame for GPU skinning
};

struct ModelAsset {
    std::string name;
    std::string sourcePath;
    std::string blenderVersion;
    std::string compressionType; // "raw", "gzip", "zstd"
    std::vector<MeshPart> parts;
    std::vector<MaterialData> materials;
    std::vector<TextureData> textures;
    SkeletonData skeleton;
    AABB localBounds;
    size_t totalVertices = 0;
    size_t totalTriangles = 0;
    std::vector<std::string> warnings;
};

struct SceneModelInstance {
    int id = 0;
    std::string displayName;
    ModelAsset asset;
    Vec3 position{0, 0, 0};
    Vec3 rotationDeg{0, 0, 0};
    Vec3 scale{1, 1, 1};
    bool visible = true;

    // Animation playback state
    int activeClipIndex = 0;
    bool playingAnimation = false;
    float animationTimeSec = 0.0f;
    float animationSpeed = 1.0f;

    // GPU texture IDs corresponding to asset.textures
    std::vector<uint32_t> gpuTextures;

    Mat4 worldMatrix() const {
        Quat q = Quat::fromEulerXYZ(
            rotationDeg.x * kDegToRad,
            rotationDeg.y * kDegToRad,
            rotationDeg.z * kDegToRad
        );
        return Mat4::composeTRS(position, q, scale);
    }

    AABB worldBounds() const {
        return asset.localBounds.transformed(worldMatrix());
    }
};

struct QualitySettings {
    int preset = 1;                  // 0 = Performance, 1 = Balanced, 2 = Quality
    int textureQuality = 2;          // 0 = Low(256), 1 = Med(512), 2 = High(1024), 3 = Ultra(2048)
    int shadowQuality = 1;           // 0 = Off, 1 = Low(512), 2 = Med(1024), 3 = High(2048)
    int lightingQuality = 1;         // 0 = Simple, 1 = PBR+IBL, 2 = PBR+IBL+Rim
    int lodBias = 0;                 // 0 = Auto, 1 = High, 2 = Medium, 3 = Low
    int targetFps = 60;              // 30, 60, 90, 120
    float internalResolutionScale = 0.9f; // 0.5 .. 1.0
    bool adaptiveQuality = true;
    float cameraSensitivity = 1.0f;
    float touchSensitivity = 1.0f;
    int memoryBudgetMb = 256;
};

struct PerfTelemetry {
    float fps = 60.0f;
    float frameTimeMs = 16.6f;
    float activeResolutionScale = 1.0f;
    int activeLodLevel = 0;
    int drawnTriangles = 0;
    int culledParts = 0;
    int totalModels = 0;
    int estimatedGpuMemoryKb = 0;
    bool vulkanSupported = false;
    std::string gpuRenderer;
    std::string vulkanDeviceName;
};

} // namespace blendcraft

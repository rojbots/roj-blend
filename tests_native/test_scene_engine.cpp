#include "scene/SceneManager.h"
#include "perf/AdaptiveQuality.h"
#include <cassert>
#include <cmath>
#include <iostream>
#include <string>

using namespace blendcraft;

int main(int argc, char** argv) {
    if (argc < 2) return 1;
    std::string dir = argv[1];

    SceneManager scene;
    std::string err;

    // 1. Multi-model composition: Forest + Lion + Giraffe + Explorer + Oak Tree
    int forestId = scene.addModelFromFile(dir + "/forest_scene.blend", "Forest", 1024, err);
    assert(forestId > 0 && "Forest failed to load");
    int lionId = scene.addModelFromFile(dir + "/lion_rigged.blend", "Lion", 1024, err);
    assert(lionId > 0 && "Lion failed to load");
    int giraffeId = scene.addModelFromFile(dir + "/giraffe_rigged.blend", "Giraffe", 1024, err);
    assert(giraffeId > 0 && "Giraffe failed to load");
    int explorerId = scene.addModelFromFile(dir + "/explorer_character.blend", "Explorer", 1024, err);
    assert(explorerId > 0 && "Explorer failed to load");
    int oakId = scene.addModelFromFile(dir + "/oak_tree_rock_pack.blend", "OakPack", 1024, err);
    assert(oakId > 0 && "OakPack failed to load");
    assert(scene.models().size() == 5);

    // 2. Clothing visibility & part color override on Explorer
    auto* exp = scene.findModel(explorerId);
    assert(exp != nullptr);
    int coatIdx = -1;
    for (size_t i = 0; i < exp->asset.parts.size(); ++i) {
        if (exp->asset.parts[i].name.find("Coat") != std::string::npos) coatIdx = static_cast<int>(i);
    }
    assert(coatIdx >= 0 && "Clothing_Coat part must exist");
    scene.setPartVisible(explorerId, coatIdx, false);
    assert(!exp->asset.parts[coatIdx].visible);
    scene.setPartColorOverride(explorerId, 0, true, {0.9f, 0.2f, 0.1f, 1.0f});
    assert(exp->asset.parts[0].hasColorOverride);

    // 3. Skeletal Animation + Interactive Bone Pose Override on Lion
    auto* lion = scene.findModel(lionId);
    assert(lion != nullptr && lion->asset.skeleton.bones.size() == 7 && lion->asset.skeleton.clips.size() == 2);
    scene.setAnimationClip(lionId, 1); // Lion_Roar
    scene.setAnimationSpeed(lionId, 1.5f);
    scene.setBoneUserPose(lionId, 1, {25.0f, -15.0f, 0.0f}); // Tilt Head bone
    scene.update(0.25f);
    // Verify skin matrix is non-identity after pose + animation
    float diff = 0.0f;
    for (int i = 0; i < 16; ++i) {
        float idVal = (i % 5 == 0) ? 1.0f : 0.0f;
        diff += std::fabs(lion->asset.skeleton.skinMatrices[1].m[i] - idVal);
    }
    assert(diff > 0.05f && "Head bone skin matrix must reflect animation + pose");

    // 4. Material edit & Alpha transparency
    scene.setMaterialProperties(forestId, 1, {0.2f, 0.5f, 0.9f, 0.4f}, 0.15f, 0.1f, 0.4f);
    assert(scene.findModel(forestId)->asset.materials[1].transparent);

    // 5. Independent deletion without affecting other models
    assert(scene.removeModel(oakId));
    assert(scene.models().size() == 4);
    assert(scene.findModel(forestId) != nullptr && scene.findModel(lionId) != nullptr);

    // 6. Export JSON verification
    std::string json = scene.exportSceneJson();
    assert(json.find("\"name\":\"Lion\"") != std::string::npos);
    assert(json.find("\"name\":\"Lion_Roar\"") != std::string::npos);

    // 7. Adaptive Quality Controller stress & recovery test
    AdaptiveQualityController aq;
    QualitySettings qs;
    qs.targetFps = 60;
    qs.internalResolutionScale = 1.0f;
    qs.adaptiveQuality = true;
    aq.setSettings(qs);
    // Simulate heavy GPU load during touch interaction (35ms/frame)
    for (int i = 0; i < 30; ++i) aq.onFrame(35.0f, true);
    float stressedScale = aq.activeResolutionScale();
    assert(stressedScale < 0.92f && "Adaptive quality must reduce scale under 35ms load");
    assert(aq.activeLodLevel() >= 1 && "Adaptive quality must step up LOD under heavy load");
    // Simulate idle recovery (10ms/frame)
    for (int i = 0; i < 80; ++i) aq.onFrame(10.0f, false);
    assert(aq.activeResolutionScale() > stressedScale && "Adaptive quality must recover when idle");

    std::cout << "[PASS] Multi-model scene composition (5 .blend files -> 4 after delete)\n"
              << "[PASS] Clothing part toggle (Clothing_Coat) & per-part color override\n"
              << "[PASS] Skeletal animation (Lion_Roar @ 1.5x) + interactive bone pose (delta=" << diff << ")\n"
              << "[PASS] Material alpha transparency & JSON scene export (" << json.size() << " bytes)\n"
              << "[PASS] Adaptive Quality throttle (" << stressedScale << ") -> idle recovery (" << aq.activeResolutionScale() << ")\n"
              << "ALL SCENE, ANIMATION & ADAPTIVE QUALITY TESTS PASSED!\n";
    return 0;
}

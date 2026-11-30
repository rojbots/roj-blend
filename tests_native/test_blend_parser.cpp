#include "blend/BlendSceneLoader.h"
#include <cassert>
#include <iostream>
#include <string>
#include <vector>

using namespace blendcraft;

struct ExpectSpec {
    std::string filename;
    std::string expectedCompression;
    size_t minParts;
    size_t minMaterials;
    size_t minTextures;
    size_t minBones;
    size_t minClips;
    bool expectSkinned;
};

int main(int argc, char** argv) {
    if (argc < 2) {
        std::cerr << "Usage: test_blend_parser <samples_dir>\n";
        return 1;
    }
    std::string dir = argv[1];

    std::vector<ExpectSpec> tests = {
        {"forest_scene.blend", "zstd", 15, 5, 1, 0, 0, false},
        {"lion_rigged.blend", "zstd", 9, 3, 0, 7, 2, true},
        {"giraffe_rigged.blend", "raw", 7, 2, 1, 5, 1, true},
        {"explorer_character.blend", "zstd", 9, 5, 0, 6, 1, true},
        {"oak_tree_rock_pack.blend", "zstd", 5, 3, 0, 0, 0, false},
    };

    int passed = 0;
    for (const auto& t : tests) {
        std::string path = dir + "/" + t.filename;
        auto res = BlendSceneLoader::loadFromFile(path, 1024);
        if (!res.ok) {
            std::cerr << "[FAIL] " << t.filename << ": " << res.error << "\n";
            return 2;
        }
        const auto& a = res.asset;
        bool hasSkinned = false;
        size_t lod1Tris = 0;
        for (const auto& p : a.parts) {
            if (p.isSkinned) hasSkinned = true;
            lod1Tris += p.lod1Indices.size() / 3;
        }

        std::cout << "[PASS] " << t.filename
                  << " | Blender v" << a.blenderVersion
                  << " | comp=" << a.compressionType
                  << " | parts=" << a.parts.size()
                  << " | verts=" << a.totalVertices
                  << " | tris=" << a.totalTriangles
                  << " | lod1Tris=" << lod1Tris
                  << " | mats=" << a.materials.size()
                  << " | packedTex=" << a.textures.size()
                  << " | bones=" << a.skeleton.bones.size()
                  << " | clips=" << a.skeleton.clips.size()
                  << " | skinned=" << (hasSkinned ? "YES" : "NO")
                  << "\n";

        if (a.compressionType != t.expectedCompression) {
            std::cerr << "  Assertion failed: compression " << a.compressionType << " != " << t.expectedCompression << "\n";
            return 3;
        }
        if (a.parts.size() < t.minParts) {
            std::cerr << "  Assertion failed: parts " << a.parts.size() << " < " << t.minParts << "\n";
            return 4;
        }
        if (a.materials.size() < t.minMaterials) {
            std::cerr << "  Assertion failed: materials " << a.materials.size() << " < " << t.minMaterials << "\n";
            return 5;
        }
        if (a.textures.size() < t.minTextures) {
            std::cerr << "  Assertion failed: textures " << a.textures.size() << " < " << t.minTextures << "\n";
            return 6;
        }
        if (a.skeleton.bones.size() < t.minBones) {
            std::cerr << "  Assertion failed: bones " << a.skeleton.bones.size() << " < " << t.minBones << "\n";
            return 7;
        }
        if (a.skeleton.clips.size() < t.minClips) {
            std::cerr << "  Assertion failed: clips " << a.skeleton.clips.size() << " < " << t.minClips << "\n";
            return 8;
        }
        if (hasSkinned != t.expectSkinned) {
            std::cerr << "  Assertion failed: skinned mismatch\n";
            return 9;
        }
        passed++;
    }

    std::cout << "ALL " << passed << "/" << tests.size() << " REAL .BLEND PARSER TESTS PASSED!\n";
    return 0;
}

#pragma once

#include "../scene/SceneTypes.h"

namespace blendcraft {

class LodGenerator {
public:
    // Generates LOD 1 (~50% triangles) and LOD 2 (~25% triangles) via fast spatial vertex clustering
    static void generateLods(MeshPart& part);
};

} // namespace blendcraft

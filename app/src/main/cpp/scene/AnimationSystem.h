#pragma once

#include "SceneTypes.h"

namespace blendcraft {

class AnimationSystem {
public:
    static void updateModelAnimation(SceneModelInstance& inst, float deltaSec);
    static void computeSkinMatrices(SkeletonData& skel, const AnimationClip* clip, float currentFrame);
};

} // namespace blendcraft

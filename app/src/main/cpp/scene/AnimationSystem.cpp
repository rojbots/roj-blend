#include "AnimationSystem.h"

#include <algorithm>
#include <cmath>

namespace blendcraft {

namespace {

float sampleKeyframes(const std::vector<Keyframe>& keys, float frame) {
    if (keys.empty()) return 0.0f;
    if (frame <= keys.front().frame) return keys.front().value;
    if (frame >= keys.back().frame) return keys.back().value;
    for (size_t i = 0; i + 1 < keys.size(); ++i) {
        if (frame >= keys[i].frame && frame <= keys[i + 1].frame) {
            float span = keys[i + 1].frame - keys[i].frame;
            float t = (span > 1e-5f) ? (frame - keys[i].frame) / span : 0.0f;
            // Smoothstep easing approximation for Bezier FCurves
            float s = t * t * (3.0f - 2.0f * t);
            return keys[i].value + (keys[i + 1].value - keys[i].value) * s;
        }
    }
    return keys.back().value;
}

} // namespace

void AnimationSystem::updateModelAnimation(SceneModelInstance& inst, float deltaSec) {
    auto& skel = inst.asset.skeleton;
    if (skel.bones.empty()) return;

    const AnimationClip* activeClip = nullptr;
    float currentFrame = 0.0f;

    if (!skel.clips.empty()) {
        int idx = std::clamp(inst.activeClipIndex, 0, static_cast<int>(skel.clips.size()) - 1);
        activeClip = &skel.clips[idx];
        float durationFrames = std::max(1.0f, activeClip->frameEnd - activeClip->frameStart);
        float durationSec = durationFrames / std::max(1.0f, activeClip->fps);
        if (inst.playingAnimation) {
            inst.animationTimeSec += deltaSec * inst.animationSpeed;
            if (inst.animationTimeSec > durationSec) {
                inst.animationTimeSec = std::fmod(inst.animationTimeSec, durationSec);
            } else if (inst.animationTimeSec < 0.0f) {
                inst.animationTimeSec = 0.0f;
            }
        }
        currentFrame = activeClip->frameStart + (inst.animationTimeSec * activeClip->fps);
    }

    computeSkinMatrices(skel, activeClip, currentFrame);
}

void AnimationSystem::computeSkinMatrices(SkeletonData& skel, const AnimationClip* clip, float currentFrame) {
    const size_t n = skel.bones.size();
    if (n == 0) return;
    if (skel.skinMatrices.size() != n) skel.skinMatrices.assign(n, Mat4::identity());

    struct PoseDelta {
        Vec3 loc{0, 0, 0};
        Vec3 euler{0, 0, 0};
        Quat quat{0, 0, 0, 1};
        Vec3 scale{1, 1, 1};
        bool hasQuat = false;
    };
    std::vector<PoseDelta> deltas(n);

    if (clip) {
        for (const auto& ch : clip->channels) {
            if (ch.boneIndex < 0 || ch.boneIndex >= static_cast<int>(n)) continue;
            float val = sampleKeyframes(ch.keyframes, currentFrame);
            auto& d = deltas[ch.boneIndex];
            switch (ch.property) {
                case BoneChannel::Property::LocX: d.loc.x = val; break;
                case BoneChannel::Property::LocY: d.loc.y = val; break;
                case BoneChannel::Property::LocZ: d.loc.z = val; break;
                case BoneChannel::Property::RotEulerX: d.euler.x = val; break;
                case BoneChannel::Property::RotEulerY: d.euler.y = val; break;
                case BoneChannel::Property::RotEulerZ: d.euler.z = val; break;
                case BoneChannel::Property::RotQuatW: d.quat.w = val; d.hasQuat = true; break;
                case BoneChannel::Property::RotQuatX: d.quat.x = val; d.hasQuat = true; break;
                case BoneChannel::Property::RotQuatY: d.quat.y = val; d.hasQuat = true; break;
                case BoneChannel::Property::RotQuatZ: d.quat.z = val; d.hasQuat = true; break;
                case BoneChannel::Property::ScaleX: d.scale.x = val; break;
                case BoneChannel::Property::ScaleY: d.scale.y = val; break;
                case BoneChannel::Property::ScaleZ: d.scale.z = val; break;
            }
        }
    }

    std::vector<Mat4> globalMats(n, Mat4::identity());
    for (size_t i = 0; i < n; ++i) {
        const auto& bone = skel.bones[i];
        const auto& d = deltas[i];

        Quat animQ = d.hasQuat ? d.quat.normalized() : Quat::fromEulerXYZ(d.euler.x, d.euler.y, d.euler.z);
        Quat userQ = Quat::fromEulerXYZ(
            bone.userPoseEulerDeg.x * kDegToRad,
            bone.userPoseEulerDeg.y * kDegToRad,
            bone.userPoseEulerDeg.z * kDegToRad
        );
        Mat4 poseLocal = Mat4::composeTRS(d.loc, animQ * userQ, d.scale);
        Mat4 localMat = bone.restLocalMatrix * poseLocal;

        if (bone.parentIndex >= 0 && bone.parentIndex < static_cast<int>(i)) {
            globalMats[i] = globalMats[bone.parentIndex] * localMat;
        } else {
            globalMats[i] = localMat;
        }

        skel.skinMatrices[i] = globalMats[i] * bone.invBindMatrix;
    }
}

} // namespace blendcraft

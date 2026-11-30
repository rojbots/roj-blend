#pragma once

namespace blendcraft {

// ============================================================
// 1. PBR + GPU Skinning + Shadow Receiver Vertex Shader (GLES 3.0)
// ============================================================
static const char* kPbrVertShader = R"(#version 300 es
precision highp float;

layout(location = 0) in vec3 aPos;
layout(location = 1) in vec3 aNormal;
layout(location = 2) in vec2 aUV;
layout(location = 3) in uvec4 aBoneIndices;
layout(location = 4) in vec4 aBoneWeights;

uniform mat4 uModel;
uniform mat4 uViewProj;
uniform mat4 uLightSpaceMat;
uniform int uUseSkinning;
uniform mat4 uBones[64];

out vec3 vWorldPos;
out vec3 vWorldNormal;
out vec2 vUV;
out vec4 vLightSpacePos;

void main() {
    vec4 localPos = vec4(aPos, 1.0);
    vec3 localNorm = aNormal;

    if (uUseSkinning == 1) {
        float wSum = aBoneWeights.x + aBoneWeights.y + aBoneWeights.z + aBoneWeights.w;
        if (wSum > 0.001) {
            mat4 skinMat =
                uBones[min(aBoneIndices.x, 63u)] * aBoneWeights.x +
                uBones[min(aBoneIndices.y, 63u)] * aBoneWeights.y +
                uBones[min(aBoneIndices.z, 63u)] * aBoneWeights.z +
                uBones[min(aBoneIndices.w, 63u)] * aBoneWeights.w;
            localPos = skinMat * localPos;
            localNorm = mat3(skinMat) * localNorm;
        }
    }

    vec4 worldPos = uModel * localPos;
    vWorldPos = worldPos.xyz;
    vWorldNormal = normalize(mat3(uModel) * localNorm);
    vUV = aUV;
    vLightSpacePos = uLightSpaceMat * worldPos;
    gl_Position = uViewProj * worldPos;
}
)";

// ============================================================
// 2. Cook-Torrance GGX PBR + PCF Shadow + Selection Rim Fragment Shader
// ============================================================
static const char* kPbrFragShader = R"(#version 300 es
precision highp float;

in vec3 vWorldPos;
in vec3 vWorldNormal;
in vec2 vUV;
in vec4 vLightSpacePos;

uniform vec4 uBaseColor;
uniform float uMetallic;
uniform float uRoughness;
uniform float uAlpha;
uniform int uHasAlbedoTex;
uniform sampler2D uAlbedoTex;

uniform int uShadowsEnabled;
uniform sampler2D uShadowMap;
uniform int uLightingQuality;
uniform int uIsSelected;

uniform vec3 uCameraPos;
uniform vec3 uLightDir;
uniform vec3 uLightColor;
uniform vec3 uSkyColor;
uniform vec3 uGroundColor;

out vec4 fragColor;

const float PI = 3.14159265359;

float distributionGGX(vec3 N, vec3 H, float roughness) {
    float a = roughness * roughness;
    float a2 = a * a;
    float NdotH = max(dot(N, H), 0.0);
    float denom = (NdotH * NdotH * (a2 - 1.0) + 1.0);
    return a2 / max(PI * denom * denom, 0.0001);
}

float geometrySchlickGGX(float NdotV, float roughness) {
    float r = roughness + 1.0;
    float k = (r * r) / 8.0;
    return NdotV / max(NdotV * (1.0 - k) + k, 0.0001);
}

float geometrySmith(vec3 N, vec3 V, vec3 L, float roughness) {
    return geometrySchlickGGX(max(dot(N, V), 0.0), roughness) *
           geometrySchlickGGX(max(dot(N, L), 0.0), roughness);
}

vec3 fresnelSchlick(float cosTheta, vec3 F0) {
    return F0 + (1.0 - F0) * pow(clamp(1.0 - cosTheta, 0.0, 1.0), 5.0);
}

float computeShadow(vec4 lightSpacePos, vec3 N, vec3 L) {
    if (uShadowsEnabled == 0) return 0.0;
    vec3 proj = lightSpacePos.xyz / max(lightSpacePos.w, 0.0001);
    proj = proj * 0.5 + 0.5;
    if (proj.z > 1.0 || proj.x < 0.0 || proj.x > 1.0 || proj.y < 0.0 || proj.y > 1.0) {
        return 0.0;
    }
    float bias = max(0.0035 * (1.0 - dot(N, L)), 0.0012);
    vec2 texelSize = 1.0 / vec2(textureSize(uShadowMap, 0));
    float shadow = 0.0;
    for (int x = -1; x <= 1; ++x) {
        for (int y = -1; y <= 1; ++y) {
            float pcfDepth = texture(uShadowMap, proj.xy + vec2(x, y) * texelSize).r;
            shadow += (proj.z - bias > pcfDepth) ? 1.0 : 0.0;
        }
    }
    return (shadow / 9.0) * 0.65;
}

vec3 acesToneMap(vec3 x) {
    const float a = 2.51;
    const float b = 0.03;
    const float c = 2.43;
    const float d = 0.59;
    const float e = 0.14;
    return clamp((x * (a * x + b)) / (x * (c * x + d) + e), 0.0, 1.0);
}

void main() {
    vec3 albedo = uBaseColor.rgb;
    float alpha = uAlpha;
    if (uHasAlbedoTex == 1) {
        vec4 texSample = texture(uAlbedoTex, vUV);
        albedo *= pow(texSample.rgb, vec3(2.2));
        alpha *= texSample.a;
    }
    if (alpha < 0.02) discard;

    vec3 N = normalize(vWorldNormal);
    vec3 V = normalize(uCameraPos - vWorldPos);
    vec3 L = normalize(uLightDir);
    vec3 H = normalize(V + L);

    float NdotL = max(dot(N, L), 0.0);
    float shadow = computeShadow(vLightSpacePos, N, L);

    vec3 Lo = vec3(0.0);
    if (uLightingQuality == 0) {
        // Fast mobile diffuse + Blinn-Phong for Performance Mode
        float spec = pow(max(dot(N, H), 0.0), mix(64.0, 8.0, uRoughness)) * (1.0 - uRoughness) * 0.4;
        Lo = (albedo * NdotL + vec3(spec)) * uLightColor * (1.0 - shadow);
    } else {
        // Full Cook-Torrance GGX PBR
        vec3 F0 = mix(vec3(0.04), albedo, uMetallic);
        float D = distributionGGX(N, H, max(uRoughness, 0.05));
        float G = geometrySmith(N, V, L, max(uRoughness, 0.05));
        vec3 F = fresnelSchlick(max(dot(H, V), 0.0), F0);

        vec3 spec = (D * G * F) / max(4.0 * max(dot(N, V), 0.0) * NdotL + 0.001, 0.001);
        vec3 kD = (vec3(1.0) - F) * (1.0 - uMetallic);
        Lo = (kD * albedo / PI + spec) * uLightColor * NdotL * (1.0 - shadow);
    }

    // Hemisphere IBL Ambient
    float hemi = N.y * 0.5 + 0.5;
    vec3 ambient = mix(uGroundColor, uSkyColor, hemi) * albedo * 0.52;

    // Subtle rim lighting in high lighting mode
    vec3 rim = vec3(0.0);
    if (uLightingQuality >= 2) {
        float rimFactor = pow(1.0 - max(dot(N, V), 0.0), 3.0);
        rim = uSkyColor * rimFactor * 0.22;
    }

    // Selection highlight Fresnel outline
    if (uIsSelected == 1) {
        float selRim = pow(1.0 - max(dot(N, V), 0.0), 2.4);
        rim += vec3(1.0, 0.52, 0.12) * selRim * 0.85;
    }

    vec3 color = ambient + Lo + rim;
    color = acesToneMap(color);
    color = pow(color, vec3(1.0 / 2.2));
    fragColor = vec4(color, alpha);
}
)";

// ============================================================
// 3. Shadow Depth Vertex & Fragment Shaders
// ============================================================
static const char* kShadowVertShader = R"(#version 300 es
precision highp float;

layout(location = 0) in vec3 aPos;
layout(location = 3) in uvec4 aBoneIndices;
layout(location = 4) in vec4 aBoneWeights;

uniform mat4 uModel;
uniform mat4 uLightSpaceMat;
uniform int uUseSkinning;
uniform mat4 uBones[64];

void main() {
    vec4 localPos = vec4(aPos, 1.0);
    if (uUseSkinning == 1) {
        float wSum = aBoneWeights.x + aBoneWeights.y + aBoneWeights.z + aBoneWeights.w;
        if (wSum > 0.001) {
            mat4 skinMat =
                uBones[min(aBoneIndices.x, 63u)] * aBoneWeights.x +
                uBones[min(aBoneIndices.y, 63u)] * aBoneWeights.y +
                uBones[min(aBoneIndices.z, 63u)] * aBoneWeights.z +
                uBones[min(aBoneIndices.w, 63u)] * aBoneWeights.w;
            localPos = skinMat * localPos;
        }
    }
    gl_Position = uLightSpaceMat * uModel * localPos;
}
)";

static const char* kShadowFragShader = R"(#version 300 es
precision mediump float;
void main() {
    // Depth written automatically
}
)";

// ============================================================
// 4. Studio Ground Grid & Sky Gradient Shaders
// ============================================================
static const char* kGridVertShader = R"(#version 300 es
precision highp float;
layout(location = 0) in vec3 aPos;
uniform mat4 uViewProj;
out vec3 vPos;
void main() {
    vPos = aPos;
    gl_Position = uViewProj * vec4(aPos, 1.0);
}
)";

static const char* kGridFragShader = R"(#version 300 es
precision highp float;
in vec3 vPos;
uniform vec3 uCameraPos;
out vec4 fragColor;
void main() {
    float dist = length(vPos.xz - uCameraPos.xz);
    float fade = clamp(1.0 - dist / 28.0, 0.0, 1.0);
    vec2 grid = abs(fract(vPos.xz - 0.5) - 0.5) / max(fwidth(vPos.xz), vec2(0.001));
    float line = 1.0 - min(min(grid.x, grid.y), 1.0);
    vec3 col = vec3(0.45, 0.50, 0.58);
    if (abs(vPos.x) < 0.035) col = vec3(0.28, 0.55, 0.92);
    if (abs(vPos.z) < 0.035) col = vec3(0.92, 0.35, 0.28);
    float alpha = line * fade * 0.42;
    if (alpha < 0.01) discard;
    fragColor = vec4(col, alpha);
}
)";

// ============================================================
// 5. Fullscreen Blit Shader for Dynamic Resolution Scaling FBO
// ============================================================
static const char* kBlitVertShader = R"(#version 300 es
precision highp float;
out vec2 vUV;
void main() {
    vec2 pos[3] = vec2[](vec2(-1.0, -1.0), vec2(3.0, -1.0), vec2(-1.0, 3.0));
    vUV = (pos[gl_VertexID] + 1.0) * 0.5;
    gl_Position = vec4(pos[gl_VertexID], 0.0, 1.0);
}
)";

static const char* kBlitFragShader = R"(#version 300 es
precision mediump float;
in vec2 vUV;
uniform sampler2D uColorTex;
out vec4 fragColor;
void main() {
    fragColor = texture(uColorTex, vUV);
}
)";

} // namespace blendcraft

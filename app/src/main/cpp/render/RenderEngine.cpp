#include "RenderEngine.h"
#include "GlShaders.h"

#include <GLES3/gl3.h>
#include <algorithm>
#include <cmath>
#include <cstddef>

namespace blendcraft {

namespace {

uint32_t compileShader(GLenum type, const char* src) {
    GLuint s = glCreateShader(type);
    glShaderSource(s, 1, &src, nullptr);
    glCompileShader(s);
    GLint ok = 0;
    glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        glDeleteShader(s);
        return 0;
    }
    return s;
}

uint32_t linkProgram(const char* vSrc, const char* fSrc) {
    GLuint vs = compileShader(GL_VERTEX_SHADER, vSrc);
    GLuint fs = compileShader(GL_FRAGMENT_SHADER, fSrc);
    if (!vs || !fs) {
        if (vs) glDeleteShader(vs);
        if (fs) glDeleteShader(fs);
        return 0;
    }
    GLuint p = glCreateProgram();
    glAttachShader(p, vs);
    glAttachShader(p, fs);
    glLinkProgram(p);
    glDeleteShader(vs);
    glDeleteShader(fs);
    GLint ok = 0;
    glGetProgramiv(p, GL_LINK_STATUS, &ok);
    if (!ok) {
        glDeleteProgram(p);
        return 0;
    }
    return p;
}

} // namespace

RenderEngine::RenderEngine() {
    vulkanInfo_ = VulkanProbe::probe();
    telemetry_.vulkanSupported = vulkanInfo_.supported;
    telemetry_.vulkanDeviceName = vulkanInfo_.deviceName;
}

RenderEngine::~RenderEngine() = default;

bool RenderEngine::initializeGl() {
    pbrProg_ = linkProgram(kPbrVertShader, kPbrFragShader);
    shadowProg_ = linkProgram(kShadowVertShader, kShadowFragShader);
    gridProg_ = linkProgram(kGridVertShader, kGridFragShader);
    blitProg_ = linkProgram(kBlitVertShader, kBlitFragShader);

    if (!pbrProg_ || !shadowProg_ || !gridProg_ || !blitProg_) {
        glInitialized_ = false;
        return false;
    }

    // Studio ground quad for procedural grid
    const float gridVerts[] = {
        -30.0f, 0.0f, -30.0f,
         30.0f, 0.0f, -30.0f,
         30.0f, 0.0f,  30.0f,
        -30.0f, 0.0f, -30.0f,
         30.0f, 0.0f,  30.0f,
        -30.0f, 0.0f,  30.0f
    };
    glGenVertexArrays(1, &gridVao_);
    glGenBuffers(1, &gridVbo_);
    glBindVertexArray(gridVao_);
    glBindBuffer(GL_ARRAY_BUFFER, gridVbo_);
    glBufferData(GL_ARRAY_BUFFER, sizeof(gridVerts), gridVerts, GL_STATIC_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 3 * sizeof(float), nullptr);
    glBindVertexArray(0);

    glGenVertexArrays(1, &emptyVao_);

    const char* rendererStr = reinterpret_cast<const char*>(glGetString(GL_RENDERER));
    telemetry_.gpuRenderer = rendererStr ? rendererStr : "OpenGL ES 3.0 GPU";

    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_LEQUAL);
    glInitialized_ = true;
    hasLastFrame_ = false;
    return true;
}

void RenderEngine::resize(int width, int height) {
    viewportW_ = std::max(1, width);
    viewportH_ = std::max(1, height);
}

void RenderEngine::ensureShadowMap(int size) {
    if (size == shadowMapSize_ && shadowFbo_ != 0) return;
    if (shadowFbo_) { glDeleteFramebuffers(1, &shadowFbo_); shadowFbo_ = 0; }
    if (shadowTex_) { glDeleteTextures(1, &shadowTex_); shadowTex_ = 0; }
    shadowMapSize_ = size;
    if (size <= 0) return;

    glGenFramebuffers(1, &shadowFbo_);
    glGenTextures(1, &shadowTex_);
    glBindTexture(GL_TEXTURE_2D, shadowTex_);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_DEPTH_COMPONENT24, size, size, 0, GL_DEPTH_COMPONENT, GL_UNSIGNED_INT, nullptr);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);

    glBindFramebuffer(GL_FRAMEBUFFER, shadowFbo_);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, shadowTex_, 0);
    GLenum none = GL_NONE;
    glDrawBuffers(1, &none);
    glReadBuffer(GL_NONE);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
}

void RenderEngine::ensureOffscreenFbo(int width, int height) {
    if (width == offscreenW_ && height == offscreenH_ && offscreenFbo_ != 0) return;
    if (offscreenFbo_) { glDeleteFramebuffers(1, &offscreenFbo_); offscreenFbo_ = 0; }
    if (offscreenColorTex_) { glDeleteTextures(1, &offscreenColorTex_); offscreenColorTex_ = 0; }
    if (offscreenDepthRbo_) { glDeleteRenderbuffers(1, &offscreenDepthRbo_); offscreenDepthRbo_ = 0; }

    offscreenW_ = std::max(64, width);
    offscreenH_ = std::max(64, height);

    glGenFramebuffers(1, &offscreenFbo_);
    glBindFramebuffer(GL_FRAMEBUFFER, offscreenFbo_);

    glGenTextures(1, &offscreenColorTex_);
    glBindTexture(GL_TEXTURE_2D, offscreenColorTex_);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, offscreenW_, offscreenH_, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, offscreenColorTex_, 0);

    glGenRenderbuffers(1, &offscreenDepthRbo_);
    glBindRenderbuffer(GL_RENDERBUFFER, offscreenDepthRbo_);
    glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH_COMPONENT24, offscreenW_, offscreenH_);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, offscreenDepthRbo_);

    glBindFramebuffer(GL_FRAMEBUFFER, 0);
}

void RenderEngine::uploadModelIfNeeded(SceneModelInstance& inst) {
    // Upload packed textures once
    if (inst.gpuTextures.size() < inst.asset.textures.size()) {
        size_t start = inst.gpuTextures.size();
        inst.gpuTextures.resize(inst.asset.textures.size(), 0);
        for (size_t i = start; i < inst.asset.textures.size(); ++i) {
            const auto& t = inst.asset.textures[i];
            if (t.width <= 0 || t.height <= 0 || t.rgba.empty()) continue;
            GLuint texId = 0;
            glGenTextures(1, &texId);
            glBindTexture(GL_TEXTURE_2D, texId);
            glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, t.width, t.height, 0, GL_RGBA, GL_UNSIGNED_BYTE, t.rgba.data());
            glGenerateMipmap(GL_TEXTURE_2D);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
            inst.gpuTextures[i] = texId;
        }
    }

    // Upload mesh part VAO/VBO/EBOs once
    for (auto& p : inst.asset.parts) {
        if (p.gpuUploaded || p.vertices.empty() || p.indices.empty()) continue;
        glGenVertexArrays(1, &p.vao);
        glGenBuffers(1, &p.vbo);
        glGenBuffers(1, &p.eboLod0);
        glGenBuffers(1, &p.eboLod1);
        glGenBuffers(1, &p.eboLod2);

        glBindVertexArray(p.vao);
        glBindBuffer(GL_ARRAY_BUFFER, p.vbo);
        glBufferData(GL_ARRAY_BUFFER, p.vertices.size() * sizeof(Vertex), p.vertices.data(), GL_STATIC_DRAW);

        // loc 0: position
        glEnableVertexAttribArray(0);
        glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), reinterpret_cast<void*>(offsetof(Vertex, position)));
        // loc 1: normal
        glEnableVertexAttribArray(1);
        glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), reinterpret_cast<void*>(offsetof(Vertex, normal)));
        // loc 2: uv
        glEnableVertexAttribArray(2);
        glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, sizeof(Vertex), reinterpret_cast<void*>(offsetof(Vertex, uv)));
        // loc 3: boneIndices (uvec4)
        glEnableVertexAttribArray(3);
        glVertexAttribIPointer(3, 4, GL_UNSIGNED_SHORT, sizeof(Vertex), reinterpret_cast<void*>(offsetof(Vertex, boneIndices)));
        // loc 4: boneWeights
        glEnableVertexAttribArray(4);
        glVertexAttribPointer(4, 4, GL_FLOAT, GL_FALSE, sizeof(Vertex), reinterpret_cast<void*>(offsetof(Vertex, boneWeights)));

        glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, p.eboLod0);
        glBufferData(GL_ELEMENT_ARRAY_BUFFER, p.indices.size() * sizeof(uint32_t), p.indices.data(), GL_STATIC_DRAW);

        const auto& l1 = p.lod1Indices.empty() ? p.indices : p.lod1Indices;
        glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, p.eboLod1);
        glBufferData(GL_ELEMENT_ARRAY_BUFFER, l1.size() * sizeof(uint32_t), l1.data(), GL_STATIC_DRAW);

        const auto& l2 = p.lod2Indices.empty() ? l1 : p.lod2Indices;
        glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, p.eboLod2);
        glBufferData(GL_ELEMENT_ARRAY_BUFFER, l2.size() * sizeof(uint32_t), l2.data(), GL_STATIC_DRAW);

        glBindVertexArray(0);
        p.gpuUploaded = true;
    }
}

void RenderEngine::deleteModelGpu(SceneModelInstance& inst) {
    for (auto& p : inst.asset.parts) {
        if (!p.gpuUploaded) continue;
        if (p.vao) glDeleteVertexArrays(1, &p.vao);
        if (p.vbo) glDeleteBuffers(1, &p.vbo);
        if (p.eboLod0) glDeleteBuffers(1, &p.eboLod0);
        if (p.eboLod1) glDeleteBuffers(1, &p.eboLod1);
        if (p.eboLod2) glDeleteBuffers(1, &p.eboLod2);
        p.vao = p.vbo = p.eboLod0 = p.eboLod1 = p.eboLod2 = 0;
        p.gpuUploaded = false;
    }
    for (uint32_t tex : inst.gpuTextures) {
        if (tex) glDeleteTextures(1, &tex);
    }
    inst.gpuTextures.clear();
}

void RenderEngine::releaseGpuResources(SceneManager& scene) {
    std::lock_guard<std::mutex> lock(scene.mutex());
    for (auto& m : scene.modelsMutable()) {
        deleteModelGpu(*m);
    }
    if (pbrProg_) { glDeleteProgram(pbrProg_); pbrProg_ = 0; }
    if (shadowProg_) { glDeleteProgram(shadowProg_); shadowProg_ = 0; }
    if (gridProg_) { glDeleteProgram(gridProg_); gridProg_ = 0; }
    if (blitProg_) { glDeleteProgram(blitProg_); blitProg_ = 0; }
    if (gridVao_) { glDeleteVertexArrays(1, &gridVao_); gridVao_ = 0; }
    if (gridVbo_) { glDeleteBuffers(1, &gridVbo_); gridVbo_ = 0; }
    if (emptyVao_) { glDeleteVertexArrays(1, &emptyVao_); emptyVao_ = 0; }
    if (shadowFbo_) { glDeleteFramebuffers(1, &shadowFbo_); shadowFbo_ = 0; }
    if (shadowTex_) { glDeleteTextures(1, &shadowTex_); shadowTex_ = 0; }
    if (offscreenFbo_) { glDeleteFramebuffers(1, &offscreenFbo_); offscreenFbo_ = 0; }
    if (offscreenColorTex_) { glDeleteTextures(1, &offscreenColorTex_); offscreenColorTex_ = 0; }
    if (offscreenDepthRbo_) { glDeleteRenderbuffers(1, &offscreenDepthRbo_); offscreenDepthRbo_ = 0; }
    glInitialized_ = false;
}

void RenderEngine::drawMeshPart(const MeshPart& part, int lodLevel) {
    if (!part.gpuUploaded || !part.vao) return;
    glBindVertexArray(part.vao);
    uint32_t ebo = part.eboLod0;
    size_t count = part.indices.size();
    if (lodLevel == 1 && !part.lod1Indices.empty()) {
        ebo = part.eboLod1;
        count = part.lod1Indices.size();
    } else if (lodLevel >= 2 && !part.lod2Indices.empty()) {
        ebo = part.eboLod2;
        count = part.lod2Indices.size();
    }
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, ebo);
    glDrawElements(GL_TRIANGLES, static_cast<GLsizei>(count), GL_UNSIGNED_INT, nullptr);
    glBindVertexArray(0);
}

void RenderEngine::renderFrame(SceneManager& scene) {
    if (!glInitialized_) return;

    // Delta time calculation
    auto now = std::chrono::steady_clock::now();
    float dtSec = 1.0f / 60.0f;
    if (hasLastFrame_) {
        dtSec = std::chrono::duration<float>(now - lastFrameTime_).count();
        dtSec = std::clamp(dtSec, 0.001f, 0.15f);
    }
    lastFrameTime_ = now;
    hasLastFrame_ = true;

    scene.update(dtSec);
    bool interacting = scene.camera().isInteracting;
    adaptive_.onFrame(dtSec * 1000.0f, interacting);

    const auto& qs = adaptive_.settings();
    float resScale = adaptive_.activeResolutionScale();
    int lodLevel = adaptive_.activeLodLevel();
    bool doShadows = adaptive_.shadowsEnabledThisFrame();

    int shadowRes = 0;
    if (doShadows) {
        shadowRes = (qs.shadowQuality == 1) ? 512 : (qs.shadowQuality == 2 ? 1024 : 2048);
    }
    ensureShadowMap(shadowRes);

    // Lighting preset parameters
    Vec3 lightDir = Vec3(0.55f, 0.85f, 0.45f).normalized();
    Vec3 lightColor{1.35f, 1.30f, 1.22f};
    Vec3 skyColor{0.55f, 0.72f, 0.95f};
    Vec3 groundColor{0.24f, 0.22f, 0.20f};
    Vec3 bgCol{0.10f, 0.12f, 0.16f};
    if (lightingPreset_ == 1) { // Studio Bright
        lightDir = Vec3(0.35f, 0.90f, 0.55f).normalized();
        lightColor = {1.45f, 1.45f, 1.45f};
        skyColor = {0.72f, 0.76f, 0.82f};
        groundColor = {0.32f, 0.34f, 0.38f};
        bgCol = {0.15f, 0.17f, 0.21f};
    } else if (lightingPreset_ == 2) { // Warm Sunset
        lightDir = Vec3(0.85f, 0.35f, 0.30f).normalized();
        lightColor = {1.55f, 0.92f, 0.55f};
        skyColor = {0.72f, 0.46f, 0.48f};
        groundColor = {0.22f, 0.16f, 0.18f};
        bgCol = {0.14f, 0.10f, 0.14f};
    }

    std::lock_guard<std::mutex> lock(scene.mutex());
    auto& models = scene.modelsMutable();
    int selectedId = scene.selectedModelId();

    // Upload any new models & estimate GPU memory
    int estGpuKb = 0;
    for (auto& m : models) {
        uploadModelIfNeeded(*m);
        for (const auto& p : m->asset.parts) {
            estGpuKb += static_cast<int>((p.vertices.size() * sizeof(Vertex) + p.indices.size() * 8) / 1024);
        }
        for (const auto& t : m->asset.textures) {
            estGpuKb += static_cast<int>(t.rgba.size() / 1024);
        }
    }

    // Build light space matrix centered on camera target
    Vec3 camTarget = scene.camera().target;
    float shadowExtent = std::clamp(scene.camera().distance * 1.4f, 6.0f, 26.0f);
    Mat4 lightView = Mat4::lookAt(camTarget + lightDir * shadowExtent, camTarget, {0, 1, 0});
    Mat4 lightProj = Mat4::ortho(-shadowExtent, shadowExtent, -shadowExtent, shadowExtent, 0.5f, shadowExtent * 3.5f);
    Mat4 lightSpace = lightProj * lightView;

    // ------------------------------------------------------------
    // Pass 1: Shadow Depth Pass
    // ------------------------------------------------------------
    if (doShadows && shadowFbo_ != 0) {
        glBindFramebuffer(GL_FRAMEBUFFER, shadowFbo_);
        glViewport(0, 0, shadowMapSize_, shadowMapSize_);
        glClear(GL_DEPTH_BUFFER_BIT);
        glEnable(GL_DEPTH_TEST);
        glUseProgram(shadowProg_);

        GLint locModel = glGetUniformLocation(shadowProg_, "uModel");
        GLint locLight = glGetUniformLocation(shadowProg_, "uLightSpaceMat");
        GLint locUseSkin = glGetUniformLocation(shadowProg_, "uUseSkinning");
        GLint locBones = glGetUniformLocation(shadowProg_, "uBones");
        glUniformMatrix4fv(locLight, 1, GL_FALSE, lightSpace.m);

        for (const auto& m : models) {
            if (!m->visible) continue;
            Mat4 wm = m->worldMatrix();
            glUniformMatrix4fv(locModel, 1, GL_FALSE, wm.m);
            bool hasBones = !m->asset.skeleton.skinMatrices.empty();
            if (hasBones) {
                int bc = std::min<int>(64, static_cast<int>(m->asset.skeleton.skinMatrices.size()));
                glUniformMatrix4fv(locBones, bc, GL_FALSE, m->asset.skeleton.skinMatrices[0].m);
            }
            for (const auto& p : m->asset.parts) {
                if (!p.visible) continue;
                glUniform1i(locUseSkin, (hasBones && p.isSkinned) ? 1 : 0);
                drawMeshPart(p, std::min(lodLevel + 1, 2));
            }
        }
    }

    // ------------------------------------------------------------
    // Pass 2: Main PBR Scene Pass (Offscreen Dynamic Resolution FBO)
    // ------------------------------------------------------------
    bool useOffscreen = (resScale < 0.99f);
    int renderW = useOffscreen ? static_cast<int>(viewportW_ * resScale) : viewportW_;
    int renderH = useOffscreen ? static_cast<int>(viewportH_ * resScale) : viewportH_;
    if (useOffscreen) {
        ensureOffscreenFbo(renderW, renderH);
        glBindFramebuffer(GL_FRAMEBUFFER, offscreenFbo_);
    } else {
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
    }

    glViewport(0, 0, renderW, renderH);
    glClearColor(bgCol.x, bgCol.y, bgCol.z, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

    float aspect = static_cast<float>(viewportW_) / static_cast<float>(std::max(1, viewportH_));
    Mat4 view = scene.camera().viewMatrix();
    Mat4 proj = scene.camera().projectionMatrix(aspect);
    Mat4 vp = proj * view;
    Vec3 eyePos = scene.camera().eyePosition();
    Frustum frustum = Frustum::fromViewProj(vp);

    // Draw PBR meshes (Opaque first, then Transparent)
    glUseProgram(pbrProg_);
    glUniformMatrix4fv(glGetUniformLocation(pbrProg_, "uViewProj"), 1, GL_FALSE, vp.m);
    glUniformMatrix4fv(glGetUniformLocation(pbrProg_, "uLightSpaceMat"), 1, GL_FALSE, lightSpace.m);
    glUniform3f(glGetUniformLocation(pbrProg_, "uCameraPos"), eyePos.x, eyePos.y, eyePos.z);
    glUniform3f(glGetUniformLocation(pbrProg_, "uLightDir"), lightDir.x, lightDir.y, lightDir.z);
    glUniform3f(glGetUniformLocation(pbrProg_, "uLightColor"), lightColor.x, lightColor.y, lightColor.z);
    glUniform3f(glGetUniformLocation(pbrProg_, "uSkyColor"), skyColor.x, skyColor.y, skyColor.z);
    glUniform3f(glGetUniformLocation(pbrProg_, "uGroundColor"), groundColor.x, groundColor.y, groundColor.z);
    glUniform1i(glGetUniformLocation(pbrProg_, "uLightingQuality"), qs.lightingQuality);
    glUniform1i(glGetUniformLocation(pbrProg_, "uShadowsEnabled"), (doShadows && shadowTex_ != 0) ? 1 : 0);

    if (doShadows && shadowTex_ != 0) {
        glActiveTexture(GL_TEXTURE1);
        glBindTexture(GL_TEXTURE_2D, shadowTex_);
        glUniform1i(glGetUniformLocation(pbrProg_, "uShadowMap"), 1);
    }

    GLint locModel = glGetUniformLocation(pbrProg_, "uModel");
    GLint locBaseColor = glGetUniformLocation(pbrProg_, "uBaseColor");
    GLint locMetallic = glGetUniformLocation(pbrProg_, "uMetallic");
    GLint locRoughness = glGetUniformLocation(pbrProg_, "uRoughness");
    GLint locAlpha = glGetUniformLocation(pbrProg_, "uAlpha");
    GLint locHasTex = glGetUniformLocation(pbrProg_, "uHasAlbedoTex");
    GLint locTex = glGetUniformLocation(pbrProg_, "uAlbedoTex");
    GLint locSelected = glGetUniformLocation(pbrProg_, "uIsSelected");
    GLint locUseSkin = glGetUniformLocation(pbrProg_, "uUseSkinning");
    GLint locBones = glGetUniformLocation(pbrProg_, "uBones");

    int drawnTris = 0;
    int culledParts = 0;

    for (int pass = 0; pass < 2; ++pass) {
        bool transparentPass = (pass == 1);
        if (transparentPass) {
            glEnable(GL_BLEND);
            glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
            glDepthMask(GL_FALSE);
        } else {
            glDisable(GL_BLEND);
            glDepthMask(GL_TRUE);
        }

        for (const auto& m : models) {
            if (!m->visible) continue;
            Mat4 wm = m->worldMatrix();
            glUniformMatrix4fv(locModel, 1, GL_FALSE, wm.m);
            glUniform1i(locSelected, (m->id == selectedId) ? 1 : 0);

            bool hasBones = !m->asset.skeleton.skinMatrices.empty();
            if (hasBones) {
                int bc = std::min<int>(64, static_cast<int>(m->asset.skeleton.skinMatrices.size()));
                glUniformMatrix4fv(locBones, bc, GL_FALSE, m->asset.skeleton.skinMatrices[0].m);
            }

            for (const auto& p : m->asset.parts) {
                if (!p.visible) continue;
                const MaterialData& mat = (p.materialIndex >= 0 && p.materialIndex < static_cast<int>(m->asset.materials.size()))
                                        ? m->asset.materials[p.materialIndex]
                                        : m->asset.materials[0];
                bool isTrans = mat.transparent || (p.hasColorOverride && p.colorOverride.w < 0.99f);
                if (isTrans != transparentPass) continue;

                // Frustum culling per MeshPart bounding sphere
                AABB wb = p.localBounds.transformed(wm);
                if (!frustum.intersectsSphere(wb.center(), wb.radius() * 1.15f)) {
                    culledParts++;
                    continue;
                }

                Vec4 col = p.hasColorOverride ? p.colorOverride : mat.baseColor;
                float alpha = p.hasColorOverride ? p.colorOverride.w : mat.alpha;
                glUniform4f(locBaseColor, col.x, col.y, col.z, alpha);
                glUniform1f(locMetallic, mat.metallic);
                glUniform1f(locRoughness, mat.roughness);
                glUniform1f(locAlpha, alpha);
                glUniform1i(locUseSkin, (hasBones && p.isSkinned) ? 1 : 0);

                bool useTex = (!p.hasColorOverride && mat.albedoTextureIndex >= 0 &&
                               mat.albedoTextureIndex < static_cast<int>(m->gpuTextures.size()) &&
                               m->gpuTextures[mat.albedoTextureIndex] != 0);
                glUniform1i(locHasTex, useTex ? 1 : 0);
                if (useTex) {
                    glActiveTexture(GL_TEXTURE0);
                    glBindTexture(GL_TEXTURE_2D, m->gpuTextures[mat.albedoTextureIndex]);
                    glUniform1i(locTex, 0);
                }

                drawMeshPart(p, lodLevel);
                size_t idxCount = (lodLevel == 0) ? p.indices.size()
                                : (lodLevel == 1 ? p.lod1Indices.size() : p.lod2Indices.size());
                drawnTris += static_cast<int>(idxCount / 3);
            }
        }
    }

    // Draw subtle ground grid
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glDepthMask(GL_FALSE);
    glUseProgram(gridProg_);
    glUniformMatrix4fv(glGetUniformLocation(gridProg_, "uViewProj"), 1, GL_FALSE, vp.m);
    glUniform3f(glGetUniformLocation(gridProg_, "uCameraPos"), eyePos.x, eyePos.y, eyePos.z);
    glBindVertexArray(gridVao_);
    glDrawArrays(GL_TRIANGLES, 0, 6);
    glBindVertexArray(0);
    glDepthMask(GL_TRUE);
    glDisable(GL_BLEND);

    // ------------------------------------------------------------
    // Pass 3: Blit Dynamic Resolution FBO to Screen
    // ------------------------------------------------------------
    if (useOffscreen) {
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
        glViewport(0, 0, viewportW_, viewportH_);
        glDisable(GL_DEPTH_TEST);
        glUseProgram(blitProg_);
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, offscreenColorTex_);
        glUniform1i(glGetUniformLocation(blitProg_, "uColorTex"), 0);
        glBindVertexArray(emptyVao_);
        glDrawArrays(GL_TRIANGLES, 0, 3);
        glBindVertexArray(0);
        glEnable(GL_DEPTH_TEST);
    }

    // Update live telemetry
    telemetry_.fps = adaptive_.smoothedFps();
    telemetry_.frameTimeMs = adaptive_.smoothedFrameMs();
    telemetry_.activeResolutionScale = resScale;
    telemetry_.activeLodLevel = lodLevel;
    telemetry_.drawnTriangles = drawnTris;
    telemetry_.culledParts = culledParts;
    telemetry_.totalModels = static_cast<int>(models.size());
    telemetry_.estimatedGpuMemoryKb = estGpuKb;
}

} // namespace blendcraft

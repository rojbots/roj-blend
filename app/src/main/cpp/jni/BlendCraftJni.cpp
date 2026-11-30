#include <jni.h>
#include <memory>
#include <sstream>
#include <string>

#include "../render/RenderEngine.h"
#include "../scene/SceneManager.h"

using namespace blendcraft;

namespace {

struct EngineContext {
    SceneManager scene;
    RenderEngine renderer;
    std::string lastError;
};

EngineContext* fromHandle(jlong handle) {
    return reinterpret_cast<EngineContext*>(handle);
}

std::string jstrToStd(JNIEnv* env, jstring s) {
    if (!s) return "";
    const char* c = env->GetStringUTFChars(s, nullptr);
    std::string out(c ? c : "");
    if (c) env->ReleaseStringUTFChars(s, c);
    return out;
}

} // namespace

extern "C" {

JNIEXPORT jlong JNICALL
Java_app_blendcraft_studio_nativebridge_NativeEngine_nativeCreate(JNIEnv*, jobject) {
    return reinterpret_cast<jlong>(new EngineContext());
}

JNIEXPORT void JNICALL
Java_app_blendcraft_studio_nativebridge_NativeEngine_nativeDestroy(JNIEnv*, jobject, jlong handle) {
    auto* ctx = fromHandle(handle);
    delete ctx;
}

JNIEXPORT jboolean JNICALL
Java_app_blendcraft_studio_nativebridge_NativeEngine_nativeInitGl(JNIEnv*, jobject, jlong handle) {
    auto* ctx = fromHandle(handle);
    return ctx ? (ctx->renderer.initializeGl() ? JNI_TRUE : JNI_FALSE) : JNI_FALSE;
}

JNIEXPORT void JNICALL
Java_app_blendcraft_studio_nativebridge_NativeEngine_nativeResize(JNIEnv*, jobject, jlong handle, jint w, jint h) {
    if (auto* ctx = fromHandle(handle)) ctx->renderer.resize(w, h);
}

JNIEXPORT void JNICALL
Java_app_blendcraft_studio_nativebridge_NativeEngine_nativeRenderFrame(JNIEnv*, jobject, jlong handle) {
    if (auto* ctx = fromHandle(handle)) ctx->renderer.renderFrame(ctx->scene);
}

JNIEXPORT void JNICALL
Java_app_blendcraft_studio_nativebridge_NativeEngine_nativeReleaseGl(JNIEnv*, jobject, jlong handle) {
    if (auto* ctx = fromHandle(handle)) ctx->renderer.releaseGpuResources(ctx->scene);
}

JNIEXPORT jint JNICALL
Java_app_blendcraft_studio_nativebridge_NativeEngine_nativeAddModelFromFile(
        JNIEnv* env, jobject, jlong handle, jstring filePath, jstring displayName, jint maxTexSize) {
    auto* ctx = fromHandle(handle);
    if (!ctx) return -1;
    std::string err;
    int id = ctx->scene.addModelFromFile(jstrToStd(env, filePath), jstrToStd(env, displayName), maxTexSize, err);
    if (id < 0) ctx->lastError = err;
    return id;
}

JNIEXPORT jstring JNICALL
Java_app_blendcraft_studio_nativebridge_NativeEngine_nativeGetLastError(JNIEnv* env, jobject, jlong handle) {
    auto* ctx = fromHandle(handle);
    return env->NewStringUTF(ctx ? ctx->lastError.c_str() : "Invalid engine handle");
}

JNIEXPORT jboolean JNICALL
Java_app_blendcraft_studio_nativebridge_NativeEngine_nativeRemoveModel(JNIEnv*, jobject, jlong handle, jint modelId) {
    auto* ctx = fromHandle(handle);
    return (ctx && ctx->scene.removeModel(modelId)) ? JNI_TRUE : JNI_FALSE;
}

JNIEXPORT void JNICALL
Java_app_blendcraft_studio_nativebridge_NativeEngine_nativeClearScene(JNIEnv*, jobject, jlong handle) {
    if (auto* ctx = fromHandle(handle)) ctx->scene.clearScene();
}

JNIEXPORT void JNICALL
Java_app_blendcraft_studio_nativebridge_NativeEngine_nativeSetSelectedModel(JNIEnv*, jobject, jlong handle, jint modelId) {
    if (auto* ctx = fromHandle(handle)) ctx->scene.setSelectedModelId(modelId);
}

JNIEXPORT void JNICALL
Java_app_blendcraft_studio_nativebridge_NativeEngine_nativeSetInteracting(JNIEnv*, jobject, jlong handle, jboolean interacting) {
    if (auto* ctx = fromHandle(handle)) ctx->scene.camera().isInteracting = (interacting == JNI_TRUE);
}

JNIEXPORT void JNICALL
Java_app_blendcraft_studio_nativebridge_NativeEngine_nativeOrbitCamera(JNIEnv*, jobject, jlong handle, jfloat dx, jfloat dy, jfloat sens) {
    if (auto* ctx = fromHandle(handle)) ctx->scene.orbitCamera(dx, dy, sens);
}

JNIEXPORT void JNICALL
Java_app_blendcraft_studio_nativebridge_NativeEngine_nativePanCamera(JNIEnv*, jobject, jlong handle, jfloat dx, jfloat dy, jfloat sens) {
    if (auto* ctx = fromHandle(handle)) ctx->scene.panCamera(dx, dy, sens);
}

JNIEXPORT void JNICALL
Java_app_blendcraft_studio_nativebridge_NativeEngine_nativeZoomCamera(JNIEnv*, jobject, jlong handle, jfloat scaleFactor, jfloat sens) {
    if (auto* ctx = fromHandle(handle)) ctx->scene.zoomCamera(scaleFactor, sens);
}

JNIEXPORT void JNICALL
Java_app_blendcraft_studio_nativebridge_NativeEngine_nativeResetCamera(JNIEnv*, jobject, jlong handle) {
    if (auto* ctx = fromHandle(handle)) ctx->scene.resetCamera();
}

JNIEXPORT void JNICALL
Java_app_blendcraft_studio_nativebridge_NativeEngine_nativeFocusModel(JNIEnv*, jobject, jlong handle, jint modelId) {
    if (auto* ctx = fromHandle(handle)) ctx->scene.focusOnModel(modelId);
}

JNIEXPORT jint JNICALL
Java_app_blendcraft_studio_nativebridge_NativeEngine_nativePickModel(JNIEnv*, jobject, jlong handle, jfloat nx, jfloat ny, jfloat aspect) {
    auto* ctx = fromHandle(handle);
    return ctx ? ctx->scene.pickModelAt(nx, ny, aspect) : -1;
}

JNIEXPORT void JNICALL
Java_app_blendcraft_studio_nativebridge_NativeEngine_nativeDragSelectedModel(
        JNIEnv*, jobject, jlong handle, jfloat dx, jfloat dy, jfloat aspect, jboolean vertical) {
    if (auto* ctx = fromHandle(handle)) ctx->scene.dragSelectedModelOnPlane(dx, dy, aspect, vertical == JNI_TRUE);
}

JNIEXPORT void JNICALL
Java_app_blendcraft_studio_nativebridge_NativeEngine_nativeSetModelTransform(
        JNIEnv*, jobject, jlong handle, jint modelId,
        jfloat px, jfloat py, jfloat pz,
        jfloat rx, jfloat ry, jfloat rz,
        jfloat sx, jfloat sy, jfloat sz) {
    if (auto* ctx = fromHandle(handle)) {
        ctx->scene.setModelTransform(modelId, {px, py, pz}, {rx, ry, rz}, {sx, sy, sz});
    }
}

JNIEXPORT void JNICALL
Java_app_blendcraft_studio_nativebridge_NativeEngine_nativeSetModelVisible(JNIEnv*, jobject, jlong handle, jint modelId, jboolean visible) {
    if (auto* ctx = fromHandle(handle)) ctx->scene.setModelVisible(modelId, visible == JNI_TRUE);
}

JNIEXPORT void JNICALL
Java_app_blendcraft_studio_nativebridge_NativeEngine_nativeSetPartVisible(JNIEnv*, jobject, jlong handle, jint modelId, jint partIdx, jboolean visible) {
    if (auto* ctx = fromHandle(handle)) ctx->scene.setPartVisible(modelId, partIdx, visible == JNI_TRUE);
}

JNIEXPORT void JNICALL
Java_app_blendcraft_studio_nativebridge_NativeEngine_nativeSetPartColorOverride(
        JNIEnv*, jobject, jlong handle, jint modelId, jint partIdx, jboolean enabled, jfloat r, jfloat g, jfloat b, jfloat a) {
    if (auto* ctx = fromHandle(handle)) ctx->scene.setPartColorOverride(modelId, partIdx, enabled == JNI_TRUE, {r, g, b, a});
}

JNIEXPORT void JNICALL
Java_app_blendcraft_studio_nativebridge_NativeEngine_nativeSetMaterialProps(
        JNIEnv*, jobject, jlong handle, jint modelId, jint matIdx, jfloat r, jfloat g, jfloat b, jfloat rough, jfloat metal, jfloat alpha) {
    if (auto* ctx = fromHandle(handle)) ctx->scene.setMaterialProperties(modelId, matIdx, {r, g, b, alpha}, rough, metal, alpha);
}

JNIEXPORT void JNICALL
Java_app_blendcraft_studio_nativebridge_NativeEngine_nativeApplyMaterialPreset(
        JNIEnv*, jobject, jlong handle, jint modelId, jint matIdx, jint presetId) {
    if (auto* ctx = fromHandle(handle)) ctx->scene.applyMaterialPreset(modelId, matIdx, presetId);
}

JNIEXPORT void JNICALL
Java_app_blendcraft_studio_nativebridge_NativeEngine_nativeSetAnimPlaying(JNIEnv*, jobject, jlong handle, jint modelId, jboolean playing) {
    if (auto* ctx = fromHandle(handle)) ctx->scene.setAnimationPlaying(modelId, playing == JNI_TRUE);
}

JNIEXPORT void JNICALL
Java_app_blendcraft_studio_nativebridge_NativeEngine_nativeRestartAnim(JNIEnv*, jobject, jlong handle, jint modelId) {
    if (auto* ctx = fromHandle(handle)) ctx->scene.restartAnimation(modelId);
}

JNIEXPORT void JNICALL
Java_app_blendcraft_studio_nativebridge_NativeEngine_nativeSetAnimSpeed(JNIEnv*, jobject, jlong handle, jint modelId, jfloat speed) {
    if (auto* ctx = fromHandle(handle)) ctx->scene.setAnimationSpeed(modelId, speed);
}

JNIEXPORT void JNICALL
Java_app_blendcraft_studio_nativebridge_NativeEngine_nativeSetAnimClip(JNIEnv*, jobject, jlong handle, jint modelId, jint clipIdx) {
    if (auto* ctx = fromHandle(handle)) ctx->scene.setAnimationClip(modelId, clipIdx);
}

JNIEXPORT void JNICALL
Java_app_blendcraft_studio_nativebridge_NativeEngine_nativeSetBonePose(
        JNIEnv*, jobject, jlong handle, jint modelId, jint boneIdx, jfloat rx, jfloat ry, jfloat rz) {
    if (auto* ctx = fromHandle(handle)) ctx->scene.setBoneUserPose(modelId, boneIdx, {rx, ry, rz});
}

JNIEXPORT void JNICALL
Java_app_blendcraft_studio_nativebridge_NativeEngine_nativeResetBonePoses(JNIEnv*, jobject, jlong handle, jint modelId) {
    if (auto* ctx = fromHandle(handle)) ctx->scene.resetAllBonePoses(modelId);
}

JNIEXPORT void JNICALL
Java_app_blendcraft_studio_nativebridge_NativeEngine_nativeSetLightingPreset(JNIEnv*, jobject, jlong handle, jint preset) {
    if (auto* ctx = fromHandle(handle)) ctx->renderer.setLightingPreset(preset);
}

JNIEXPORT void JNICALL
Java_app_blendcraft_studio_nativebridge_NativeEngine_nativeUpdateQualitySettings(
        JNIEnv*, jobject, jlong handle,
        jint preset, jint texQ, jint shadowQ, jint lightQ, jint lodBias,
        jint targetFps, jfloat resScale, jboolean adaptive, jfloat camSens, jfloat touchSens, jint memMb) {
    if (auto* ctx = fromHandle(handle)) {
        QualitySettings s;
        s.preset = preset;
        s.textureQuality = texQ;
        s.shadowQuality = shadowQ;
        s.lightingQuality = lightQ;
        s.lodBias = lodBias;
        s.targetFps = targetFps;
        s.internalResolutionScale = resScale;
        s.adaptiveQuality = (adaptive == JNI_TRUE);
        s.cameraSensitivity = camSens;
        s.touchSensitivity = touchSens;
        s.memoryBudgetMb = memMb;
        ctx->renderer.adaptiveQuality().setSettings(s);
    }
}

JNIEXPORT jstring JNICALL
Java_app_blendcraft_studio_nativebridge_NativeEngine_nativeExportSceneJson(JNIEnv* env, jobject, jlong handle) {
    auto* ctx = fromHandle(handle);
    if (!ctx) return env->NewStringUTF("{\"selectedId\":-1,\"models\":[]}");
    std::lock_guard<std::mutex> lock(ctx->scene.mutex());
    std::string js = ctx->scene.exportSceneJson();
    return env->NewStringUTF(js.c_str());
}

JNIEXPORT jstring JNICALL
Java_app_blendcraft_studio_nativebridge_NativeEngine_nativeGetTelemetryJson(JNIEnv* env, jobject, jlong handle) {
    auto* ctx = fromHandle(handle);
    if (!ctx) return env->NewStringUTF("{}");
    auto t = ctx->renderer.telemetry();
    std::ostringstream ss;
    ss << "{\"fps\":" << t.fps
       << ",\"frameMs\":" << t.frameTimeMs
       << ",\"resScale\":" << t.activeResolutionScale
       << ",\"lod\":" << t.activeLodLevel
       << ",\"tris\":" << t.drawnTriangles
       << ",\"culled\":" << t.culledParts
       << ",\"models\":" << t.totalModels
       << ",\"gpuKb\":" << t.estimatedGpuMemoryKb
       << ",\"vulkan\":" << (t.vulkanSupported ? "true" : "false")
       << ",\"gpu\":\"" << t.gpuRenderer << "\""
       << ",\"vkDevice\":\"" << t.vulkanDeviceName << "\"}";
    std::string out = ss.str();
    return env->NewStringUTF(out.c_str());
}

} // extern "C"

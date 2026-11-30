package app.blendcraft.studio.nativebridge

import app.blendcraft.studio.model.*
import org.json.JSONObject

class NativeEngine {

    companion object {
        init {
            System.loadLibrary("blendcraft")
        }
    }

    @Volatile
    private var handle: Long = nativeCreate()

    val isAlive: Boolean get() = handle != 0L

    fun destroy() {
        val h = handle
        handle = 0L
        if (h != 0L) nativeDestroy(h)
    }

    fun initGl(): Boolean = if (handle != 0L) nativeInitGl(handle) else false
    fun resize(w: Int, h: Int) { if (handle != 0L) nativeResize(handle, w, h) }
    fun renderFrame() { if (handle != 0L) nativeRenderFrame(handle) }
    fun releaseGl() { if (handle != 0L) nativeReleaseGl(handle) }

    fun addModelFromFile(filePath: String, displayName: String, maxTexSize: Int): Result<Int> {
        if (handle == 0L) return Result.failure(IllegalStateException("Engine destroyed"))
        val id = nativeAddModelFromFile(handle, filePath, displayName, maxTexSize)
        return if (id >= 0) Result.success(id)
        else Result.failure(RuntimeException(nativeGetLastError(handle)))
    }

    fun removeModel(modelId: Int): Boolean = handle != 0L && nativeRemoveModel(handle, modelId)
    fun clearScene() { if (handle != 0L) nativeClearScene(handle) }
    fun setSelectedModel(modelId: Int) { if (handle != 0L) nativeSetSelectedModel(handle, modelId) }
    fun setInteracting(interacting: Boolean) { if (handle != 0L) nativeSetInteracting(handle, interacting) }

    fun orbitCamera(dx: Float, dy: Float, sens: Float) { if (handle != 0L) nativeOrbitCamera(handle, dx, dy, sens) }
    fun panCamera(dx: Float, dy: Float, sens: Float) { if (handle != 0L) nativePanCamera(handle, dx, dy, sens) }
    fun zoomCamera(scaleFactor: Float, sens: Float) { if (handle != 0L) nativeZoomCamera(handle, scaleFactor, sens) }
    fun resetCamera() { if (handle != 0L) nativeResetCamera(handle) }
    fun focusModel(modelId: Int) { if (handle != 0L) nativeFocusModel(handle, modelId) }

    fun pickModel(normX: Float, normY: Float, aspect: Float): Int =
        if (handle != 0L) nativePickModel(handle, normX, normY, aspect) else -1

    fun dragSelectedModel(dx: Float, dy: Float, aspect: Float, vertical: Boolean) {
        if (handle != 0L) nativeDragSelectedModel(handle, dx, dy, aspect, vertical)
    }

    fun setModelTransform(
        modelId: Int,
        px: Float, py: Float, pz: Float,
        rx: Float, ry: Float, rz: Float,
        sx: Float, sy: Float, sz: Float
    ) {
        if (handle != 0L) nativeSetModelTransform(handle, modelId, px, py, pz, rx, ry, rz, sx, sy, sz)
    }

    fun setModelVisible(modelId: Int, visible: Boolean) {
        if (handle != 0L) nativeSetModelVisible(handle, modelId, visible)
    }

    fun setPartVisible(modelId: Int, partIdx: Int, visible: Boolean) {
        if (handle != 0L) nativeSetPartVisible(handle, modelId, partIdx, visible)
    }

    fun setPartColorOverride(modelId: Int, partIdx: Int, enabled: Boolean, r: Float, g: Float, b: Float, a: Float = 1f) {
        if (handle != 0L) nativeSetPartColorOverride(handle, modelId, partIdx, enabled, r, g, b, a)
    }

    fun setMaterialProps(modelId: Int, matIdx: Int, r: Float, g: Float, b: Float, rough: Float, metal: Float, alpha: Float) {
        if (handle != 0L) nativeSetMaterialProps(handle, modelId, matIdx, r, g, b, rough, metal, alpha)
    }

    fun applyMaterialPreset(modelId: Int, matIdx: Int, presetId: Int) {
        if (handle != 0L) nativeApplyMaterialPreset(handle, modelId, matIdx, presetId)
    }

    fun setAnimPlaying(modelId: Int, playing: Boolean) {
        if (handle != 0L) nativeSetAnimPlaying(handle, modelId, playing)
    }

    fun restartAnim(modelId: Int) {
        if (handle != 0L) nativeRestartAnim(handle, modelId)
    }

    fun setAnimSpeed(modelId: Int, speed: Float) {
        if (handle != 0L) nativeSetAnimSpeed(handle, modelId, speed)
    }

    fun setAnimClip(modelId: Int, clipIdx: Int) {
        if (handle != 0L) nativeSetAnimClip(handle, modelId, clipIdx)
    }

    fun setBonePose(modelId: Int, boneIdx: Int, rx: Float, ry: Float, rz: Float) {
        if (handle != 0L) nativeSetBonePose(handle, modelId, boneIdx, rx, ry, rz)
    }

    fun resetBonePoses(modelId: Int) {
        if (handle != 0L) nativeResetBonePoses(handle, modelId)
    }

    fun setLightingPreset(preset: Int) {
        if (handle != 0L) nativeSetLightingPreset(handle, preset)
    }

    fun updateQualitySettings(s: QualitySettingsState) {
        if (handle != 0L) {
            nativeUpdateQualitySettings(
                handle, s.preset, s.textureQuality, s.shadowQuality, s.lightingQuality,
                s.lodBias, s.targetFps, s.internalResolutionScale, s.adaptiveQuality,
                s.cameraSensitivity, s.touchSensitivity, s.memoryBudgetMb
            )
        }
    }

    fun getSceneSnapshot(): SceneSnapshot {
        if (handle == 0L) return SceneSnapshot()
        return try {
            val root = JSONObject(nativeExportSceneJson(handle))
            val selectedId = root.optInt("selectedId", -1)
            val arr = root.optJSONArray("models")
            val models = mutableListOf<SceneModelInfo>()
            if (arr != null) {
                for (i in 0 until arr.length()) {
                    val o = arr.getJSONObject(i)
                    val posArr = o.getJSONArray("pos")
                    val rotArr = o.getJSONArray("rot")
                    val sclArr = o.getJSONArray("scale")

                    val parts = mutableListOf<PartInfo>()
                    val pArr = o.getJSONArray("parts")
                    for (p in 0 until pArr.length()) {
                        val po = pArr.getJSONObject(p)
                        val cArr = po.getJSONArray("color")
                        parts.add(
                            PartInfo(
                                index = po.getInt("idx"),
                                name = po.getString("name"),
                                visible = po.getBoolean("visible"),
                                materialIndex = po.getInt("matIdx"),
                                hasColorOverride = po.getBoolean("override"),
                                colorRgb = floatArrayOf(
                                    cArr.getDouble(0).toFloat(),
                                    cArr.getDouble(1).toFloat(),
                                    cArr.getDouble(2).toFloat()
                                )
                            )
                        )
                    }

                    val mats = mutableListOf<MaterialInfo>()
                    val mArr = o.getJSONArray("materials")
                    for (m in 0 until mArr.length()) {
                        val mo = mArr.getJSONObject(m)
                        val cArr = mo.getJSONArray("color")
                        mats.add(
                            MaterialInfo(
                                index = mo.getInt("idx"),
                                name = mo.getString("name"),
                                colorRgb = floatArrayOf(
                                    cArr.getDouble(0).toFloat(),
                                    cArr.getDouble(1).toFloat(),
                                    cArr.getDouble(2).toFloat()
                                ),
                                roughness = mo.getDouble("roughness").toFloat(),
                                metallic = mo.getDouble("metallic").toFloat(),
                                alpha = mo.getDouble("alpha").toFloat()
                            )
                        )
                    }

                    val bones = mutableListOf<BoneInfo>()
                    val bArr = o.getJSONArray("bones")
                    for (b in 0 until bArr.length()) {
                        val bo = bArr.getJSONObject(b)
                        val bp = bo.getJSONArray("pose")
                        bones.add(
                            BoneInfo(
                                index = bo.getInt("idx"),
                                name = bo.getString("name"),
                                poseEulerDeg = floatArrayOf(
                                    bp.getDouble(0).toFloat(),
                                    bp.getDouble(1).toFloat(),
                                    bp.getDouble(2).toFloat()
                                )
                            )
                        )
                    }

                    val clips = mutableListOf<ClipInfo>()
                    val cArr = o.getJSONArray("clips")
                    for (c in 0 until cArr.length()) {
                        val co = cArr.getJSONObject(c)
                        clips.add(
                            ClipInfo(
                                index = co.getInt("idx"),
                                name = co.getString("name"),
                                frames = co.getDouble("frames").toFloat()
                            )
                        )
                    }

                    models.add(
                        SceneModelInfo(
                            id = o.getInt("id"),
                            name = o.getString("name"),
                            blenderVersion = o.optString("blenderVersion", ""),
                            compression = o.optString("compression", "raw"),
                            visible = o.getBoolean("visible"),
                            verts = o.getInt("verts"),
                            tris = o.getInt("tris"),
                            pos = floatArrayOf(posArr.getDouble(0).toFloat(), posArr.getDouble(1).toFloat(), posArr.getDouble(2).toFloat()),
                            rot = floatArrayOf(rotArr.getDouble(0).toFloat(), rotArr.getDouble(1).toFloat(), rotArr.getDouble(2).toFloat()),
                            scale = floatArrayOf(sclArr.getDouble(0).toFloat(), sclArr.getDouble(1).toFloat(), sclArr.getDouble(2).toFloat()),
                            playing = o.getBoolean("playing"),
                            speed = o.getDouble("speed").toFloat(),
                            activeClip = o.getInt("activeClip"),
                            parts = parts,
                            materials = mats,
                            bones = bones,
                            clips = clips
                        )
                    )
                }
            }
            SceneSnapshot(selectedId, models)
        } catch (_: Exception) {
            SceneSnapshot()
        }
    }

    fun getTelemetry(): PerfTelemetryState {
        if (handle == 0L) return PerfTelemetryState()
        return try {
            val o = JSONObject(nativeGetTelemetryJson(handle))
            PerfTelemetryState(
                fps = o.optDouble("fps", 60.0).toFloat(),
                frameMs = o.optDouble("frameMs", 16.6).toFloat(),
                resScale = o.optDouble("resScale", 1.0).toFloat(),
                lod = o.optInt("lod", 0),
                tris = o.optInt("tris", 0),
                culled = o.optInt("culled", 0),
                models = o.optInt("models", 0),
                gpuKb = o.optInt("gpuKb", 0),
                vulkanSupported = o.optBoolean("vulkan", false),
                gpuName = o.optString("gpu", ""),
                vulkanDevice = o.optString("vkDevice", "")
            )
        } catch (_: Exception) {
            PerfTelemetryState()
        }
    }

    private external fun nativeCreate(): Long
    private external fun nativeDestroy(handle: Long)
    private external fun nativeInitGl(handle: Long): Boolean
    private external fun nativeResize(handle: Long, w: Int, h: Int)
    private external fun nativeRenderFrame(handle: Long)
    private external fun nativeReleaseGl(handle: Long)
    private external fun nativeAddModelFromFile(handle: Long, filePath: String, displayName: String, maxTexSize: Int): Int
    private external fun nativeGetLastError(handle: Long): String
    private external fun nativeRemoveModel(handle: Long, modelId: Int): Boolean
    private external fun nativeClearScene(handle: Long)
    private external fun nativeSetSelectedModel(handle: Long, modelId: Int)
    private external fun nativeSetInteracting(handle: Long, interacting: Boolean)
    private external fun nativeOrbitCamera(handle: Long, dx: Float, dy: Float, sens: Float)
    private external fun nativePanCamera(handle: Long, dx: Float, dy: Float, sens: Float)
    private external fun nativeZoomCamera(handle: Long, scaleFactor: Float, sens: Float)
    private external fun nativeResetCamera(handle: Long)
    private external fun nativeFocusModel(handle: Long, modelId: Int)
    private external fun nativePickModel(handle: Long, nx: Float, ny: Float, aspect: Float): Int
    private external fun nativeDragSelectedModel(handle: Long, dx: Float, dy: Float, aspect: Float, vertical: Boolean)
    private external fun nativeSetModelTransform(handle: Long, modelId: Int, px: Float, py: Float, pz: Float, rx: Float, ry: Float, rz: Float, sx: Float, sy: Float, sz: Float)
    private external fun nativeSetModelVisible(handle: Long, modelId: Int, visible: Boolean)
    private external fun nativeSetPartVisible(handle: Long, modelId: Int, partIdx: Int, visible: Boolean)
    private external fun nativeSetPartColorOverride(handle: Long, modelId: Int, partIdx: Int, enabled: Boolean, r: Float, g: Float, b: Float, a: Float)
    private external fun nativeSetMaterialProps(handle: Long, modelId: Int, matIdx: Int, r: Float, g: Float, b: Float, rough: Float, metal: Float, alpha: Float)
    private external fun nativeApplyMaterialPreset(handle: Long, modelId: Int, matIdx: Int, presetId: Int)
    private external fun nativeSetAnimPlaying(handle: Long, modelId: Int, playing: Boolean)
    private external fun nativeRestartAnim(handle: Long, modelId: Int)
    private external fun nativeSetAnimSpeed(handle: Long, modelId: Int, speed: Float)
    private external fun nativeSetAnimClip(handle: Long, modelId: Int, clipIdx: Int)
    private external fun nativeSetBonePose(handle: Long, modelId: Int, boneIdx: Int, rx: Float, ry: Float, rz: Float)
    private external fun nativeResetBonePoses(handle: Long, modelId: Int)
    private external fun nativeSetLightingPreset(handle: Long, preset: Int)
    private external fun nativeUpdateQualitySettings(
        handle: Long, preset: Int, texQ: Int, shadowQ: Int, lightQ: Int, lodBias: Int,
        targetFps: Int, resScale: Float, adaptive: Boolean, camSens: Float, touchSens: Float, memMb: Int
    )
    private external fun nativeExportSceneJson(handle: Long): String
    private external fun nativeGetTelemetryJson(handle: Long): String
}

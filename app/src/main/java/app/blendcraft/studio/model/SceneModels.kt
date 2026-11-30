package app.blendcraft.studio.model

enum class TransformToolMode {
    ORBIT,
    MOVE_XZ,
    MOVE_Y
}

enum class QualityPreset(val id: Int, val labelAr: String, val labelEn: String) {
    PERFORMANCE(0, "وضع الأداء", "Performance"),
    BALANCED(1, "الوضع المتوازن", "Balanced"),
    QUALITY(2, "وضع الجودة", "Quality")
}

data class PartInfo(
    val index: Int,
    val name: String,
    val visible: Boolean,
    val materialIndex: Int,
    val hasColorOverride: Boolean,
    val colorRgb: FloatArray
)

data class MaterialInfo(
    val index: Int,
    val name: String,
    val colorRgb: FloatArray,
    val roughness: Float,
    val metallic: Float,
    val alpha: Float
)

data class BoneInfo(
    val index: Int,
    val name: String,
    val poseEulerDeg: FloatArray
)

data class ClipInfo(
    val index: Int,
    val name: String,
    val frames: Float
)

data class SceneModelInfo(
    val id: Int,
    val name: String,
    val blenderVersion: String,
    val compression: String,
    val visible: Boolean,
    val verts: Int,
    val tris: Int,
    val pos: FloatArray,
    val rot: FloatArray,
    val scale: FloatArray,
    val playing: Boolean,
    val speed: Float,
    val activeClip: Int,
    val parts: List<PartInfo>,
    val materials: List<MaterialInfo>,
    val bones: List<BoneInfo>,
    val clips: List<ClipInfo>
) {
    val hasRig: Boolean get() = bones.isNotEmpty()
    val hasAnimations: Boolean get() = clips.isNotEmpty()
}

data class SceneSnapshot(
    val selectedId: Int = -1,
    val models: List<SceneModelInfo> = emptyList()
) {
    val selectedModel: SceneModelInfo?
        get() = models.firstOrNull { it.id == selectedId }
}

data class PerfTelemetryState(
    val fps: Float = 60f,
    val frameMs: Float = 16.6f,
    val resScale: Float = 1f,
    val lod: Int = 0,
    val tris: Int = 0,
    val culled: Int = 0,
    val models: Int = 0,
    val gpuKb: Int = 0,
    val vulkanSupported: Boolean = false,
    val gpuName: String = "",
    val vulkanDevice: String = ""
)

data class QualitySettingsState(
    val preset: Int = 1,
    val textureQuality: Int = 2,
    val shadowQuality: Int = 1,
    val lightingQuality: Int = 1,
    val lodBias: Int = 0,
    val targetFps: Int = 60,
    val internalResolutionScale: Float = 0.90f,
    val adaptiveQuality: Boolean = true,
    val cameraSensitivity: Float = 1.0f,
    val touchSensitivity: Float = 1.0f,
    val memoryBudgetMb: Int = 256,
    val darkTheme: Boolean = true,
    val showPerfHud: Boolean = true
) {
    fun maxTexturePx(): Int = when (textureQuality) {
        0 -> 256
        1 -> 512
        2 -> 1024
        else -> 2048
    }
}

data class SampleBlendAsset(
    val assetFileName: String,
    val titleAr: String,
    val subtitleAr: String,
    val badge: String
)

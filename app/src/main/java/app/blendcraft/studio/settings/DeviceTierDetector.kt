package app.blendcraft.studio.settings

import android.app.ActivityManager
import android.content.Context
import app.blendcraft.studio.model.QualitySettingsState

object DeviceTierDetector {

    enum class DeviceTier { LOW, MID_RANGE, HIGH }

    fun detectTier(context: Context): DeviceTier {
        val am = context.getSystemService(Context.ACTIVITY_SERVICE) as? ActivityManager
        val memInfo = ActivityManager.MemoryInfo()
        am?.getMemoryInfo(memInfo)
        val totalRamGb = memInfo.totalMem / (1024.0 * 1024.0 * 1024.0)
        val cores = Runtime.getRuntime().availableProcessors()

        return when {
            totalRamGb >= 7.5 && cores >= 8 -> DeviceTier.HIGH
            totalRamGb >= 3.8 && cores >= 6 -> DeviceTier.MID_RANGE
            else -> DeviceTier.LOW
        }
    }

    fun defaultSettingsForDevice(context: Context): QualitySettingsState {
        return when (detectTier(context)) {
            DeviceTier.LOW -> QualitySettingsState(
                preset = 0,
                textureQuality = 1,
                shadowQuality = 0,
                lightingQuality = 0,
                lodBias = 0,
                targetFps = 30,
                internalResolutionScale = 0.75f,
                adaptiveQuality = true,
                memoryBudgetMb = 160
            )
            DeviceTier.MID_RANGE -> QualitySettingsState(
                preset = 1,
                textureQuality = 2,
                shadowQuality = 1,
                lightingQuality = 1,
                lodBias = 0,
                targetFps = 60,
                internalResolutionScale = 0.88f,
                adaptiveQuality = true,
                memoryBudgetMb = 256
            )
            DeviceTier.HIGH -> QualitySettingsState(
                preset = 2,
                textureQuality = 3,
                shadowQuality = 2,
                lightingQuality = 2,
                lodBias = 0,
                targetFps = 60,
                internalResolutionScale = 1.0f,
                adaptiveQuality = true,
                memoryBudgetMb = 512
            )
        }
    }

    fun presetTemplate(preset: Int, current: QualitySettingsState): QualitySettingsState {
        return when (preset) {
            0 -> current.copy(
                preset = 0, textureQuality = 1, shadowQuality = 0, lightingQuality = 0,
                lodBias = 2, targetFps = 60, internalResolutionScale = 0.72f, adaptiveQuality = true
            )
            2 -> current.copy(
                preset = 2, textureQuality = 3, shadowQuality = 3, lightingQuality = 2,
                lodBias = 1, targetFps = 60, internalResolutionScale = 1.0f, adaptiveQuality = true
            )
            else -> current.copy(
                preset = 1, textureQuality = 2, shadowQuality = 2, lightingQuality = 1,
                lodBias = 0, targetFps = 60, internalResolutionScale = 0.90f, adaptiveQuality = true
            )
        }
    }
}

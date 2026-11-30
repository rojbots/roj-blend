package app.blendcraft.studio.settings

import android.content.Context
import app.blendcraft.studio.model.QualitySettingsState

class SettingsRepository(private val context: Context) {

    private val prefs = context.getSharedPreferences("blendcraft_settings", Context.MODE_PRIVATE)

    fun load(): QualitySettingsState {
        if (!prefs.getBoolean("initialized", false)) {
            val defaults = DeviceTierDetector.defaultSettingsForDevice(context)
            save(defaults)
            prefs.edit().putBoolean("initialized", true).apply()
            return defaults
        }
        return QualitySettingsState(
            preset = prefs.getInt("preset", 1),
            textureQuality = prefs.getInt("textureQuality", 2),
            shadowQuality = prefs.getInt("shadowQuality", 1),
            lightingQuality = prefs.getInt("lightingQuality", 1),
            lodBias = prefs.getInt("lodBias", 0),
            targetFps = prefs.getInt("targetFps", 60),
            internalResolutionScale = prefs.getFloat("internalResolutionScale", 0.90f),
            adaptiveQuality = prefs.getBoolean("adaptiveQuality", true),
            cameraSensitivity = prefs.getFloat("cameraSensitivity", 1.0f),
            touchSensitivity = prefs.getFloat("touchSensitivity", 1.0f),
            memoryBudgetMb = prefs.getInt("memoryBudgetMb", 256),
            darkTheme = prefs.getBoolean("darkTheme", true),
            showPerfHud = prefs.getBoolean("showPerfHud", true)
        )
    }

    fun save(s: QualitySettingsState) {
        prefs.edit()
            .putInt("preset", s.preset)
            .putInt("textureQuality", s.textureQuality)
            .putInt("shadowQuality", s.shadowQuality)
            .putInt("lightingQuality", s.lightingQuality)
            .putInt("lodBias", s.lodBias)
            .putInt("targetFps", s.targetFps)
            .putFloat("internalResolutionScale", s.internalResolutionScale)
            .putBoolean("adaptiveQuality", s.adaptiveQuality)
            .putFloat("cameraSensitivity", s.cameraSensitivity)
            .putFloat("touchSensitivity", s.touchSensitivity)
            .putInt("memoryBudgetMb", s.memoryBudgetMb)
            .putBoolean("darkTheme", s.darkTheme)
            .putBoolean("showPerfHud", s.showPerfHud)
            .apply()
    }
}

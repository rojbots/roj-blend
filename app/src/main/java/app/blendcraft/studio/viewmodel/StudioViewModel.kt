package app.blendcraft.studio.viewmodel

import android.app.Application
import android.net.Uri
import android.provider.OpenableColumns
import androidx.lifecycle.AndroidViewModel
import androidx.lifecycle.viewModelScope
import app.blendcraft.studio.model.*
import app.blendcraft.studio.nativebridge.NativeEngine
import app.blendcraft.studio.settings.DeviceTierDetector
import app.blendcraft.studio.settings.SettingsRepository
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.delay
import kotlinx.coroutines.flow.MutableStateFlow
import kotlinx.coroutines.flow.StateFlow
import kotlinx.coroutines.flow.asStateFlow
import kotlinx.coroutines.isActive
import kotlinx.coroutines.launch
import kotlinx.coroutines.withContext
import java.io.File

class StudioViewModel(application: Application) : AndroidViewModel(application) {

    val engine = NativeEngine()
    private val settingsRepo = SettingsRepository(application)

    val builtInSamples = listOf(
        SampleBlendAsset("forest_scene.blend", "مشهد الغابة ثلاثي الأبعاد", "أرضية وأشجار وصخور ومجرى ماء شفاف (Zstd .blend)", "مشهد"),
        SampleBlendAsset("lion_rigged.blend", "أسد بهيكل عظمي وحركات", "7 عظام + حركتا المشي والزئير (Armature .blend)", "متحرك"),
        SampleBlendAsset("giraffe_rigged.blend", "زرافة بهيكل عظمي وحركة", "5 عظام + خامة مدمجة + حركة الرعي (Raw .blend)", "متحرك"),
        SampleBlendAsset("explorer_character.blend", "شخصية مستكشف بملابس قابلة للإخفاء", "معطف وقبعة مستقلان + 6 عظام + تلويح باليد", "ملابس + عظام"),
        SampleBlendAsset("oak_tree_rock_pack.blend", "شجرة بلوط وصخرة إضافية", "عناصر جاهزة للدمج داخل مشهد الغابة", "عناصر")
    )

    private val _settings = MutableStateFlow(settingsRepo.load())
    val settings: StateFlow<QualitySettingsState> = _settings.asStateFlow()

    private val _scene = MutableStateFlow(SceneSnapshot())
    val scene: StateFlow<SceneSnapshot> = _scene.asStateFlow()

    private val _telemetry = MutableStateFlow(PerfTelemetryState())
    val telemetry: StateFlow<PerfTelemetryState> = _telemetry.asStateFlow()

    private val _toolMode = MutableStateFlow(TransformToolMode.ORBIT)
    val toolMode: StateFlow<TransformToolMode> = _toolMode.asStateFlow()

    private val _lightingPreset = MutableStateFlow(0)
    val lightingPreset: StateFlow<Int> = _lightingPreset.asStateFlow()

    private val _isLoading = MutableStateFlow(false)
    val isLoading: StateFlow<Boolean> = _isLoading.asStateFlow()

    private val _loadingMessage = MutableStateFlow("")
    val loadingMessage: StateFlow<String> = _loadingMessage.asStateFlow()

    private val _errorMessage = MutableStateFlow<String?>(null)
    val errorMessage: StateFlow<String?> = _errorMessage.asStateFlow()

    val deviceTierLabel: String = when (DeviceTierDetector.detectTier(application)) {
        DeviceTierDetector.DeviceTier.HIGH -> "فئة عليا (High-End)"
        DeviceTierDetector.DeviceTier.MID_RANGE -> "فئة متوسطة (Mid-Range)"
        DeviceTierDetector.DeviceTier.LOW -> "فئة اقتصادية (Entry)"
    }

    init {
        engine.updateQualitySettings(_settings.value)
        viewModelScope.launch {
            while (isActive) {
                delay(500L)
                if (engine.isAlive) {
                    _telemetry.value = engine.getTelemetry()
                }
            }
        }
    }

    fun clearError() { _errorMessage.value = null }

    fun refreshSceneState() {
        _scene.value = engine.getSceneSnapshot()
    }

    fun setToolMode(mode: TransformToolMode) {
        _toolMode.value = mode
    }

    fun setLightingPreset(preset: Int) {
        _lightingPreset.value = preset
        engine.setLightingPreset(preset)
    }

    fun updateSettings(newSettings: QualitySettingsState) {
        _settings.value = newSettings
        settingsRepo.save(newSettings)
        engine.updateQualitySettings(newSettings)
    }

    fun applyQualityPreset(presetId: Int) {
        updateSettings(DeviceTierDetector.presetTemplate(presetId, _settings.value))
    }

    fun clearDiskCache() {
        viewModelScope.launch(Dispatchers.IO) {
            val dir = File(getApplication<Application>().cacheDir, "blend_cache")
            if (dir.exists()) dir.deleteRecursively()
        }
    }

    fun openSampleScene(sample: SampleBlendAsset, clearExisting: Boolean, onOpened: () -> Unit = {}) {
        viewModelScope.launch {
            _isLoading.value = true
            _loadingMessage.value = "جاري قراءة ملف Blender: ${sample.titleAr}..."
            val result = withContext(Dispatchers.IO) {
                if (clearExisting) engine.clearScene()
                val cached = copyAssetToCache(sample.assetFileName)
                engine.addModelFromFile(cached.absolutePath, sample.titleAr, _settings.value.maxTexturePx())
            }
            _isLoading.value = false
            result.onSuccess {
                refreshSceneState()
                onOpened()
            }.onFailure { err ->
                _errorMessage.value = "تعذّر فتح ${sample.assetFileName}: ${err.message}"
            }
        }
    }

    fun openCompositeForestDemo(onOpened: () -> Unit) {
        viewModelScope.launch {
            _isLoading.value = true
            _loadingMessage.value = "جاري تجهيز مشهد الغابة + الأسد + الزرافة..."
            val errMsg = withContext(Dispatchers.IO) {
                engine.clearScene()
                val maxTex = _settings.value.maxTexturePx()
                val items = listOf(
                    "forest_scene.blend" to "الغابة",
                    "lion_rigged.blend" to "الأسد",
                    "giraffe_rigged.blend" to "الزرافة"
                )
                for ((file, title) in items) {
                    val f = copyAssetToCache(file)
                    val res = engine.addModelFromFile(f.absolutePath, title, maxTex)
                    if (res.isFailure) return@withContext res.exceptionOrNull()?.message
                }
                null
            }
            _isLoading.value = false
            if (errMsg != null) {
                _errorMessage.value = "خطأ أثناء تحميل المشهد المركّب: $errMsg"
            } else {
                engine.resetCamera()
                refreshSceneState()
                onOpened()
            }
        }
    }

    fun importBlendUri(uri: Uri, clearExisting: Boolean, onOpened: () -> Unit = {}) {
        viewModelScope.launch {
            _isLoading.value = true
            _loadingMessage.value = "جاري استيراد ملف .blend من الهاتف..."
            val result = withContext(Dispatchers.IO) {
                try {
                    val app = getApplication<Application>()
                    val displayName = resolveFileName(uri) ?: "Imported.blend"
                    val cacheDir = File(app.cacheDir, "blend_cache").apply { mkdirs() }
                    val safeName = displayName.replace(Regex("[^a-zA-Z0-9._-]"), "_")
                    val outFile = File(cacheDir, "${System.currentTimeMillis()}_$safeName")
                    app.contentResolver.openInputStream(uri)?.use { input ->
                        outFile.outputStream().use { output -> input.copyTo(output) }
                    } ?: return@withContext Result.failure<Int>(IllegalStateException("تعذّر قراءة الملف المحدد"))
                    if (clearExisting) engine.clearScene()
                    engine.addModelFromFile(outFile.absolutePath, displayName.removeSuffix(".blend"), _settings.value.maxTexturePx())
                } catch (e: Exception) {
                    Result.failure(e)
                }
            }
            _isLoading.value = false
            result.onSuccess {
                refreshSceneState()
                onOpened()
            }.onFailure { err ->
                _errorMessage.value = "فشل استيراد ملف Blender: ${err.message}"
            }
        }
    }

    fun selectModel(id: Int) {
        engine.setSelectedModel(id)
        refreshSceneState()
    }

    fun removeModel(id: Int) {
        engine.removeModel(id)
        refreshSceneState()
    }

    fun toggleModelVisibility(id: Int, visible: Boolean) {
        engine.setModelVisible(id, visible)
        refreshSceneState()
    }

    fun focusModel(id: Int) {
        engine.focusModel(id)
    }

    fun resetCamera() {
        engine.resetCamera()
    }

    fun updateModelTransform(
        modelId: Int,
        pos: FloatArray,
        rot: FloatArray,
        scale: FloatArray
    ) {
        engine.setModelTransform(
            modelId,
            pos[0], pos[1], pos[2],
            rot[0], rot[1], rot[2],
            scale[0], scale[1], scale[2]
        )
        refreshSceneState()
    }

    fun togglePartVisibility(modelId: Int, partIdx: Int, visible: Boolean) {
        engine.setPartVisible(modelId, partIdx, visible)
        refreshSceneState()
    }

    fun setPartColorOverride(modelId: Int, partIdx: Int, enabled: Boolean, r: Float, g: Float, b: Float) {
        engine.setPartColorOverride(modelId, partIdx, enabled, r, g, b, 1f)
        refreshSceneState()
    }

    fun updateMaterial(modelId: Int, matIdx: Int, r: Float, g: Float, b: Float, rough: Float, metal: Float, alpha: Float) {
        engine.setMaterialProps(modelId, matIdx, r, g, b, rough, metal, alpha)
        refreshSceneState()
    }

    fun applyMaterialPreset(modelId: Int, matIdx: Int, presetId: Int) {
        engine.applyMaterialPreset(modelId, matIdx, presetId)
        refreshSceneState()
    }

    fun setAnimPlaying(modelId: Int, playing: Boolean) {
        engine.setAnimPlaying(modelId, playing)
        refreshSceneState()
    }

    fun restartAnim(modelId: Int) {
        engine.restartAnim(modelId)
        refreshSceneState()
    }

    fun setAnimSpeed(modelId: Int, speed: Float) {
        engine.setAnimSpeed(modelId, speed)
        refreshSceneState()
    }

    fun selectAnimClip(modelId: Int, clipIdx: Int) {
        engine.setAnimClip(modelId, clipIdx)
        refreshSceneState()
    }

    fun setBonePose(modelId: Int, boneIdx: Int, rx: Float, ry: Float, rz: Float) {
        engine.setBonePose(modelId, boneIdx, rx, ry, rz)
        refreshSceneState()
    }

    fun resetBonePoses(modelId: Int) {
        engine.resetBonePoses(modelId)
        refreshSceneState()
    }

    private fun copyAssetToCache(assetFileName: String): File {
        val app = getApplication<Application>()
        val cacheDir = File(app.cacheDir, "blend_cache").apply { mkdirs() }
        val target = File(cacheDir, assetFileName)
        if (!target.exists() || target.length() == 0L) {
            app.assets.open("samples/$assetFileName").use { input ->
                target.outputStream().use { output -> input.copyTo(output) }
            }
        }
        return target
    }

    private fun resolveFileName(uri: Uri): String? {
        val cr = getApplication<Application>().contentResolver
        cr.query(uri, arrayOf(OpenableColumns.DISPLAY_NAME), null, null, null)?.use { c ->
            if (c.moveToFirst()) return c.getString(0)
        }
        return uri.lastPathSegment
    }

    override fun onCleared() {
        engine.destroy()
        super.onCleared()
    }
}

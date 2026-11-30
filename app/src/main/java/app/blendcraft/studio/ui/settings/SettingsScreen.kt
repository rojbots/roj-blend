package app.blendcraft.studio.ui.settings

import androidx.compose.foundation.layout.*
import androidx.compose.foundation.lazy.LazyColumn
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.material.icons.Icons
import androidx.compose.material.icons.filled.ArrowBack
import androidx.compose.material.icons.filled.DeleteSweep
import androidx.compose.material3.*
import androidx.compose.runtime.Composable
import androidx.compose.runtime.collectAsState
import androidx.compose.runtime.getValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.unit.dp
import app.blendcraft.studio.model.QualityPreset
import app.blendcraft.studio.viewmodel.StudioViewModel
import kotlin.math.roundToInt

@OptIn(ExperimentalMaterial3Api::class)
@Composable
fun SettingsScreen(
    vm: StudioViewModel,
    onBack: () -> Unit
) {
    val s by vm.settings.collectAsState()
    val tel by vm.telemetry.collectAsState()

    Scaffold(
        topBar = {
            TopAppBar(
                title = { Text("إعدادات الأداء والجودة", fontWeight = FontWeight.Bold) },
                navigationIcon = {
                    IconButton(onClick = onBack) {
                        Icon(Icons.Default.ArrowBack, contentDescription = "رجوع")
                    }
                }
            )
        }
    ) { padding ->
        LazyColumn(
            modifier = Modifier.fillMaxSize().padding(padding),
            contentPadding = PaddingValues(16.dp),
            verticalArrangement = Arrangement.spacedBy(14.dp)
        ) {
            // Preset Selector
            item {
                SectionCard("أوضاع الجودة الجاهزة") {
                    Row(horizontalArrangement = Arrangement.spacedBy(8.dp), modifier = Modifier.fillMaxWidth()) {
                        QualityPreset.entries.forEach { preset ->
                            FilterChip(
                                selected = s.preset == preset.id,
                                onClick = { vm.applyQualityPreset(preset.id) },
                                label = { Text(preset.labelAr, style = MaterialTheme.typography.labelSmall) },
                                modifier = Modifier.weight(1f)
                            )
                        }
                    }
                }
            }

            // Adaptive Quality & Resolution
            item {
                SectionCard("الجودة التكيفية والدقة الداخلية") {
                    SwitchRow(
                        title = "الجودة التكيفية الذكية",
                        subtitle = "توازن تلقائي بين السلاسة والجودة أثناء تحريك الكاميرا والسكون",
                        checked = s.adaptiveQuality,
                        onCheckedChange = { vm.updateSettings(s.copy(adaptiveQuality = it)) }
                    )
                    Text("الدقة الداخلية: ${(s.internalResolutionScale * 100).roundToInt()}%", style = MaterialTheme.typography.labelMedium)
                    Slider(
                        value = s.internalResolutionScale,
                        valueRange = 0.50f..1.0f,
                        onValueChange = { vm.updateSettings(s.copy(internalResolutionScale = it)) }
                    )
                    Text("معدل الإطارات المستهدف: ${s.targetFps} FPS", style = MaterialTheme.typography.labelMedium)
                    Row(horizontalArrangement = Arrangement.spacedBy(8.dp)) {
                        listOf(30, 60, 90, 120).forEach { fps ->
                            FilterChip(
                                selected = s.targetFps == fps,
                                onClick = { vm.updateSettings(s.copy(targetFps = fps)) },
                                label = { Text("$fps") }
                            )
                        }
                    }
                }
            }

            // Graphics Quality Controls
            item {
                SectionCard("الرسوميات والإضاءة والظلال") {
                    OptionRow(
                        label = "جودة الخامات",
                        options = listOf("256", "512", "1K", "2K"),
                        selected = s.textureQuality,
                        onSelect = { vm.updateSettings(s.copy(textureQuality = it)) }
                    )
                    OptionRow(
                        label = "جودة الظلال (PCF)",
                        options = listOf("إيقاف", "منخفض", "متوسط", "عالي"),
                        selected = s.shadowQuality,
                        onSelect = { vm.updateSettings(s.copy(shadowQuality = it)) }
                    )
                    OptionRow(
                        label = "جودة الإضاءة (PBR)",
                        options = listOf("بسيط", "PBR", "PBR+Rim"),
                        selected = s.lightingQuality,
                        onSelect = { vm.updateSettings(s.copy(lightingQuality = it)) }
                    )
                    OptionRow(
                        label = "مستوى التفاصيل (LOD)",
                        options = listOf("تلقائي", "عالي", "متوسط", "منخفض"),
                        selected = s.lodBias,
                        onSelect = { vm.updateSettings(s.copy(lodBias = it)) }
                    )
                }
            }

            // Touch & Camera Sensitivity
            item {
                SectionCard("التحكم باللمس والكاميرا") {
                    Text("حساسية الكاميرا: ${"%.2f".format(s.cameraSensitivity)}x", style = MaterialTheme.typography.labelMedium)
                    Slider(
                        value = s.cameraSensitivity,
                        valueRange = 0.4f..2.2f,
                        onValueChange = { vm.updateSettings(s.copy(cameraSensitivity = it)) }
                    )
                    Text("حساسية إيماءات اللمس: ${"%.2f".format(s.touchSensitivity)}x", style = MaterialTheme.typography.labelMedium)
                    Slider(
                        value = s.touchSensitivity,
                        valueRange = 0.5f..2.0f,
                        onValueChange = { vm.updateSettings(s.copy(touchSensitivity = it)) }
                    )
                }
            }

            // Memory & Appearance
            item {
                SectionCard("الذاكرة والمظهر") {
                    Text("ميزانية ذاكرة الموارد: ${s.memoryBudgetMb} MB", style = MaterialTheme.typography.labelMedium)
                    Slider(
                        value = s.memoryBudgetMb.toFloat(),
                        valueRange = 128f..512f,
                        onValueChange = { vm.updateSettings(s.copy(memoryBudgetMb = it.roundToInt())) }
                    )
                    SwitchRow(
                        title = "الوضع الداكن",
                        subtitle = "تبديل بين المظهر الداكن والفاتح",
                        checked = s.darkTheme,
                        onCheckedChange = { vm.updateSettings(s.copy(darkTheme = it)) }
                    )
                    SwitchRow(
                        title = "عرض مؤشر الأداء المباشر (HUD)",
                        subtitle = "إظهار FPS والدقة التكيفية ومستوى LOD أثناء العرض",
                        checked = s.showPerfHud,
                        onCheckedChange = { vm.updateSettings(s.copy(showPerfHud = it)) }
                    )
                    OutlinedButton(
                        onClick = { vm.clearDiskCache() },
                        modifier = Modifier.fillMaxWidth()
                    ) {
                        Icon(Icons.Default.DeleteSweep, null)
                        Spacer(Modifier.width(8.dp))
                        Text("مسح ذاكرة التخزين المؤقت للنماذج")
                    }
                }
            }

            // Hardware Telemetry Info
            item {
                SectionCard("معلومات عتاد الجهاز ومحرك الرسوميات") {
                    Text("فئة الجهاز: ${vm.deviceTierLabel}", style = MaterialTheme.typography.bodySmall)
                    Text("المعالج الرسومي (GLES 3.0): ${tel.gpuName.ifBlank { "يُكتشف عند فتح شاشة العرض" }}", style = MaterialTheme.typography.bodySmall)
                    Text(
                        "دعم Vulkan 1.1+: " + if (tel.vulkanSupported) "مدعوم (${tel.vulkanDevice})" else "غير متاح أو غير مفعّل",
                        style = MaterialTheme.typography.bodySmall
                    )
                    Text("الذاكرة الرسومية المقدّرة: ${tel.gpuKb} KB", style = MaterialTheme.typography.bodySmall)
                }
            }
        }
    }
}

@Composable
private fun SectionCard(title: String, content: @Composable ColumnScope.() -> Unit) {
    ElevatedCard(shape = RoundedCornerShape(16.dp), modifier = Modifier.fillMaxWidth()) {
        Column(modifier = Modifier.padding(16.dp), verticalArrangement = Arrangement.spacedBy(8.dp)) {
            Text(title, style = MaterialTheme.typography.titleSmall, fontWeight = FontWeight.Bold)
            content()
        }
    }
}

@Composable
private fun SwitchRow(title: String, subtitle: String, checked: Boolean, onCheckedChange: (Boolean) -> Unit) {
    Row(modifier = Modifier.fillMaxWidth(), verticalAlignment = Alignment.CenterVertically) {
        Column(modifier = Modifier.weight(1f)) {
            Text(title, style = MaterialTheme.typography.bodyMedium, fontWeight = FontWeight.Medium)
            Text(subtitle, style = MaterialTheme.typography.bodySmall, color = MaterialTheme.colorScheme.onSurfaceVariant)
        }
        Switch(checked = checked, onCheckedChange = onCheckedChange)
    }
}

@Composable
private fun OptionRow(label: String, options: List<String>, selected: Int, onSelect: (Int) -> Unit) {
    Column(verticalArrangement = Arrangement.spacedBy(4.dp)) {
        Text(label, style = MaterialTheme.typography.labelMedium)
        Row(horizontalArrangement = Arrangement.spacedBy(6.dp), modifier = Modifier.fillMaxWidth()) {
            options.forEachIndexed { idx, opt ->
                FilterChip(
                    selected = selected == idx,
                    onClick = { onSelect(idx) },
                    label = { Text(opt, style = MaterialTheme.typography.labelSmall) },
                    modifier = Modifier.weight(1f)
                )
            }
        }
    }
}

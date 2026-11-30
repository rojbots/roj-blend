package app.blendcraft.studio.ui.viewport

import androidx.compose.foundation.background
import androidx.compose.foundation.border
import androidx.compose.foundation.clickable
import androidx.compose.foundation.layout.*
import androidx.compose.foundation.lazy.LazyColumn
import androidx.compose.foundation.lazy.LazyRow
import androidx.compose.foundation.lazy.items
import androidx.compose.foundation.shape.CircleShape
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.material.icons.Icons
import androidx.compose.material.icons.filled.*
import androidx.compose.material3.*
import androidx.compose.runtime.*
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.clip
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.unit.dp
import androidx.compose.ui.viewinterop.AndroidView
import app.blendcraft.studio.model.*
import app.blendcraft.studio.viewmodel.StudioViewModel
import app.blendcraft.studio.viewport.BlendGLSurfaceView
import kotlin.math.roundToInt

private val SwatchColors = listOf(
    Color(0xFFE11D48), Color(0xFFF97316), Color(0xFFEAB308), Color(0xFF22C55E),
    Color(0xFF0EA5E9), Color(0xFF6366F1), Color(0xFFA855F7), Color(0xFFF8FAFC), Color(0xFF1E293B)
)

@OptIn(ExperimentalMaterial3Api::class)
@Composable
fun ViewportScreen(
    vm: StudioViewModel,
    onBackHome: () -> Unit,
    onOpenSettings: () -> Unit,
    onImportAddModel: () -> Unit
) {
    val scene by vm.scene.collectAsState()
    val telemetry by vm.telemetry.collectAsState()
    val settings by vm.settings.collectAsState()
    val toolMode by vm.toolMode.collectAsState()
    val lightingPreset by vm.lightingPreset.collectAsState()
    val isLoading by vm.isLoading.collectAsState()
    val loadingMessage by vm.loadingMessage.collectAsState()

    var hudVisible by remember { mutableStateOf(true) }
    var showOutliner by remember { mutableStateOf(false) }
    var showAddModelSheet by remember { mutableStateOf(false) }
    var showInspector by remember { mutableStateOf(false) }
    var longPressModelId by remember { mutableStateOf<Int?>(null) }
    var glViewRef by remember { mutableStateOf<BlendGLSurfaceView?>(null) }

    DisposableEffect(Unit) {
        onDispose {
            glViewRef?.onPause()
        }
    }

    Box(modifier = Modifier.fillMaxSize()) {
        // 1. Full-screen OpenGL ES 3.0 Native Viewport
        AndroidView(
            modifier = Modifier.fillMaxSize(),
            factory = { ctx ->
                BlendGLSurfaceView(
                    context = ctx,
                    engine = vm.engine,
                    onModelPicked = { pickedId ->
                        vm.selectModel(pickedId)
                    },
                    onLongPressModel = { pickedId, _, _ ->
                        vm.selectModel(pickedId)
                        longPressModelId = pickedId
                    },
                    onSceneMutated = {
                        vm.refreshSceneState()
                    }
                ).also { glViewRef = it }
            },
            update = { view ->
                view.setToolMode(toolMode)
                view.cameraSensitivity = settings.cameraSensitivity
                view.touchController.touchSensitivity = settings.touchSensitivity
            }
        )

        // 2. Minimal Top Floating Bar
        if (hudVisible) {
            Row(
                modifier = Modifier
                    .fillMaxWidth()
                    .statusBarsPadding()
                    .padding(horizontal = 12.dp, vertical = 8.dp)
                    .align(Alignment.TopCenter),
                verticalAlignment = Alignment.CenterVertically,
                horizontalArrangement = Arrangement.SpaceBetween
            ) {
                Surface(
                    shape = RoundedCornerShape(16.dp),
                    color = MaterialTheme.colorScheme.surface.copy(alpha = 0.84f),
                    tonalElevation = 4.dp
                ) {
                    Row(verticalAlignment = Alignment.CenterVertically, modifier = Modifier.padding(horizontal = 4.dp)) {
                        IconButton(onClick = onBackHome) {
                            Icon(Icons.Default.ArrowBack, contentDescription = "الرئيسية")
                        }
                        Text(
                            "المشهد (${scene.models.size})",
                            style = MaterialTheme.typography.titleSmall,
                            fontWeight = FontWeight.SemiBold,
                            modifier = Modifier.padding(end = 10.dp)
                        )
                    }
                }

                Surface(
                    shape = RoundedCornerShape(16.dp),
                    color = MaterialTheme.colorScheme.surface.copy(alpha = 0.84f),
                    tonalElevation = 4.dp
                ) {
                    Row(verticalAlignment = Alignment.CenterVertically) {
                        IconButton(onClick = { showAddModelSheet = true }) {
                            Icon(Icons.Default.AddCircle, contentDescription = "إضافة نموذج", tint = MaterialTheme.colorScheme.primary)
                        }
                        IconButton(onClick = { showOutliner = true }) {
                            Icon(Icons.Default.Layers, contentDescription = "قائمة المجسمات")
                        }
                        IconButton(onClick = { hudVisible = false }) {
                            Icon(Icons.Default.VisibilityOff, contentDescription = "إخفاء الأدوات")
                        }
                        IconButton(onClick = onOpenSettings) {
                            Icon(Icons.Default.Tune, contentDescription = "الإعدادات")
                        }
                    }
                }
            }

            // 3. Adaptive Quality Telemetry Pill
            if (settings.showPerfHud) {
                Surface(
                    shape = RoundedCornerShape(12.dp),
                    color = Color.Black.copy(alpha = 0.56f),
                    modifier = Modifier
                        .align(Alignment.TopStart)
                        .statusBarsPadding()
                        .padding(start = 14.dp, top = 66.dp)
                ) {
                    Text(
                        text = "${telemetry.fps.roundToInt()} FPS · ${(telemetry.resScale * 100).roundToInt()}% · LOD${telemetry.lod} · ${telemetry.tris}Δ",
                        color = Color(0xFFE2E8F0),
                        style = MaterialTheme.typography.labelSmall,
                        modifier = Modifier.padding(horizontal = 10.dp, vertical = 4.dp)
                    )
                }
            }

            // 4. Selected Model Floating Info Pill + Bottom Dock
            Column(
                modifier = Modifier
                    .align(Alignment.BottomCenter)
                    .navigationBarsPadding()
                    .padding(horizontal = 12.dp, vertical = 10.dp),
                horizontalAlignment = Alignment.CenterHorizontally,
                verticalArrangement = Arrangement.spacedBy(8.dp)
            ) {
                scene.selectedModel?.let { sel ->
                    Surface(
                        shape = RoundedCornerShape(16.dp),
                        color = MaterialTheme.colorScheme.surface.copy(alpha = 0.88f),
                        tonalElevation = 6.dp
                    ) {
                        Row(
                            modifier = Modifier.padding(horizontal = 12.dp, vertical = 8.dp),
                            verticalAlignment = Alignment.CenterVertically,
                            horizontalArrangement = Arrangement.spacedBy(8.dp)
                        ) {
                            Column(modifier = Modifier.weight(1f, fill = false)) {
                                Text(sel.name, style = MaterialTheme.typography.labelLarge, fontWeight = FontWeight.Bold)
                                Text(
                                    "Blender ${sel.blenderVersion} · ${sel.tris} مثلث" +
                                        if (sel.hasRig) " · ${sel.bones.size} عظمة" else "",
                                    style = MaterialTheme.typography.labelSmall,
                                    color = MaterialTheme.colorScheme.onSurfaceVariant
                                )
                            }
                            FilledTonalButton(
                                onClick = { showInspector = true },
                                contentPadding = PaddingValues(horizontal = 12.dp, vertical = 6.dp)
                            ) {
                                Icon(Icons.Default.Build, contentDescription = null, modifier = Modifier.size(16.dp))
                                Spacer(Modifier.width(4.dp))
                                Text("الخصائص", style = MaterialTheme.typography.labelMedium)
                            }
                        }
                    }
                }

                // Minimal Bottom Tool Dock
                Surface(
                    shape = RoundedCornerShape(22.dp),
                    color = MaterialTheme.colorScheme.surface.copy(alpha = 0.88f),
                    tonalElevation = 6.dp
                ) {
                    Row(
                        modifier = Modifier.padding(horizontal = 8.dp, vertical = 4.dp),
                        horizontalArrangement = Arrangement.spacedBy(4.dp),
                        verticalAlignment = Alignment.CenterVertically
                    ) {
                        ToolChip(
                            selected = toolMode == TransformToolMode.ORBIT,
                            icon = Icons.Default.RotateRight,
                            label = "كاميرا",
                            onClick = { vm.setToolMode(TransformToolMode.ORBIT) }
                        )
                        ToolChip(
                            selected = toolMode == TransformToolMode.MOVE_XZ,
                            icon = Icons.Default.OpenWith,
                            label = "تحريك",
                            onClick = { vm.setToolMode(TransformToolMode.MOVE_XZ) }
                        )
                        ToolChip(
                            selected = toolMode == TransformToolMode.MOVE_Y,
                            icon = Icons.Default.Height,
                            label = "ارتفاع",
                            onClick = { vm.setToolMode(TransformToolMode.MOVE_Y) }
                        )
                        IconButton(onClick = { vm.setLightingPreset((lightingPreset + 1) % 3) }) {
                            Icon(Icons.Default.WbSunny, contentDescription = "تبديل الإضاءة")
                        }
                        IconButton(onClick = { vm.resetCamera() }) {
                            Icon(Icons.Default.CenterFocusStrong, contentDescription = "إعادة الكاميرا")
                        }
                    }
                }
            }
        } else {
            // Clean minimal button to restore HUD when viewing scene distraction-free
            FloatingActionButton(
                onClick = { hudVisible = true },
                modifier = Modifier
                    .align(Alignment.TopEnd)
                    .statusBarsPadding()
                    .padding(14.dp)
                    .size(44.dp),
                containerColor = MaterialTheme.colorScheme.surface.copy(alpha = 0.72f)
            ) {
                Icon(Icons.Default.Visibility, contentDescription = "إظهار الأدوات")
            }
        }

        // Loading overlay
        if (isLoading) {
            Surface(
                color = Color.Black.copy(alpha = 0.55f),
                modifier = Modifier.fillMaxSize()
            ) {
                Column(
                    modifier = Modifier.fillMaxSize(),
                    verticalArrangement = Arrangement.Center,
                    horizontalAlignment = Alignment.CenterHorizontally
                ) {
                    CircularProgressIndicator()
                    Spacer(Modifier.height(10.dp))
                    Text(loadingMessage, color = Color.White)
                }
            }
        }
    }

    // ============================================================
    // Long-Press Contextual Quick Menu
    // ============================================================
    longPressModelId?.let { targetId ->
        val model = scene.models.firstOrNull { it.id == targetId }
        if (model != null) {
            ModalBottomSheet(onDismissRequest = { longPressModelId = null }) {
                Column(modifier = Modifier.padding(horizontal = 20.dp, vertical = 8.dp)) {
                    Text(model.name, style = MaterialTheme.typography.titleMedium, fontWeight = FontWeight.Bold)
                    Spacer(Modifier.height(10.dp))
                    ListItem(
                        headlineContent = { Text("تحريك النموذج باللمس") },
                        leadingContent = { Icon(Icons.Default.OpenWith, null) },
                        modifier = Modifier.clickable {
                            vm.setToolMode(TransformToolMode.MOVE_XZ)
                            longPressModelId = null
                        }
                    )
                    ListItem(
                        headlineContent = { Text("تعديل الأجزاء والمواد والتحريك") },
                        leadingContent = { Icon(Icons.Default.Tune, null) },
                        modifier = Modifier.clickable {
                            longPressModelId = null
                            showInspector = true
                        }
                    )
                    ListItem(
                        headlineContent = { Text("تركيز الكاميرا على النموذج") },
                        leadingContent = { Icon(Icons.Default.CenterFocusStrong, null) },
                        modifier = Modifier.clickable {
                            vm.focusModel(model.id)
                            longPressModelId = null
                        }
                    )
                    ListItem(
                        headlineContent = { Text(if (model.visible) "إخفاء النموذج" else "إظهار النموذج") },
                        leadingContent = { Icon(if (model.visible) Icons.Default.VisibilityOff else Icons.Default.Visibility, null) },
                        modifier = Modifier.clickable {
                            vm.toggleModelVisibility(model.id, !model.visible)
                            longPressModelId = null
                        }
                    )
                    ListItem(
                        headlineContent = { Text("حذف من المشهد", color = MaterialTheme.colorScheme.error) },
                        leadingContent = { Icon(Icons.Default.Delete, null, tint = MaterialTheme.colorScheme.error) },
                        modifier = Modifier.clickable {
                            vm.removeModel(model.id)
                            longPressModelId = null
                        }
                    )
                    Spacer(Modifier.height(18.dp))
                }
            }
        }
    }

    // ============================================================
    // Scene Outliner Sheet (Multi-model management)
    // ============================================================
    if (showOutliner) {
        ModalBottomSheet(onDismissRequest = { showOutliner = false }) {
            Column(modifier = Modifier.padding(horizontal = 16.dp, vertical = 8.dp)) {
                Row(
                    modifier = Modifier.fillMaxWidth(),
                    horizontalArrangement = Arrangement.SpaceBetween,
                    verticalAlignment = Alignment.CenterVertically
                ) {
                    Text("مجسمات المشهد (${scene.models.size})", style = MaterialTheme.typography.titleMedium, fontWeight = FontWeight.Bold)
                    TextButton(onClick = { showOutliner = false; showAddModelSheet = true }) {
                        Icon(Icons.Default.Add, null)
                        Spacer(Modifier.width(4.dp))
                        Text("إضافة نموذج")
                    }
                }
                LazyColumn(
                    modifier = Modifier.heightIn(max = 360.dp),
                    verticalArrangement = Arrangement.spacedBy(6.dp)
                ) {
                    items(scene.models, key = { it.id }) { m ->
                        val isSel = m.id == scene.selectedId
                        Card(
                            onClick = { vm.selectModel(m.id); vm.focusModel(m.id) },
                            colors = CardDefaults.cardColors(
                                containerColor = if (isSel) MaterialTheme.colorScheme.primaryContainer else MaterialTheme.colorScheme.surfaceVariant
                            )
                        ) {
                            Row(
                                modifier = Modifier.fillMaxWidth().padding(horizontal = 12.dp, vertical = 8.dp),
                                verticalAlignment = Alignment.CenterVertically
                            ) {
                                Column(modifier = Modifier.weight(1f)) {
                                    Text(m.name, fontWeight = FontWeight.SemiBold)
                                    Text(
                                        "${m.parts.size} جزء · ${m.tris} مثلث" + if (m.hasRig) " · Armature" else "",
                                        style = MaterialTheme.typography.labelSmall
                                    )
                                }
                                IconButton(onClick = { vm.toggleModelVisibility(m.id, !m.visible) }) {
                                    Icon(if (m.visible) Icons.Default.Visibility else Icons.Default.VisibilityOff, null)
                                }
                                IconButton(onClick = { vm.removeModel(m.id) }) {
                                    Icon(Icons.Default.DeleteOutline, null, tint = MaterialTheme.colorScheme.error)
                                }
                            }
                        }
                    }
                }
                Spacer(Modifier.height(20.dp))
            }
        }
    }

    // ============================================================
    // Add Model Into Current Scene Sheet
    // ============================================================
    if (showAddModelSheet) {
        ModalBottomSheet(onDismissRequest = { showAddModelSheet = false }) {
            Column(modifier = Modifier.padding(horizontal = 16.dp, vertical = 8.dp)) {
                Text("إضافة نموذج .blend إلى المشهد الحالي", style = MaterialTheme.typography.titleMedium, fontWeight = FontWeight.Bold)
                Spacer(Modifier.height(10.dp))
                OutlinedButton(
                    onClick = { showAddModelSheet = false; onImportAddModel() },
                    modifier = Modifier.fillMaxWidth()
                ) {
                    Icon(Icons.Default.FolderOpen, null)
                    Spacer(Modifier.width(8.dp))
                    Text("استيراد ملف .blend من ذاكرة الهاتف")
                }
                Spacer(Modifier.height(10.dp))
                LazyColumn(
                    modifier = Modifier.heightIn(max = 320.dp),
                    verticalArrangement = Arrangement.spacedBy(8.dp)
                ) {
                    items(vm.builtInSamples) { sample ->
                        Card(
                            onClick = {
                                showAddModelSheet = false
                                vm.openSampleScene(sample, clearExisting = false)
                            }
                        ) {
                            Row(
                                modifier = Modifier.fillMaxWidth().padding(12.dp),
                                verticalAlignment = Alignment.CenterVertically
                            ) {
                                Column(modifier = Modifier.weight(1f)) {
                                    Text(sample.titleAr, fontWeight = FontWeight.SemiBold)
                                    Text(sample.subtitleAr, style = MaterialTheme.typography.bodySmall)
                                }
                                Icon(Icons.Default.AddCircleOutline, null, tint = MaterialTheme.colorScheme.primary)
                            }
                        }
                    }
                }
                Spacer(Modifier.height(20.dp))
            }
        }
    }

    // ============================================================
    // Model Inspector Sheet (Transform | Parts & Clothing | Materials | Rigging & Animation)
    // ============================================================
    if (showInspector && scene.selectedModel != null) {
        val sel = scene.selectedModel!!
        ModalBottomSheet(onDismissRequest = { showInspector = false }) {
            ModelInspectorContent(model = sel, vm = vm)
        }
    }
}

@Composable
private fun ToolChip(
    selected: Boolean,
    icon: androidx.compose.ui.graphics.vector.ImageVector,
    label: String,
    onClick: () -> Unit
) {
    FilterChip(
        selected = selected,
        onClick = onClick,
        label = { Text(label, style = MaterialTheme.typography.labelSmall) },
        leadingIcon = { Icon(icon, contentDescription = null, modifier = Modifier.size(16.dp)) }
    )
}

@Composable
private fun ModelInspectorContent(model: SceneModelInfo, vm: StudioViewModel) {
    val tabs = remember(model.id, model.hasRig) {
        buildList {
            add("الأجزاء")
            add("المواد")
            add("التحويل")
            if (model.hasRig) add("التحريك والعظام")
        }
    }
    var selectedTab by remember(model.id, tabs.size) { mutableIntStateOf(0) }

    Column(
        modifier = Modifier
            .fillMaxWidth()
            .padding(horizontal = 16.dp)
            .padding(bottom = 24.dp)
    ) {
        Text(model.name, style = MaterialTheme.typography.titleMedium, fontWeight = FontWeight.Bold)
        Spacer(Modifier.height(8.dp))

        TabRow(selectedTabIndex = selectedTab.coerceAtMost(tabs.lastIndex)) {
            tabs.forEachIndexed { idx, title ->
                Tab(
                    selected = selectedTab == idx,
                    onClick = { selectedTab = idx },
                    text = { Text(title, style = MaterialTheme.typography.labelMedium) }
                )
            }
        }
        Spacer(Modifier.height(12.dp))

        when (tabs[selectedTab.coerceAtMost(tabs.lastIndex)]) {
            "الأجزاء" -> PartsTab(model, vm)
            "المواد" -> MaterialsTab(model, vm)
            "التحويل" -> TransformTab(model, vm)
            "التحريك والعظام" -> RiggingAnimationTab(model, vm)
        }
    }
}

@Composable
private fun PartsTab(model: SceneModelInfo, vm: StudioViewModel) {
    LazyColumn(
        modifier = Modifier.heightIn(max = 360.dp),
        verticalArrangement = Arrangement.spacedBy(8.dp)
    ) {
        items(model.parts, key = { it.index }) { part ->
            Card(colors = CardDefaults.cardColors(containerColor = MaterialTheme.colorScheme.surfaceVariant)) {
                Column(modifier = Modifier.padding(12.dp), verticalArrangement = Arrangement.spacedBy(8.dp)) {
                    Row(verticalAlignment = Alignment.CenterVertically) {
                        Text(part.name, modifier = Modifier.weight(1f), fontWeight = FontWeight.Medium)
                        Switch(
                            checked = part.visible,
                            onCheckedChange = { vm.togglePartVisibility(model.id, part.index, it) }
                        )
                    }
                    Row(
                        verticalAlignment = Alignment.CenterVertically,
                        horizontalArrangement = Arrangement.spacedBy(6.dp)
                    ) {
                        Text("لون الجزء:", style = MaterialTheme.typography.labelSmall)
                        SwatchColors.forEach { c ->
                            Box(
                                modifier = Modifier
                                    .size(22.dp)
                                    .clip(CircleShape)
                                    .background(c)
                                    .border(1.dp, Color.White.copy(alpha = 0.5f), CircleShape)
                                    .clickable {
                                        vm.setPartColorOverride(model.id, part.index, true, c.red, c.green, c.blue)
                                    }
                            )
                        }
                        if (part.hasColorOverride) {
                            TextButton(
                                onClick = { vm.setPartColorOverride(model.id, part.index, false, 1f, 1f, 1f) },
                                contentPadding = PaddingValues(horizontal = 6.dp)
                            ) {
                                Text("أصلي", style = MaterialTheme.typography.labelSmall)
                            }
                        }
                    }
                }
            }
        }
    }
}

@Composable
private fun MaterialsTab(model: SceneModelInfo, vm: StudioViewModel) {
    LazyColumn(
        modifier = Modifier.heightIn(max = 360.dp),
        verticalArrangement = Arrangement.spacedBy(10.dp)
    ) {
        items(model.materials, key = { it.index }) { mat ->
            Card(colors = CardDefaults.cardColors(containerColor = MaterialTheme.colorScheme.surfaceVariant)) {
                Column(modifier = Modifier.padding(12.dp), verticalArrangement = Arrangement.spacedBy(6.dp)) {
                    Text(mat.name, fontWeight = FontWeight.SemiBold)
                    LazyRow(horizontalArrangement = Arrangement.spacedBy(6.dp)) {
                        items(SwatchColors) { c ->
                            Box(
                                modifier = Modifier
                                    .size(24.dp)
                                    .clip(CircleShape)
                                    .background(c)
                                    .border(1.dp, Color.White.copy(alpha = 0.5f), CircleShape)
                                    .clickable {
                                        vm.updateMaterial(model.id, mat.index, c.red, c.green, c.blue, mat.roughness, mat.metallic, mat.alpha)
                                    }
                            )
                        }
                    }
                    Text("الخشونة: ${(mat.roughness * 100).roundToInt()}%", style = MaterialTheme.typography.labelSmall)
                    Slider(
                        value = mat.roughness,
                        onValueChange = { vm.updateMaterial(model.id, mat.index, mat.colorRgb[0], mat.colorRgb[1], mat.colorRgb[2], it, mat.metallic, mat.alpha) }
                    )
                    Text("المعدنية: ${(mat.metallic * 100).roundToInt()}%", style = MaterialTheme.typography.labelSmall)
                    Slider(
                        value = mat.metallic,
                        onValueChange = { vm.updateMaterial(model.id, mat.index, mat.colorRgb[0], mat.colorRgb[1], mat.colorRgb[2], mat.roughness, it, mat.alpha) }
                    )
                    Text("الشفافية (Alpha): ${(mat.alpha * 100).roundToInt()}%", style = MaterialTheme.typography.labelSmall)
                    Slider(
                        value = mat.alpha,
                        valueRange = 0.1f..1.0f,
                        onValueChange = { vm.updateMaterial(model.id, mat.index, mat.colorRgb[0], mat.colorRgb[1], mat.colorRgb[2], mat.roughness, mat.metallic, it) }
                    )
                    LazyRow(horizontalArrangement = Arrangement.spacedBy(6.dp)) {
                        val presets = listOf(0 to "طين", 1 to "بلاستيك", 2 to "معدن", 3 to "زجاج", 4 to "ذهب")
                        items(presets) { (pid, label) ->
                            AssistChip(onClick = { vm.applyMaterialPreset(model.id, mat.index, pid) }, label = { Text(label) })
                        }
                    }
                }
            }
        }
    }
}

@Composable
private fun TransformTab(model: SceneModelInfo, vm: StudioViewModel) {
    Column(verticalArrangement = Arrangement.spacedBy(8.dp)) {
        Text("تدوير حول المحور Y: ${model.rot[1].roundToInt()}°", style = MaterialTheme.typography.labelMedium)
        Slider(
            value = model.rot[1],
            valueRange = -180f..180f,
            onValueChange = {
                vm.updateModelTransform(model.id, model.pos, floatArrayOf(model.rot[0], it, model.rot[2]), model.scale)
            }
        )
        Text("الحجم (Scale): ${"%.2f".format(model.scale[0])}x", style = MaterialTheme.typography.labelMedium)
        Slider(
            value = model.scale[0],
            valueRange = 0.25f..3.0f,
            onValueChange = {
                vm.updateModelTransform(model.id, model.pos, model.rot, floatArrayOf(it, it, it))
            }
        )
        OutlinedButton(
            onClick = {
                vm.updateModelTransform(model.id, floatArrayOf(0f, 0f, 0f), floatArrayOf(0f, 0f, 0f), floatArrayOf(1f, 1f, 1f))
            }
        ) {
            Text("إعادة ضبط الموقع والتدوير")
        }
    }
}

@Composable
private fun RiggingAnimationTab(model: SceneModelInfo, vm: StudioViewModel) {
    var selectedBoneIdx by remember(model.id) { mutableIntStateOf(0) }
    LazyColumn(
        modifier = Modifier.heightIn(max = 380.dp),
        verticalArrangement = Arrangement.spacedBy(10.dp)
    ) {
        if (model.hasAnimations) {
            item {
                Card(colors = CardDefaults.cardColors(containerColor = MaterialTheme.colorScheme.surfaceVariant)) {
                    Column(modifier = Modifier.padding(12.dp), verticalArrangement = Arrangement.spacedBy(8.dp)) {
                        Text("مقاطع الحركة (Animation Clips)", fontWeight = FontWeight.SemiBold)
                        LazyRow(horizontalArrangement = Arrangement.spacedBy(6.dp)) {
                            items(model.clips) { clip ->
                                FilterChip(
                                    selected = model.activeClip == clip.index,
                                    onClick = { vm.selectAnimClip(model.id, clip.index) },
                                    label = { Text(clip.name) }
                                )
                            }
                        }
                        Row(horizontalArrangement = Arrangement.spacedBy(8.dp)) {
                            Button(onClick = { vm.setAnimPlaying(model.id, !model.playing) }) {
                                Icon(if (model.playing) Icons.Default.Pause else Icons.Default.PlayArrow, null)
                                Spacer(Modifier.width(4.dp))
                                Text(if (model.playing) "إيقاف" else "تشغيل")
                            }
                            OutlinedButton(onClick = { vm.restartAnim(model.id) }) {
                                Icon(Icons.Default.Replay, null)
                                Spacer(Modifier.width(4.dp))
                                Text("إعادة")
                            }
                        }
                        Text("سرعة الحركة: ${"%.2f".format(model.speed)}x", style = MaterialTheme.typography.labelSmall)
                        Slider(
                            value = model.speed,
                            valueRange = 0.2f..2.5f,
                            onValueChange = { vm.setAnimSpeed(model.id, it) }
                        )
                    }
                }
            }
        }

        item {
            Card(colors = CardDefaults.cardColors(containerColor = MaterialTheme.colorScheme.surfaceVariant)) {
                Column(modifier = Modifier.padding(12.dp), verticalArrangement = Arrangement.spacedBy(8.dp)) {
                    Row(
                        modifier = Modifier.fillMaxWidth(),
                        horizontalArrangement = Arrangement.SpaceBetween,
                        verticalAlignment = Alignment.CenterVertically
                    ) {
                        Text("تحريك الأطراف والعظام (Armature)", fontWeight = FontWeight.SemiBold)
                        TextButton(onClick = { vm.resetBonePoses(model.id) }) { Text("إعادة ضبط") }
                    }
                    LazyRow(horizontalArrangement = Arrangement.spacedBy(6.dp)) {
                        items(model.bones) { bone ->
                            FilterChip(
                                selected = selectedBoneIdx == bone.index,
                                onClick = { selectedBoneIdx = bone.index },
                                label = { Text(bone.name) }
                            )
                        }
                    }
                    model.bones.getOrNull(selectedBoneIdx)?.let { bone ->
                        Text("تدوير X: ${bone.poseEulerDeg[0].roundToInt()}°", style = MaterialTheme.typography.labelSmall)
                        Slider(
                            value = bone.poseEulerDeg[0],
                            valueRange = -120f..120f,
                            onValueChange = { vm.setBonePose(model.id, bone.index, it, bone.poseEulerDeg[1], bone.poseEulerDeg[2]) }
                        )
                        Text("تدوير Y: ${bone.poseEulerDeg[1].roundToInt()}°", style = MaterialTheme.typography.labelSmall)
                        Slider(
                            value = bone.poseEulerDeg[1],
                            valueRange = -120f..120f,
                            onValueChange = { vm.setBonePose(model.id, bone.index, bone.poseEulerDeg[0], it, bone.poseEulerDeg[2]) }
                        )
                        Text("تدوير Z: ${bone.poseEulerDeg[2].roundToInt()}°", style = MaterialTheme.typography.labelSmall)
                        Slider(
                            value = bone.poseEulerDeg[2],
                            valueRange = -120f..120f,
                            onValueChange = { vm.setBonePose(model.id, bone.index, bone.poseEulerDeg[0], bone.poseEulerDeg[1], it) }
                        )
                    }
                }
            }
        }
    }
}

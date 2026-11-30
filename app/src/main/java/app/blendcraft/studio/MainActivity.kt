package app.blendcraft.studio

import android.content.Intent
import android.os.Bundle
import androidx.activity.ComponentActivity
import androidx.activity.compose.rememberLauncherForActivityResult
import androidx.activity.compose.setContent
import androidx.activity.enableEdgeToEdge
import androidx.activity.result.contract.ActivityResultContracts
import androidx.activity.viewModels
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.padding
import androidx.compose.material3.Scaffold
import androidx.compose.material3.SnackbarHost
import androidx.compose.material3.SnackbarHostState
import androidx.compose.runtime.*
import androidx.compose.ui.Modifier
import androidx.compose.ui.platform.LocalLayoutDirection
import androidx.compose.ui.unit.LayoutDirection
import app.blendcraft.studio.ui.home.HomeLibraryScreen
import app.blendcraft.studio.ui.settings.SettingsScreen
import app.blendcraft.studio.ui.theme.BlendCraftTheme
import app.blendcraft.studio.ui.viewport.ViewportScreen
import app.blendcraft.studio.viewmodel.StudioViewModel

class MainActivity : ComponentActivity() {

    private val viewModel: StudioViewModel by viewModels()

    private enum class Screen { HOME, VIEWPORT, SETTINGS }

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        enableEdgeToEdge()

        val incomingUri = if (intent?.action == Intent.ACTION_VIEW) intent.data else null

        setContent {
            val settings by viewModel.settings.collectAsState()
            val isLoading by viewModel.isLoading.collectAsState()
            val loadingMessage by viewModel.loadingMessage.collectAsState()
            val errorMsg by viewModel.errorMessage.collectAsState()

            var currentScreen by remember { mutableStateOf(Screen.HOME) }
            var previousScreen by remember { mutableStateOf(Screen.HOME) }
            var importClearExisting by remember { mutableStateOf(true) }
            val snackbarHostState = remember { SnackbarHostState() }

            val filePickerLauncher = rememberLauncherForActivityResult(
                contract = ActivityResultContracts.OpenDocument()
            ) { uri ->
                if (uri != null) {
                    viewModel.importBlendUri(uri, clearExisting = importClearExisting) {
                        currentScreen = Screen.VIEWPORT
                    }
                }
            }

            LaunchedEffect(incomingUri) {
                if (incomingUri != null) {
                    viewModel.importBlendUri(incomingUri, clearExisting = true) {
                        currentScreen = Screen.VIEWPORT
                    }
                }
            }

            LaunchedEffect(errorMsg) {
                errorMsg?.let { msg ->
                    snackbarHostState.showSnackbar(msg)
                    viewModel.clearError()
                }
            }

            CompositionLocalProvider(LocalLayoutDirection provides LayoutDirection.Rtl) {
                BlendCraftTheme(darkTheme = settings.darkTheme) {
                    Scaffold(
                        snackbarHost = { SnackbarHost(snackbarHostState) }
                    ) { innerPadding ->
                        Box(modifier = Modifier.fillMaxSize().padding(innerPadding)) {
                            when (currentScreen) {
                                Screen.HOME -> HomeLibraryScreen(
                                    samples = viewModel.builtInSamples,
                                    deviceTierLabel = viewModel.deviceTierLabel,
                                    isLoading = isLoading,
                                    loadingMessage = loadingMessage,
                                    onOpenSample = { sample ->
                                        viewModel.openSampleScene(sample, clearExisting = true) {
                                            currentScreen = Screen.VIEWPORT
                                        }
                                    },
                                    onOpenCompositeDemo = {
                                        viewModel.openCompositeForestDemo {
                                            currentScreen = Screen.VIEWPORT
                                        }
                                    },
                                    onImportBlendFile = {
                                        importClearExisting = true
                                        filePickerLauncher.launch(arrayOf("*/*"))
                                    },
                                    onOpenSettings = {
                                        previousScreen = Screen.HOME
                                        currentScreen = Screen.SETTINGS
                                    }
                                )

                                Screen.VIEWPORT -> ViewportScreen(
                                    vm = viewModel,
                                    onBackHome = { currentScreen = Screen.HOME },
                                    onOpenSettings = {
                                        previousScreen = Screen.VIEWPORT
                                        currentScreen = Screen.SETTINGS
                                    },
                                    onImportAddModel = {
                                        importClearExisting = false
                                        filePickerLauncher.launch(arrayOf("*/*"))
                                    }
                                )

                                Screen.SETTINGS -> SettingsScreen(
                                    vm = viewModel,
                                    onBack = { currentScreen = previousScreen }
                                )
                            }
                        }
                    }
                }
            }
        }
    }
}

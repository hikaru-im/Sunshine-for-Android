package im.hikaru.sunshine

import android.Manifest
import android.content.Context
import android.media.projection.MediaProjectionManager
import android.os.Bundle
import androidx.activity.ComponentActivity
import androidx.activity.compose.setContent
import androidx.activity.compose.rememberLauncherForActivityResult
import androidx.activity.enableEdgeToEdge
import androidx.activity.result.contract.ActivityResultContracts
import androidx.compose.runtime.LaunchedEffect
import androidx.compose.runtime.collectAsState
import androidx.compose.runtime.getValue
import im.hikaru.sunshine.ui.MainScreen
import im.hikaru.sunshine.ui.MainViewModel
import im.hikaru.sunshine.ui.theme.SunshineTheme

class MainActivity : ComponentActivity() {
    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        enableEdgeToEdge()
        val mediaProjectionManager = getSystemService(Context.MEDIA_PROJECTION_SERVICE) as MediaProjectionManager
        setContent {
            val viewModel: MainViewModel = androidx.lifecycle.viewmodel.compose.viewModel()
            val requestPermission by viewModel.requestNotificationPermission.collectAsState(initial = null)
            val requestScreenCapturePermission by viewModel.requestScreenCapturePermission.collectAsState()
            val permissionLauncher = rememberLauncherForActivityResult(
                ActivityResultContracts.RequestPermission()
            ) { granted ->
                if (granted) {
                    viewModel.onNotificationPermissionGranted(this@MainActivity)
                }
            }
            val screenCaptureLauncher = rememberLauncherForActivityResult(
                ActivityResultContracts.StartActivityForResult()
            ) { result ->
                SunshineService.setMediaProjection(this@MainActivity, result.resultCode, result.data)
            }

            LaunchedEffect(requestPermission) {
                if (requestPermission != null) {
                    permissionLauncher.launch(Manifest.permission.POST_NOTIFICATIONS)
                }
            }

            LaunchedEffect(requestScreenCapturePermission) {
                if (requestScreenCapturePermission != 0L) {
                    screenCaptureLauncher.launch(mediaProjectionManager.createScreenCaptureIntent())
                }
            }

            SunshineTheme {
                MainScreen(viewModel = viewModel)
            }
        }
    }
}

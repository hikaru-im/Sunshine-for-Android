package im.hikaru.sunshine.ui

import android.Manifest
import android.content.Context
import android.content.pm.PackageManager
import android.os.Build
import androidx.core.content.ContextCompat
import androidx.lifecycle.ViewModel
import androidx.lifecycle.viewModelScope
import im.hikaru.sunshine.CapturePermissionManager
import im.hikaru.sunshine.PairingRequestManager
import im.hikaru.sunshine.SunshineBridge
import im.hikaru.sunshine.SunshineService
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.flow.MutableSharedFlow
import kotlinx.coroutines.flow.MutableStateFlow
import kotlinx.coroutines.flow.StateFlow
import kotlinx.coroutines.flow.asSharedFlow
import kotlinx.coroutines.flow.asStateFlow
import kotlinx.coroutines.launch

class MainViewModel : ViewModel() {

    private val bridge = SunshineBridge()

    private val _isRunning = MutableStateFlow(bridge.nativeIsRunning())
    val isRunning: StateFlow<Boolean> = _isRunning.asStateFlow()

    private val _showPairingDialog = MutableStateFlow(false)
    val showPairingDialog: StateFlow<Boolean> = _showPairingDialog.asStateFlow()

    private val _pairingError = MutableStateFlow<String?>(null)
    val pairingError: StateFlow<String?> = _pairingError.asStateFlow()

    private val _requestNotificationPermission = MutableSharedFlow<Unit>(extraBufferCapacity = 1)
    val requestNotificationPermission = _requestNotificationPermission.asSharedFlow()

    private val _requestScreenCapturePermission = MutableStateFlow(0L)
    val requestScreenCapturePermission: StateFlow<Long> = _requestScreenCapturePermission.asStateFlow()

    init {
        viewModelScope.launch {
            PairingRequestManager.pairingRequests.collect {
                _showPairingDialog.value = true
                _pairingError.value = null
            }
        }

        viewModelScope.launch {
            CapturePermissionManager.captureRequests.collect { requestId ->
                _requestScreenCapturePermission.value = requestId
            }
        }
    }

    fun toggleService(context: Context) {
        if (_isRunning.value) {
            SunshineService.stop(context)
            _isRunning.value = false
        } else {
            if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.TIRAMISU &&
                ContextCompat.checkSelfPermission(context, Manifest.permission.POST_NOTIFICATIONS)
                    != PackageManager.PERMISSION_GRANTED
            ) {
                _requestNotificationPermission.tryEmit(Unit)
            } else {
                SunshineService.start(context)
                _isRunning.value = true
            }
        }
    }

    fun onNotificationPermissionGranted(context: Context) {
        SunshineService.start(context)
        _isRunning.value = true
    }

    fun submitPin(pin: String) {
        viewModelScope.launch(Dispatchers.IO) {
            bridge.nativeSubmitPin(pin)
            _showPairingDialog.value = false
        }
    }

    fun dismissPairingDialog() {
        _showPairingDialog.value = false
    }
}

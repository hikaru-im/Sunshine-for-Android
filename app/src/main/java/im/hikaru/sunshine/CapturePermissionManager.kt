package im.hikaru.sunshine

import kotlinx.coroutines.flow.MutableSharedFlow
import kotlinx.coroutines.flow.SharedFlow
import kotlinx.coroutines.flow.asSharedFlow

object CapturePermissionManager {
    private var nextRequestId = 0L
    private val _captureRequests = MutableSharedFlow<Long>(replay = 1, extraBufferCapacity = 1)
    val captureRequests: SharedFlow<Long> = _captureRequests.asSharedFlow()

    fun requestCapturePermission() {
        _captureRequests.tryEmit(++nextRequestId)
    }
}

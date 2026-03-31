package im.hikaru.sunshine

import kotlinx.coroutines.flow.MutableSharedFlow
import kotlinx.coroutines.flow.SharedFlow
import kotlinx.coroutines.flow.asSharedFlow

/**
 * Singleton event bus for pairing requests.
 * Service posts events, Activity collects them and shows a dialog.
 */
object PairingRequestManager {
    private val _pairingRequests = MutableSharedFlow<Unit>(extraBufferCapacity = 1)
    val pairingRequests: SharedFlow<Unit> = _pairingRequests.asSharedFlow()
    fun requestPairing() {
        _pairingRequests.tryEmit(Unit)
    }

}

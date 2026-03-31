package im.hikaru.sunshine

import android.app.NotificationChannel
import android.app.NotificationManager
import android.app.PendingIntent
import android.app.Service
import android.content.Context
import android.content.Intent
import android.content.pm.ServiceInfo
import android.media.projection.MediaProjectionManager
import android.net.ConnectivityManager
import android.net.LinkProperties
import android.os.Build
import android.os.IBinder
import android.os.PowerManager
import android.os.SystemClock
import android.util.Log
import androidx.core.app.NotificationCompat
import java.net.InetAddress
import java.net.NetworkInterface
import java.security.MessageDigest

class SunshineService : Service() {

    companion object {
        private const val CHANNEL_ID = "sunshine_service"
        private const val NOTIFICATION_ID = 1
        private const val ACTION_SET_MEDIA_PROJECTION = "im.hikaru.sunshine.action.SET_MEDIA_PROJECTION"
        private const val EXTRA_RESULT_CODE = "result_code"
        private const val EXTRA_RESULT_DATA = "result_data"
        private const val CAPTURE_PERMISSION_TIMEOUT_MS = 30_000L
        private const val TAG = "SunshineService"

        fun start(context: Context) {
            val intent = Intent(context, SunshineService::class.java)
            context.startForegroundService(intent)
        }

        fun stop(context: Context) {
            context.stopService(Intent(context, SunshineService::class.java))
        }

        fun setMediaProjection(context: Context, resultCode: Int, data: Intent?) {
            val intent = Intent(context, SunshineService::class.java).apply {
                action = ACTION_SET_MEDIA_PROJECTION
                putExtra(EXTRA_RESULT_CODE, resultCode)
                if (data != null) {
                    putExtra(EXTRA_RESULT_DATA, data)
                }
            }
            context.startForegroundService(intent)
        }
    }

    private data class PendingCapture(
        val width: Int,
        val height: Int,
        val framerate: Int,
        val bitrate: Int,
        val codec: Int,
    )

    private val bridge = SunshineBridge()
    private var wakeLock: PowerManager.WakeLock? = null
    private var mdnsHelper: MDnsHelper? = null
    private val captureManager: CaptureManager by lazy { CaptureManager(this) }
    private var pendingCapture: PendingCapture? = null
    private val capturePermissionLock = Object()

    @Volatile
    private var capturePermissionRequestInFlight = false

    @Volatile
    private var capturePermissionDenied = false

    override fun onCreate() {
        super.onCreate()
        createNotificationChannel()
        mdnsHelper = MDnsHelper(this)
    }

    override fun onStartCommand(intent: Intent?, flags: Int, startId: Int): Int {
        if (intent?.action == ACTION_SET_MEDIA_PROJECTION) {
            handleSetMediaProjection(intent)
            return START_NOT_STICKY
        }

        bridge.nativeSetPairingCallback(object : PairingCallback {
            override fun onPairingRequest() {
                PairingRequestManager.requestPairing()
            }
        })

        bridge.nativeSetCaptureCallback(object : CaptureCallback {
            override fun onCapturePermissionRequest(): Boolean {
                if (!captureManager.hasMediaProjection()) {
                    requestCapturePermissionAndWait()
                }
                return captureManager.hasMediaProjection()
            }

            override fun onCaptureStart(width: Int, height: Int, framerate: Int, bitrate: Int, codec: Int) {
                captureManager.frameCallback = object : CaptureManager.FrameCallback {
                    override fun onFrame(data: ByteArray, isKeyFrame: Boolean) {
                        bridge.nativePushVideoFrame(data, isKeyFrame)
                    }
                }

                val request = PendingCapture(width, height, framerate, bitrate, codec)
                if (!captureManager.hasMediaProjection()) {
                    pendingCapture = request
                    requestCapturePermissionAndWait()
                }

                if (captureManager.hasMediaProjection()) {
                    startPendingCapture(request)
                } else {
                    pendingCapture = null
                    updateNotification("Screen capture permission not granted")
                    Log.w(TAG, "Capture start aborted: no MediaProjection after waiting")
                }
            }

            override fun onCaptureStop() {
                pendingCapture = null
                captureManager.stop()
            }
        })

        bridge.nativeSetNetworkInfoCallback(object : NetworkInfoCallback {
            override fun getNetworkIdentifier(localAddress: String): String {
                return resolveNetworkIdentifier(localAddress)
            }
        })

        startBaseForeground()
        updateNotification("Game streaming server running")

        val pm = getSystemService(Context.POWER_SERVICE) as PowerManager
        wakeLock = pm.newWakeLock(PowerManager.PARTIAL_WAKE_LOCK, "sunshine:service").apply {
            acquire(24 * 60 * 60 * 1000L)
        }

        Thread {
            val appdataPath = filesDir.absolutePath + "/sunshine"
            val hostName = Build.MODEL
            val result = bridge.nativeStart(appdataPath, hostName)
            if (result != SunshineBridge.ERROR_NONE) {
                updateNotification("Failed to start (error $result)")
                bridge.nativeStop()
                stopSelf()
            } else {
                val info = bridge.getServerInfo()
                mdnsHelper?.register(info) { text -> updateNotification(text) }
            }
        }.start()

        return START_NOT_STICKY
    }

    override fun onDestroy() {
        mdnsHelper?.unregister()
        captureManager.release()
        bridge.nativeSetNetworkInfoCallback(null)
        bridge.nativeSetCaptureCallback(null)
        bridge.nativeSetPairingCallback(null)
        bridge.nativeStop()
        wakeLock?.release()
        wakeLock = null
        synchronized(capturePermissionLock) {
            capturePermissionRequestInFlight = false
            capturePermissionLock.notifyAll()
        }
        super.onDestroy()
    }

    override fun onBind(intent: Intent?): IBinder? = null

    private fun requestCapturePermissionAndWait() {
        synchronized(capturePermissionLock) {
            if (!capturePermissionRequestInFlight) {
                capturePermissionRequestInFlight = true
                capturePermissionDenied = false
                updateNotification("Waiting for screen capture permission")
                val activityIntent = Intent(this@SunshineService, MainActivity::class.java).apply {
                    addFlags(Intent.FLAG_ACTIVITY_NEW_TASK or Intent.FLAG_ACTIVITY_SINGLE_TOP)
                }
                startActivity(activityIntent)
                CapturePermissionManager.requestCapturePermission()
            }

            val deadline = SystemClock.elapsedRealtime() + CAPTURE_PERMISSION_TIMEOUT_MS
            while (capturePermissionRequestInFlight && !captureManager.hasMediaProjection()) {
                val remaining = deadline - SystemClock.elapsedRealtime()
                if (remaining <= 0) {
                    capturePermissionRequestInFlight = false
                    break
                }
                capturePermissionLock.wait(remaining)
            }
        }
    }

    private fun handleSetMediaProjection(intent: Intent) {
        val resultCode = intent.getIntExtra(EXTRA_RESULT_CODE, 0)
        val resultData = if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.TIRAMISU) {
            intent.getParcelableExtra(EXTRA_RESULT_DATA, Intent::class.java)
        } else {
            @Suppress("DEPRECATION")
            intent.getParcelableExtra(EXTRA_RESULT_DATA)
        }
        if (resultCode == 0 || resultData == null) {
            synchronized(capturePermissionLock) {
                capturePermissionDenied = true
                capturePermissionRequestInFlight = false
                capturePermissionLock.notifyAll()
            }
            updateNotification("Screen capture permission denied")
            pendingCapture = null
            return
        }

        elevateForMediaProjection()

        val mediaProjectionManager = getSystemService(Context.MEDIA_PROJECTION_SERVICE) as MediaProjectionManager
        val projection = mediaProjectionManager.getMediaProjection(resultCode, resultData)
        if (projection == null) {
            synchronized(capturePermissionLock) {
                capturePermissionDenied = true
                capturePermissionRequestInFlight = false
                capturePermissionLock.notifyAll()
            }
            updateNotification("Failed to obtain screen capture session")
            pendingCapture = null
            return
        }

        captureManager.setMediaProjection(projection)
        synchronized(capturePermissionLock) {
            capturePermissionDenied = false
            capturePermissionRequestInFlight = false
            capturePermissionLock.notifyAll()
        }
        updateNotification("Screen capture permission granted")
    }

    private fun startPendingCapture(request: PendingCapture) {
        val started = captureManager.start(
            request.width,
            request.height,
            request.framerate,
            request.bitrate,
            request.codec
        )
        if (started) {
            pendingCapture = null
            updateNotification("Streaming session started")
        } else {
            updateNotification(
                if (capturePermissionDenied) {
                    "Screen capture permission denied"
                } else {
                    "Waiting for screen capture permission timed out"
                }
            )
            pendingCapture = request
        }
    }

    private fun resolveNetworkIdentifier(localAddress: String): String {
        val interfaceMac = findHardwareAddress(localAddress)
        if (interfaceMac != null) {
            return interfaceMac
        }
        return derivePseudoMac(localAddress)
    }

    private fun findHardwareAddress(localAddress: String): String? {
        val targetAddress = runCatching { InetAddress.getByName(localAddress) }.getOrNull() ?: return null
        val connectivityManager = getSystemService(Context.CONNECTIVITY_SERVICE) as ConnectivityManager

        connectivityManager.allNetworks.forEach { network ->
            val linkProperties = connectivityManager.getLinkProperties(network) ?: return@forEach
            if (!linkProperties.hasAddress(targetAddress)) {
                return@forEach
            }

            val interfaceName = linkProperties.interfaceName ?: return@forEach
            val hardwareAddress = runCatching {
                NetworkInterface.getByName(interfaceName)?.hardwareAddress
            }.getOrNull() ?: return@forEach

            if (hardwareAddress.size == 6) {
                return hardwareAddress.joinToString(":") { byte -> "%02X".format(byte.toInt() and 0xFF) }
            }
        }

        val directHardwareAddress = runCatching {
            NetworkInterface.getByInetAddress(targetAddress)?.hardwareAddress
        }.getOrNull()
        if (directHardwareAddress?.size == 6) {
            return directHardwareAddress.joinToString(":") { byte -> "%02X".format(byte.toInt() and 0xFF) }
        }

        return null
    }

    private fun LinkProperties.hasAddress(targetAddress: InetAddress): Boolean {
        return linkAddresses.any { it.address == targetAddress }
    }

    private fun derivePseudoMac(localAddress: String): String {
        val digest = MessageDigest.getInstance("SHA-256").digest(localAddress.toByteArray())
        val bytes = digest.copyOfRange(0, 6)
        bytes[0] = ((bytes[0].toInt() and 0xFE) or 0x02).toByte()
        return bytes.joinToString(":") { byte -> "%02X".format(byte.toInt() and 0xFF) }
    }

    private fun startBaseForeground() {
        startForeground(
            NOTIFICATION_ID,
            buildNotification("Starting..."),
            ServiceInfo.FOREGROUND_SERVICE_TYPE_SPECIAL_USE
        )
    }

    private fun elevateForMediaProjection() {
        startForeground(
            NOTIFICATION_ID,
            buildNotification("Preparing screen capture"),
            ServiceInfo.FOREGROUND_SERVICE_TYPE_SPECIAL_USE or
                ServiceInfo.FOREGROUND_SERVICE_TYPE_MEDIA_PROJECTION
        )
    }

    private fun updateNotification(text: String) {
        val nm = getSystemService(NOTIFICATION_SERVICE) as NotificationManager
        nm.notify(NOTIFICATION_ID, buildNotification(text))
    }

    private fun buildNotification(text: String): android.app.Notification {
        val intent = Intent(this, MainActivity::class.java).apply {
            flags = Intent.FLAG_ACTIVITY_SINGLE_TOP
        }
        val pendingIntent = PendingIntent.getActivity(
            this, 0, intent,
            PendingIntent.FLAG_UPDATE_CURRENT or PendingIntent.FLAG_IMMUTABLE
        )
        return NotificationCompat.Builder(this, CHANNEL_ID)
            .setContentTitle("Sunshine")
            .setContentText(text)
            .setSmallIcon(android.R.drawable.ic_menu_share)
            .setContentIntent(pendingIntent)
            .setOngoing(true)
            .build()
    }

    private fun createNotificationChannel() {
        val channel = NotificationChannel(
            CHANNEL_ID,
            "Sunshine Service",
            NotificationManager.IMPORTANCE_LOW
        ).apply {
            description = "Sunshine game streaming server"
        }
        val nm = getSystemService(Context.NOTIFICATION_SERVICE) as NotificationManager
        nm.createNotificationChannel(channel)
    }
}

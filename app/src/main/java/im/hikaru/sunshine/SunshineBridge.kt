package im.hikaru.sunshine

import org.json.JSONObject

/**
 * JNI bridge to the native Sunshine engine (libsunshine.so).
 *
 * All native methods must be called from a background thread,
 * except nativeIsRunning() which is safe to call anywhere.
 */
class SunshineBridge {
    companion object {
        init {
            System.loadLibrary("sunshine")
        }

        const val ERROR_NONE = 0
        const val ERROR_MKDIR_FAILED = -1
        const val ERROR_CONFIG_PARSE = -2
        const val ERROR_LOG_INIT = -3
        const val ERROR_HTTP_INIT = -4
    }

    external fun nativeStart(appdataPath: String, hostName: String): Int
    external fun nativeStop()
    external fun nativeIsRunning(): Boolean

    /** Register a callback that fires when a Moonlight client requests pairing. */
    external fun nativeSetPairingCallback(callback: PairingCallback?)

    /** Submit the user-entered PIN to complete pairing. Returns true on success. */
    external fun nativeSubmitPin(pin: String): Boolean

    /** Register a callback for video capture start/stop events from the stream layer. */
    external fun nativeSetCaptureCallback(callback: CaptureCallback?)

    /** Register a callback used to resolve a network identifier for a local IP. */
    external fun nativeSetNetworkInfoCallback(callback: NetworkInfoCallback?)

    /** Push an encoded video frame (H.264/HEVC) from MediaCodec into the stream pipeline. */
    external fun nativePushVideoFrame(data: ByteArray, isKeyFrame: Boolean)

    /**
     * Get all server info needed for mDNS registration in a single JNI call.
     * Returns JSON with: port, hostname, maxBitrateKbps, hevcMode, av1Mode
     */
    external fun nativeGetServerInfo(): String

    /** Parse nativeGetServerInfo() JSON into a typed object. */
    fun getServerInfo(): ServerInfo {
        return ServerInfo.fromJson(JSONObject(nativeGetServerInfo()))
    }
}

/** Server info for mDNS registration. */
data class ServerInfo(
    val port: Int,
    val hostname: String,
    val maxBitrateKbps: Int,
    val hevcMode: Int,
    val av1Mode: Int
) {
    companion object {
        fun fromJson(json: JSONObject): ServerInfo {
            return ServerInfo(
                port = json.getInt("port"),
                hostname = json.getString("hostname"),
                maxBitrateKbps = json.getInt("maxBitrateKbps"),
                hevcMode = json.getInt("hevcMode"),
                av1Mode = json.getInt("av1Mode")
            )
        }
    }
}

/** Interface for receiving pairing request notifications from native code. */
interface PairingCallback {
    fun onPairingRequest()
}

/** Interface for receiving video capture start/stop events from native code. */
interface CaptureCallback {
    fun onCapturePermissionRequest(): Boolean
    fun onCaptureStart(width: Int, height: Int, framerate: Int, bitrate: Int, codec: Int)
    fun onCaptureStop()
}

/** Interface for resolving a local network identifier for Sunshine's server info response. */
interface NetworkInfoCallback {
    fun getNetworkIdentifier(localAddress: String): String
}

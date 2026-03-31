package im.hikaru.sunshine

import android.content.Context
import android.hardware.display.DisplayManager
import android.hardware.display.VirtualDisplay
import android.media.MediaCodec
import android.media.MediaCodecInfo
import android.media.MediaFormat
import android.media.projection.MediaProjection
import android.os.Build
import android.os.Handler
import android.os.Looper
import android.util.Log
import android.view.Surface

/**
 * Manages screen capture pipeline: MediaProjection → VirtualDisplay → MediaCodec → frame output.
 *
 * Lifecycle:
 *   1. setMediaProjection() — called once after user grants permission
 *   2. start() — called when a Moonlight client connects (via CaptureCallback)
 *   3. Frames flow out via onFrame callback → SunshineBridge.nativePushVideoFrame()
 *   4. stop() — called when session ends or service stops
 *   5. release() — called when service is destroyed
 */
class CaptureManager(private val context: Context) {

    interface FrameCallback {
        fun onFrame(data: ByteArray, isKeyFrame: Boolean)
    }

    var frameCallback: FrameCallback? = null

    private var mediaProjection: MediaProjection? = null
    private var virtualDisplay: VirtualDisplay? = null
    private var mediaCodec: MediaCodec? = null
    private var encoderSurface: Surface? = null
    private var codecConfigData: ByteArray? = null
    private var outputThread: Thread? = null
    private var frameCount = 0L
    private val projectionCallbackHandler = Handler(Looper.getMainLooper())
    private val projectionCallback = object : MediaProjection.Callback() {
        override fun onStop() {
            Log.i(TAG, "MediaProjection stopped by system")
            stop()
            mediaProjection = null
        }
    }
    @Volatile
    private var projectionCallbackRegistered = false
    @Volatile
    private var running = false

    fun setMediaProjection(projection: MediaProjection) {
        unregisterProjectionCallback()
        mediaProjection?.stop()
        mediaProjection = projection
        projection.registerCallback(projectionCallback, projectionCallbackHandler)
        projectionCallbackRegistered = true
    }

    fun hasMediaProjection(): Boolean = mediaProjection != null

    fun start(width: Int, height: Int, framerate: Int, bitrate: Int, codec: Int): Boolean {
        val projection = mediaProjection
        if (projection == null) {
            Log.w(TAG, "Capture start requested before MediaProjection authorization")
            return false
        }
        if (!projectionCallbackRegistered) {
            Log.w(TAG, "Capture start requested before MediaProjection callback registration")
            return false
        }

        stop()

        val mimeType = when (codec) {
            1 -> MediaFormat.MIMETYPE_VIDEO_HEVC
            else -> MediaFormat.MIMETYPE_VIDEO_AVC
        }

        val format = MediaFormat.createVideoFormat(mimeType, width, height).apply {
            setInteger(MediaFormat.KEY_COLOR_FORMAT,
                MediaCodecInfo.CodecCapabilities.COLOR_FormatSurface)
            setInteger(MediaFormat.KEY_BIT_RATE, bitrate * 1000)
            setInteger(MediaFormat.KEY_FRAME_RATE, framerate)
            setInteger(MediaFormat.KEY_I_FRAME_INTERVAL, 2)
            if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.R) {
                setInteger(MediaFormat.KEY_LOW_LATENCY, 1)
            }
        }

        val encoder = MediaCodec.createEncoderByType(mimeType)
        encoder.configure(format, null, null, MediaCodec.CONFIGURE_FLAG_ENCODE)
        encoderSurface = encoder.createInputSurface()
        encoder.start()
        mediaCodec = encoder
        codecConfigData = null
        frameCount = 0
        running = true

        virtualDisplay = projection.createVirtualDisplay(
            "Sunshine",
            width, height, 320,
            DisplayManager.VIRTUAL_DISPLAY_FLAG_AUTO_MIRROR,
            encoderSurface, null, null
        )

        outputThread = Thread({
            pumpOutput(encoder)
        }, "CaptureOutput").apply {
            isDaemon = true
            start()
        }

        Log.i(TAG, "Capture started: ${width}x${height} @ ${framerate}fps, ${bitrate}kbps, $mimeType")
        return true
    }

    private fun pumpOutput(encoder: MediaCodec) {
        val bufferInfo = MediaCodec.BufferInfo()
        Log.d(TAG, "Output pump entered running=$running")

        while (running) {
            val outputIndex = try {
                encoder.dequeueOutputBuffer(bufferInfo, 10_000)
            } catch (e: Exception) {
                Log.e(TAG, "MediaCodec error while dequeuing output", e)
                break
            }

            when {
                outputIndex >= 0 -> {
                    val outputBuffer = encoder.getOutputBuffer(outputIndex)
                    if (outputBuffer == null) {
                        Log.w(TAG, "Output buffer $outputIndex was null")
                        continue
                    }

                    if (bufferInfo.flags and MediaCodec.BUFFER_FLAG_CODEC_CONFIG != 0) {
                        outputBuffer.position(bufferInfo.offset)
                        outputBuffer.limit(bufferInfo.offset + bufferInfo.size)
                        codecConfigData = ByteArray(bufferInfo.size)
                        outputBuffer.get(codecConfigData!!)
                        Log.d(TAG, "Received codec config bytes=${bufferInfo.size}")
                        encoder.releaseOutputBuffer(outputIndex, false)
                        continue
                    }

                    if (bufferInfo.size > 0) {
                        val frameData = ByteArray(bufferInfo.size)
                        outputBuffer.position(bufferInfo.offset)
                        outputBuffer.limit(bufferInfo.offset + bufferInfo.size)
                        outputBuffer.get(frameData)
                        val isKeyFrame = bufferInfo.flags and MediaCodec.BUFFER_FLAG_KEY_FRAME != 0

                        val finalData = if (isKeyFrame && codecConfigData != null) {
                            codecConfigData!! + frameData
                        } else {
                            frameData
                        }

                        frameCount += 1
                        if (frameCount <= 5L || isKeyFrame) {
                            Log.d(
                                TAG,
                                "Encoded frame #$frameCount bytes=${finalData.size} rawBytes=${bufferInfo.size} key=$isKeyFrame flags=${bufferInfo.flags} ptsUs=${bufferInfo.presentationTimeUs}"
                            )
                        }
                        frameCallback?.onFrame(finalData, isKeyFrame)
                    } else {
                        Log.d(TAG, "Ignoring empty output buffer flags=${bufferInfo.flags} ptsUs=${bufferInfo.presentationTimeUs}")
                    }

                    encoder.releaseOutputBuffer(outputIndex, false)

                    if (bufferInfo.flags and MediaCodec.BUFFER_FLAG_END_OF_STREAM != 0) {
                        Log.i(TAG, "Output pump reached end of stream")
                        break
                    }
                }
                outputIndex == MediaCodec.INFO_OUTPUT_FORMAT_CHANGED -> {
                    Log.d(TAG, "Output format changed: ${encoder.outputFormat}")
                }
                outputIndex == MediaCodec.INFO_TRY_AGAIN_LATER -> {
                    Log.v(TAG, "No encoder output available yet")
                }
                else -> {
                    Log.d(TAG, "Unexpected output index=$outputIndex")
                }
            }
        }

        Log.d(TAG, "Output pump exited running=$running frameCount=$frameCount")
    }

    fun stop() {
        Log.d(TAG, "Capture stop requested running=$running thread=${Thread.currentThread().name}")
        running = false
        outputThread?.join(5000)
        outputThread = null

        virtualDisplay?.release()
        virtualDisplay = null

        try {
            mediaCodec?.stop()
        } catch (e: Exception) {
            Log.w(TAG, "MediaCodec stop failed", e)
        }
        mediaCodec?.release()
        mediaCodec = null

        encoderSurface?.release()
        encoderSurface = null
        codecConfigData = null

        Log.i(TAG, "Capture stopped frameCount=$frameCount")
    }

    fun release() {
        stop()
        unregisterProjectionCallback()
        mediaProjection?.stop()
        mediaProjection = null
    }

    private fun unregisterProjectionCallback() {
        val projection = mediaProjection ?: run {
            projectionCallbackRegistered = false
            return
        }
        if (projectionCallbackRegistered) {
            try {
                projection.unregisterCallback(projectionCallback)
            } catch (_: Exception) {}
        }
        projectionCallbackRegistered = false
    }

    companion object {
        private const val TAG = "CaptureManager"
    }
}

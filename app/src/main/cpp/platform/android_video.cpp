/**
 * Android video capture — replaces upstream video.cpp.
 *
 * Android uses MediaCodec for zero-copy hardware encoding instead of FFmpeg.
 * video::capture() signals Kotlin to start MediaProjection + MediaCodec,
 * then receives encoded frames back via JNI and pushes them into
 * mail::video_packets for the broadcast layer to consume.
 */

#include "video.h"
#include "logging.h"
#include "thread_safe.h"
#include "config.h"
#include "globals.h"

#include <thread>
#include <atomic>
#include <mutex>

namespace video {

// Session channel_data pointer — stored by capture(), used by push_encoded_frame_auto().
static void *g_channel_data = nullptr;

// Callback set from sunshine.cpp (JNI) to signal Kotlin.
// When non-null, the video capture thread calls it when a stream starts.
// The callback receives (width, height, framerate, bitrate, codec_index).
typedef void (*capture_start_fn)(int width, int height, int framerate, int bitrate, int codec);
static capture_start_fn g_capture_start = nullptr;

// Callback to signal Kotlin to stop capture.
typedef void (*capture_stop_fn)();
static capture_stop_fn g_capture_stop = nullptr;

// Called from sunshine.cpp (JNI) to register callbacks.
void set_capture_callbacks(capture_start_fn start_fn, capture_stop_fn stop_fn) {
  g_capture_start = start_fn;
  g_capture_stop = stop_fn;
}

// Global variables referenced by upstream code (already defined in fake_video_globals.cpp)
extern int active_hevc_mode;
extern int active_av1_mode;
extern bool last_encoder_probe_supported_ref_frames_invalidation;
extern std::array<bool, 3> last_encoder_probe_supported_yuv444_for_codec;

int probe_encoders() {
  // Android always supports H.264 via MediaCodec
  BOOST_LOG(info) << "Android: video encoder probe (MediaCodec H.264/HEVC)";

  // Set global state to indicate H.264 is available
  active_hevc_mode = 0;
  active_av1_mode = 0;
  return 0;
}

void capture(safe::mail_t session_mail, config_t config, void *channel_data) {
  g_channel_data = channel_data;

  BOOST_LOG(info) << "Android: video capture starting ("
                << config.width << "x" << config.height
                << " @ " << config.framerate << "fps, "
                << config.bitrate << "kbps, codec=" << config.videoFormat << ")";

  // Signal Kotlin to start MediaProjection + MediaCodec
  if (g_capture_start) {
    BOOST_LOG(debug) << "Android: invoking capture start callback";
    g_capture_start(config.width, config.height, config.framerate, config.bitrate, config.videoFormat);
    BOOST_LOG(debug) << "Android: capture start callback returned";
  } else {
    BOOST_LOG(error) << "Android: capture start callback missing";
  }

  // Wait for shutdown signal
  auto shutdown_event = session_mail->event<bool>(mail::shutdown);
  BOOST_LOG(debug) << "Android: waiting for session shutdown event";
  shutdown_event->view();
  BOOST_LOG(debug) << "Android: session shutdown event observed";

  // Signal Kotlin to stop capture
  if (g_capture_stop) {
    BOOST_LOG(debug) << "Android: invoking capture stop callback";
    g_capture_stop();
    BOOST_LOG(debug) << "Android: capture stop callback returned";
  } else {
    BOOST_LOG(debug) << "Android: capture stop callback missing";
  }

  g_channel_data = nullptr;
  BOOST_LOG(info) << "Android: video capture stopped";
}

// Push encoded frame from Kotlin MediaCodec into mail::video_packets.
// Called from JNI (sunshine.cpp) on a background thread.
void push_encoded_frame(
    std::vector<uint8_t> &&frame_data,
    int64_t frame_index,
    bool idr,
    void *channel_data,
    std::vector<video::packet_raw_t::replace_t> *replacements
) {
  if (!channel_data) {
    BOOST_LOG(error) << "Android: encoded frame dropped because channel_data is null";
    return;
  }

  auto packets = mail::man->queue<packet_t>(mail::video_packets);

  auto pkt = std::make_unique<packet_raw_generic>(
      std::move(frame_data), frame_index, idr);
  pkt->channel_data = channel_data;
  pkt->replacements = replacements;

  packets->raise(std::move(pkt));
}

// Wrapper for JNI — uses stored g_channel_data so callers don't need the session pointer.
void push_encoded_frame_auto(
    std::vector<uint8_t> &&frame_data,
    int64_t frame_index,
    bool idr
) {
  push_encoded_frame(std::move(frame_data), frame_index, idr, g_channel_data, nullptr);
}

}  // namespace video

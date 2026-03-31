/**
 * Android audio capture — replaces upstream audio.cpp.
 *
 * TODO: Implement AAudio/AudioRecord-based audio capture with Opus encoding.
 * For now, audio is stubbed out.
 */

#include "audio.h"
#include "logging.h"
#include "globals.h"
#include "platform/common.h"

namespace audio {

opus_stream_config_t stream_configs[MAX_STREAM_CONFIG] = {
  // STEREO
  { 48000, 2, 1, 1, platf::speaker::map_stereo, 96000 },
  // HIGH_STEREO
  { 48000, 2, 1, 1, platf::speaker::map_stereo, 128000 },
  // SURROUND51
  { 48000, 6, 4, 2, platf::speaker::map_surround51, 256000 },
  // HIGH_SURROUND51
  { 48000, 6, 4, 2, platf::speaker::map_surround51, 448000 },
  // SURROUND71
  { 48000, 8, 6, 2, platf::speaker::map_surround71, 450000 },
  // HIGH_SURROUND71
  { 48000, 8, 6, 2, platf::speaker::map_surround71, 768000 },
};

void capture(safe::mail_t session_mail, config_t config, void *channel_data) {
  // TODO: implement AudioRecord → Opus encoding → push to mail::audio_packets
  auto shutdown_event = session_mail->event<bool>(mail::shutdown);
  shutdown_event->view();
}

audio_ctx_ref_t get_audio_ctx_ref() {
  return {};
}

bool is_audio_ctx_sink_available(const audio_ctx_t &ctx) {
  return false;
}

}  // namespace audio

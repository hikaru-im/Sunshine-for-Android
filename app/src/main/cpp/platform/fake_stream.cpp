/**
 * Fake stream session stubs — defines stream::session functions and audio::stream_configs.
 * stream.cpp and audio.cpp are excluded (Android uses MediaCodec/AAudio paths),
 * but nvhttp.cpp and rtsp.cpp reference these symbols.
 */

#include "rtsp.h"
#include "stream.h"

namespace stream {
namespace session {

// session_t is forward-declared; we never dereference it in stubs.
// alloc returns nullptr — callers should check before use.
std::shared_ptr<session_t> alloc(config_t &, rtsp_stream::launch_session_t &) {
  return nullptr;
}

int start(session_t &, const std::string &) {
  return 0;
}

void stop(session_t &) {
}

void join(session_t &) {
}

state_e state(session_t &) {
  return state_e::STOPPED;
}

}  // namespace session
}  // namespace stream

namespace audio {

// MAX_STREAM_CONFIG = 7 (STEREO through HIGH_SURROUND71)
opus_stream_config_t stream_configs[MAX_STREAM_CONFIG] = {};

}  // namespace audio

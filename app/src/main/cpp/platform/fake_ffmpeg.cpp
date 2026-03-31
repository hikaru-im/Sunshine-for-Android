/**
 * Fake FFmpeg 实现 — stub functions for Android.
 * Android 不使用 FFmpeg（走 MediaCodec 零拷贝路径），
 * 只需要提供符号让 video.h 和 stream.cpp 编译通过。
 */

#include <cstdarg>
#include <cstring>
#include <cstdlib>

#include "libavcodec/avcodec.h"
#include "libswscale/swscale.h"

extern "C" {

void av_log_set_level(int level) {
  // No-op
}

void av_log_set_callback(void (*callback)(void *, int, const char *, va_list)) {
  // No-op
}

int av_log_format_line(void *ptr, int level, const char *fmt, va_list vl,
                       char *line, int line_size, int *print_prefix) {
  if (line && line_size > 0) {
    line[0] = '\0';
  }
  if (print_prefix) {
    *print_prefix = 1;
  }
  return 0;
}

// Needed by video.h packet_raw_avcodec (inline constructor/destructor)
AVPacket *av_packet_alloc(void) {
  auto *pkt = (AVPacket *)calloc(1, sizeof(AVPacket));
  return pkt;
}

void av_packet_free(AVPacket **pkt) {
  if (*pkt) {
    free(*pkt);
    *pkt = nullptr;
  }
}

// Needed by video.h framerateX100_to_rational
AVRational av_d2q(double d, int max) {
  return {0, 1};
}

}  // extern "C"

// Needed by video.h (SwsContext typedef)
void sws_freeContext(void *ctx) {
  // No-op
}

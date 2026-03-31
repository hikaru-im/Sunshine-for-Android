/**
 * Fake libavcodec/avcodec.h — stub header to remove FFmpeg dependency on Android.
 * Only defines the types and symbols that video.h directly uses.
 * No compiled code instantiates packet_raw_avcodec (video.cpp is excluded),
 * but the compiler still parses the inline bodies, so AVPacket needs a complete definition.
 */
#pragma once

#include <stdint.h>
#include <stddef.h>

// Forward declarations (also forward-declared in common.h lines 35-39)
struct AVCodecContext;
struct AVFrame;
struct AVBufferRef;
struct AVHWFramesContext;
struct AVDictionary;

// AVPacket — complete type needed by packet_raw_avcodec inline methods in video.h
// video.h line 18 already forward-declares: struct AVPacket;
struct AVPacket {
    int flags;
    int64_t pts;
    uint8_t *data;
    int size;
};

// Enum types used by encoder_platform_formats_avcodec in video.h
typedef int AVHWDeviceType;
typedef int AVPixelFormat;

#define AV_PKT_FLAG_KEY 1

// AVRational — used by video.h::framerateX100_to_rational
struct AVRational {
    int num;
    int den;
};

// Function declarations
#ifdef __cplusplus
extern "C" {
#endif

AVPacket *av_packet_alloc(void);
void av_packet_free(AVPacket **pkt);
struct AVRational av_d2q(double d, int max);

#ifdef __cplusplus
}
#endif

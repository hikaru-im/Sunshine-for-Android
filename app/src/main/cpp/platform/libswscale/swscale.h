/**
 * Fake libswscale/swscale.h — stub header to remove FFmpeg dependency on Android.
 * Only declares SwsContext and sws_freeContext used by video.h.
 */
#pragma once

struct SwsContext;

#ifdef __cplusplus
extern "C" {
#endif

void sws_freeContext(struct SwsContext *ctx);

#ifdef __cplusplus
}
#endif

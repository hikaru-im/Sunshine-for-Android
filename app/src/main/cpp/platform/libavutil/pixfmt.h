/**
 * Fake libavutil/pixfmt.h — stub header to remove FFmpeg dependency on Android.
 * Only defines the enum types that video_colorspace.h's avcodec_colorspace_t uses.
 * No compiled code reads/writes the actual enum values (video_colorspace.cpp is excluded),
 * so typedef to int is sufficient.
 */
#pragma once

typedef int AVColorPrimaries;
typedef int AVColorTransferCharacteristic;
typedef int AVColorSpace;
typedef int AVColorRange;

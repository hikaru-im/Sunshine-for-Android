/**
 * Fake libavutil/log.h — stub header to remove FFmpeg dependency on Android.
 * Only defines the types, constants, and function declarations that logging.cpp uses.
 */
#pragma once

#include <cstdarg>
#include <cstddef>

// AV_LOG level constants
#define AV_LOG_QUIET    -8
#define AV_LOG_PANIC     0
#define AV_LOG_FATAL     8
#define AV_LOG_ERROR    16
#define AV_LOG_WARNING  24
#define AV_LOG_INFO     32
#define AV_LOG_VERBOSE  40
#define AV_LOG_DEBUG    48
#define AV_LOG_TRACE    56

#ifdef __cplusplus
extern "C" {
#endif

void av_log_set_level(int level);
void av_log_set_callback(void (*callback)(void *, int, const char *, va_list));
int av_log_format_line(void *ptr, int level, const char *fmt, va_list vl,
                       char *line, int line_size, int *print_prefix);

#ifdef __cplusplus
}
#endif

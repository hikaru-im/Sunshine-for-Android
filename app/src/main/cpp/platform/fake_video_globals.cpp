/**
 * Fake video 全局变量 stub — 定义 video.h 中声明但 video.cpp 未编译的符号。
 * video.cpp 被排除（Android 走 MediaCodec 路径），但 nvhttp.cpp 和 rtsp.cpp
 * 引用了这些 extern 变量和函数。
 */

#include "video.h"
#include <array>

namespace video {

// 编码器模式：Android 暂时只支持 H.264
int active_hevc_mode = 1;
int active_av1_mode = 1;

// 编码器探测结果（video.cpp 中由 probe_encoders() 设置）
bool last_encoder_probe_supported_ref_frames_invalidation = false;
std::array<bool, 3> last_encoder_probe_supported_yuv444_for_codec = {false, false, false};

// probe_encoders() 现在由 android_video.cpp 提供真实实现

}  // namespace video

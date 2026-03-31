/**
 * Fake display_device 实现 — stub functions for Android.
 * Android 不需要 display device 配置（分辨率/刷新率切换），
 * 所有函数都是 no-op。
 */

#include "platform/common.h"
#include "display_device.h"

#include <filesystem>
#include <variant>

// display_device.h 的声明在 SUNSHINE_SRC 里，实现必须匹配
namespace display_device {

std::unique_ptr<platf::deinit_t> init(const std::filesystem::path &, const config::video_t &) {
  class noop_deinit : public platf::deinit_t {};
  return std::make_unique<noop_deinit>();
}

std::string map_output_name(const std::string &) {
  return {};
}

void configure_display(const config::video_t &, const rtsp_stream::launch_session_t &) {
  // No-op: Android doesn't support display configuration
}

void configure_display(const SingleDisplayConfiguration &) {
  // No-op
}

void revert_configuration() {
  // No-op
}

bool reset_persistence() {
  return false;
}

EnumeratedDeviceList enumerate_devices() {
  return {};
}

std::variant<failed_to_parse_tag_t, configuration_disabled_tag_t, SingleDisplayConfiguration>
parse_configuration(const config::video_t &, const rtsp_stream::launch_session_t &) {
  return configuration_disabled_tag_t {};
}

}  // namespace display_device

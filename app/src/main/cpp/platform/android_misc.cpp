/**
 * Android platform implementation for Sunshine.
 *
 * Provides all platf:: functions declared in platform/common.h.
 * Stubs for features not yet implemented are marked with TODO.
 */

#include "platform/common.h"

#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <netdb.h>
#include <unistd.h>
#include <pthread.h>
#include <sys/resource.h>

#include <boost/asio.hpp>
#include <boost/filesystem.hpp>

// Global state set from Java via JNI
static std::filesystem::path g_appdata_path;
static std::string g_host_name = "Android";
static std::function<void()> g_pairing_request_callback;
static std::function<bool()> g_capture_permission_request_callback;

// Called from sunshine.cpp (JNI) before any upstream init.
// Must be set before config::parse, logging::init, etc.
extern "C" void android_set_appdata_path(const char *path) {
  g_appdata_path = std::filesystem::path(path);
}

extern "C" void android_set_host_name(const char *name) {
  g_host_name = std::string(name);
}

std::string android_get_network_identifier(const std::string &address);

namespace platf {

// ==================== Init / OS ====================

std::unique_ptr<deinit_t> init() {
  class android_deinit : public deinit_t {};
  return std::make_unique<android_deinit>();
}

std::filesystem::path appdata() {
  return g_appdata_path;
}

std::string get_host_name() {
  return g_host_name;
}

void set_pairing_request_callback(std::function<void()> callback) {
  g_pairing_request_callback = std::move(callback);
}

void set_capture_permission_request_callback(std::function<bool()> callback) {
  g_capture_permission_request_callback = std::move(callback);
}

void notify_pairing_request() {
  if (g_pairing_request_callback) {
    g_pairing_request_callback();
  }
}

bool request_capture_permission() {
  if (!g_capture_permission_request_callback) {
    return true;
  }
  return g_capture_permission_request_callback();
}

void restart() {
  // TODO: restart via Android AlarmManager
}

int set_env(const std::string &name, const std::string &value) {
  return setenv(name.c_str(), value.c_str(), 1);
}

int unset_env(const std::string &name) {
  return unsetenv(name.c_str());
}

// ==================== Display (stubs) ====================

std::shared_ptr<display_t> display(mem_type_e hwdevice_type, const std::string &display_name, const video::config_t &config) {
  // TODO: implement MediaProjection screen capture
  return nullptr;
}

std::vector<std::string> display_names(mem_type_e hwdevice_type) {
  return {};
}

bool needs_encoder_reenumeration() {
  return true;
}

// ==================== Audio (stubs) ====================

std::unique_ptr<audio_control_t> audio_control() {
  // TODO: implement AudioRecord-based audio capture
  return nullptr;
}

// ==================== Process ====================

boost::process::v1::child run_command(bool elevated, bool interactive, const std::string &cmd, boost::filesystem::path &working_dir, const boost::process::v1::environment &env, FILE *file, std::error_code &ec, boost::process::v1::group *group) {
  // Android does not support desktop-style process launching
  ec = std::make_error_code(std::errc::function_not_supported);
  return {};
}

bool request_process_group_exit(std::uintptr_t native_handle) {
  return false;
}

bool process_group_running(std::uintptr_t native_handle) {
  return false;
}

// ==================== Threading ====================

void adjust_thread_priority(thread_priority_e priority) {
  int nice_val = 0;
  switch (priority) {
    case thread_priority_e::low: nice_val = 10; break;
    case thread_priority_e::normal: nice_val = 0; break;
    case thread_priority_e::high: nice_val = -5; break;
    case thread_priority_e::critical: nice_val = -10; break;
  }
  setpriority(PRIO_PROCESS, 0, nice_val);
}

void set_thread_name(const std::string &name) {
  // pthread_setname_np truncates to 15 chars on Linux/Android
  pthread_setname_np(pthread_self(), name.c_str());
}

// ==================== Mouse Keys ====================

void enable_mouse_keys() {
  // Not applicable on Android
}

// ==================== Streaming Lifecycle ====================

void streaming_will_start() {
  // TODO: acquire PARTIAL_WAKE_LOCK via JNI
  BOOST_LOG(info) << "Android: streaming will start";
}

void streaming_will_stop() {
  // TODO: release PARTIAL_WAKE_LOCK via JNI
  BOOST_LOG(info) << "Android: streaming will stop";
}

// ==================== Networking ====================

std::string get_mac_address(const std::string_view &address) {
  auto identifier = android_get_network_identifier(std::string(address));
  if (!identifier.empty()) {
    return identifier;
  }

  return "00:00:00:00:00:00";
}

std::string from_sockaddr(const sockaddr *const addr) {
  char buf[INET6_ADDRSTRLEN];
  auto *addr_in = (const sockaddr_in *)addr;
  inet_ntop(addr_in->sin_family, &addr_in->sin_addr, buf, sizeof(buf));
  return buf;
}

std::pair<std::uint16_t, std::string> from_sockaddr_ex(const sockaddr *const addr) {
  auto *addr_in = (const sockaddr_in *)addr;
  char buf[INET6_ADDRSTRLEN];
  inet_ntop(addr_in->sin_family, &addr_in->sin_addr, buf, sizeof(buf));
  return {ntohs(addr_in->sin_port), buf};
}

bool send(send_info_t &send_info) {
  auto sockfd = send_info.native_socket;

  // Convert boost::asio::ip::address to sockaddr (same pattern as Linux/macOS)
  struct sockaddr_in taddr_v4 = {};
  struct sockaddr_in6 taddr_v6 = {};
  struct sockaddr *target;
  socklen_t target_len;

  if (send_info.target_address.is_v6()) {
    auto addr = send_info.target_address.to_v6();
    taddr_v6.sin6_family = AF_INET6;
    taddr_v6.sin6_port = htons(send_info.target_port);
    auto addr_bytes = addr.to_bytes();
    memcpy(&taddr_v6.sin6_addr, addr_bytes.data(), sizeof(taddr_v6.sin6_addr));
    target = (struct sockaddr *)&taddr_v6;
    target_len = sizeof(taddr_v6);
  } else {
    auto addr = send_info.target_address.to_v4();
    taddr_v4.sin_family = AF_INET;
    taddr_v4.sin_port = htons(send_info.target_port);
    auto addr_bytes = addr.to_bytes();
    memcpy(&taddr_v4.sin_addr, addr_bytes.data(), sizeof(taddr_v4.sin_addr));
    target = (struct sockaddr *)&taddr_v4;
    target_len = sizeof(taddr_v4);
  }

  struct iovec iov[2] {};
  iov[0].iov_base = const_cast<char *>(send_info.header);
  iov[0].iov_len = send_info.header_size;
  iov[1].iov_base = const_cast<char *>(send_info.payload);
  iov[1].iov_len = send_info.payload_size;

  struct msghdr msg {};
  msg.msg_name = target;
  msg.msg_namelen = target_len;
  msg.msg_iov = iov;
  msg.msg_iovlen = 2;

  return sendmsg(sockfd, &msg, 0) >= 0;
}

bool send_batch(batched_send_info_t &send_info) {
  auto sockfd = send_info.native_socket;

  // Convert boost::asio::ip::address to sockaddr
  struct sockaddr_in taddr_v4 = {};
  struct sockaddr_in6 taddr_v6 = {};
  struct sockaddr *target;
  socklen_t target_len;

  if (send_info.target_address.is_v6()) {
    auto addr = send_info.target_address.to_v6();
    taddr_v6.sin6_family = AF_INET6;
    taddr_v6.sin6_port = htons(send_info.target_port);
    auto addr_bytes = addr.to_bytes();
    memcpy(&taddr_v6.sin6_addr, addr_bytes.data(), sizeof(taddr_v6.sin6_addr));
    target = (struct sockaddr *)&taddr_v6;
    target_len = sizeof(taddr_v6);
  } else {
    auto addr = send_info.target_address.to_v4();
    taddr_v4.sin_family = AF_INET;
    taddr_v4.sin_port = htons(send_info.target_port);
    auto addr_bytes = addr.to_bytes();
    memcpy(&taddr_v4.sin_addr, addr_bytes.data(), sizeof(taddr_v4.sin_addr));
    target = (struct sockaddr *)&taddr_v4;
    target_len = sizeof(taddr_v4);
  }

  // Fallback: send each packet individually (sendmmsg may not be available on all Android versions)
  for (size_t i = 0; i < send_info.block_count; i++) {
    auto header_offset = (send_info.block_offset + i) * send_info.header_size;
    auto desc = send_info.buffer_for_payload_offset((send_info.block_offset + i) * send_info.payload_size);

    struct iovec iov[2] {};
    int iovlen = 0;

    if (send_info.headers) {
      iov[iovlen].iov_base = const_cast<char *>(&send_info.headers[header_offset]);
      iov[iovlen].iov_len = send_info.header_size;
      iovlen++;
    }

    if (desc.buffer && desc.size > 0) {
      iov[iovlen].iov_base = const_cast<char *>(desc.buffer);
      iov[iovlen].iov_len = std::min(desc.size, send_info.payload_size);
      iovlen++;
    }

    struct msghdr msg {};
    msg.msg_name = target;
    msg.msg_namelen = target_len;
    msg.msg_iov = iov;
    msg.msg_iovlen = iovlen;

    if (sendmsg(sockfd, &msg, 0) < 0) {
      return false;
    }
  }

  return true;
}

std::unique_ptr<deinit_t> enable_socket_qos(uintptr_t native_socket, boost::asio::ip::address &address, uint16_t port, qos_data_type_e data_type, bool dscp_tagging) {
  // Set DSCP/TOS on the socket
  int fd = (int)native_socket;
  int tos = data_type == qos_data_type_e::video ? 0x28 : 0x38;  // AF41 for video, AF31 for audio
  setsockopt(fd, IPPROTO_IP, IP_TOS, &tos, sizeof(tos));

  class noop_deinit : public deinit_t {};
  return std::make_unique<noop_deinit>();
}

// ==================== URL ====================

void open_url(const std::string &url) {
  // TODO: call Android Intent.ACTION_VIEW via JNI
  BOOST_LOG(warning) << "Android: open_url not implemented: " << url;
}

// ==================== Gamepad ====================

std::vector<supported_gamepad_t> &supported_gamepads(input_t *input) {
  static std::vector<supported_gamepad_t> gamepads;
  if (gamepads.empty()) {
    gamepads.push_back({"default", true, ""});
  }
  return gamepads;
}

// ==================== Capabilities ====================

platform_caps::caps_t get_capabilities() {
  return 0;
}

// ==================== mDNS ====================

namespace publish {
  [[nodiscard]] std::unique_ptr<deinit_t> start() {
    // TODO: use Android NsdManager via JNI
    BOOST_LOG(warning) << "Android: mDNS publish not implemented";
    class noop_deinit : public deinit_t {};
    return std::make_unique<noop_deinit>();
  }
}  // namespace publish

// ==================== Timer ====================

class android_high_precision_timer : public high_precision_timer {
public:
  void sleep_for(const std::chrono::nanoseconds &duration) override {
    std::this_thread::sleep_for(duration);
  }

  operator bool() override {
    return true;
  }
};

std::unique_ptr<high_precision_timer> create_high_precision_timer() {
  return std::make_unique<android_high_precision_timer>();
}

}  // namespace platf

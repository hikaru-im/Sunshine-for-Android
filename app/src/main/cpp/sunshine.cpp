/**
 * JNI bridge between Kotlin (Android) and the Sunshine C++ engine.
 *
 * Exposes native methods:
 *   nativeStart(appdataPath, hostName)  - initialise config, logging, HTTP/RTSP servers
 *   nativeStop()                        - signal shutdown and join all threads
 *   nativeIsRunning()                   - query current state
 *   nativeSetPairingCallback(callback)  - register callback for pairing requests
 *   nativeSubmitPin(pin)                - submit PIN from user to complete pairing
 *
 * Lifecycle is managed by the Kotlin ForegroundService.
 */

#include <jni.h>
#include <string>
#include <thread>
#include <atomic>
#include <filesystem>

#include <nlohmann/json.hpp>

// Upstream Sunshine headers
#include "confighttp.h"
#include "display_device.h"
#include "globals.h"
#include "httpcommon.h"
#include "logging.h"
#include "nvhttp.h"
#include "process.h"
#include "video.h"
#include "input.h"
#include "config.h"

extern "C" {
#include "rswrapper.h"
}

#include "platform/common.h"

using namespace std::literals;

// Forward declaration from android_video.cpp
namespace video {
void set_capture_callbacks(void (*start_fn)(int, int, int, int, int), void (*stop_fn)());
void push_encoded_frame_auto(std::vector<uint8_t> &&frame_data, int64_t frame_index, bool idr);
}

// ---------------------------------------------------------------------------
// JNI callback globals
// ---------------------------------------------------------------------------
static JavaVM *g_jvm = nullptr;
static jobject g_callback_obj = nullptr;       // global ref
static jmethodID g_callback_method = nullptr;  // onPairingRequest()

// Capture callback globals
static jobject g_capture_callback_obj = nullptr;    // global ref
static jmethodID g_capture_permission_request_method = nullptr;  // onCapturePermissionRequest()Z
static jmethodID g_capture_start_method = nullptr;  // onCaptureStart(IIIII)V
static jmethodID g_capture_stop_method = nullptr;   // onCaptureStop()V

// Network info callback globals
static jobject g_network_info_callback_obj = nullptr;  // global ref
static jmethodID g_network_identifier_method = nullptr;  // getNetworkIdentifier(Ljava/lang/String;)Ljava/lang/String;

// Frame counter for push_encoded_frame_auto
static std::atomic<int64_t> g_frame_index{0};

// Called from nvhttp.cpp on the HTTP thread when a client requests pairing.
static void on_pairing_request() {
  if (!g_jvm || !g_callback_obj || !g_callback_method) return;

  JNIEnv *env = nullptr;
  bool attached = false;

  // The HTTP thread is not a JNI thread — attach if needed.
  if (g_jvm->GetEnv(reinterpret_cast<void **>(&env), JNI_VERSION_1_6) != JNI_OK) {
    if (g_jvm->AttachCurrentThread(&env, nullptr) == JNI_OK) {
      attached = true;
    } else {
      return;
    }
  }

  env->CallVoidMethod(g_callback_obj, g_callback_method);

  if (attached) {
    g_jvm->DetachCurrentThread();
  }
}

// Helper: attach current thread to JVM, returns true if attached
static JNIEnv *get_jni_env(bool &attached) {
  attached = false;
  JNIEnv *env = nullptr;
  if (g_jvm->GetEnv(reinterpret_cast<void **>(&env), JNI_VERSION_1_6) != JNI_OK) {
    if (g_jvm->AttachCurrentThread(&env, nullptr) == JNI_OK) {
      attached = true;
    }
  }
  return env;
}

// Called from nvhttp.cpp on the HTTP thread before RTSP launch when screen capture permission is needed.
static bool on_capture_permission_request() {
  if (!g_jvm || !g_capture_callback_obj || !g_capture_permission_request_method) return false;

  bool attached = false;
  JNIEnv *env = get_jni_env(attached);
  if (!env) return false;

  jboolean granted = env->CallBooleanMethod(g_capture_callback_obj, g_capture_permission_request_method);

  if (attached) g_jvm->DetachCurrentThread();
  return granted == JNI_TRUE;
}

// Called from android_video.cpp on the video capture thread when stream starts.
static void on_capture_start(int width, int height, int framerate, int bitrate, int codec) {
  if (!g_jvm || !g_capture_callback_obj || !g_capture_start_method) return;

  bool attached = false;
  JNIEnv *env = get_jni_env(attached);
  if (!env) return;

  env->CallVoidMethod(g_capture_callback_obj, g_capture_start_method,
                      width, height, framerate, bitrate, codec);

  if (attached) g_jvm->DetachCurrentThread();
}

// Called from android_video.cpp on the video capture thread when stream stops.
static void on_capture_stop() {
  if (!g_jvm || !g_capture_callback_obj || !g_capture_stop_method) return;

  bool attached = false;
  JNIEnv *env = get_jni_env(attached);
  if (!env) return;

  env->CallVoidMethod(g_capture_callback_obj, g_capture_stop_method);

  if (attached) g_jvm->DetachCurrentThread();
}

std::string android_get_network_identifier(const std::string &address) {
  if (!g_jvm || !g_network_info_callback_obj || !g_network_identifier_method) {
    return {};
  }

  bool attached = false;
  JNIEnv *env = get_jni_env(attached);
  if (!env) return {};

  jstring j_address = env->NewStringUTF(address.c_str());
  jstring j_identifier = static_cast<jstring>(
      env->CallObjectMethod(g_network_info_callback_obj, g_network_identifier_method, j_address));
  env->DeleteLocalRef(j_address);

  std::string identifier;
  if (j_identifier) {
    const char *chars = env->GetStringUTFChars(j_identifier, nullptr);
    if (chars) {
      identifier = chars;
      env->ReleaseStringUTFChars(j_identifier, chars);
    }
    env->DeleteLocalRef(j_identifier);
  }

  if (attached) g_jvm->DetachCurrentThread();
  return identifier;
}

// ---------------------------------------------------------------------------
// State held for the duration of a running session
// ---------------------------------------------------------------------------
struct SunshineState {
  std::unique_ptr<logging::deinit_t> log_guard;
  std::unique_ptr<platf::deinit_t> display_guard;
  std::unique_ptr<platf::deinit_t> platf_guard;
  std::unique_ptr<platf::deinit_t> proc_guard;
  std::unique_ptr<platf::deinit_t> input_guard;
  std::unique_ptr<platf::deinit_t> mdns_guard;

  std::thread http_thread;
  std::thread config_thread;
  std::thread rtsp_thread;

  std::shared_ptr<safe::event_t<bool>> shutdown_event;

  std::atomic<bool> running{false};
};

static SunshineState g_state;

// Forward-declared in android_misc.cpp
extern "C" void android_set_appdata_path(const char *path);
extern "C" void android_set_host_name(const char *name);

// ---------------------------------------------------------------------------
// JNI exports  (package: im.hikaru.sunshine, class: SunshineBridge)
// ---------------------------------------------------------------------------
extern "C" {

JNIEXPORT jint JNICALL
Java_im_hikaru_sunshine_SunshineBridge_nativeStart(
    JNIEnv *env, jobject /* thiz */,
    jstring j_appdata_path, jstring j_host_name) {
  if (g_state.running.load()) {
    return 0;
  }

  // Store JavaVM for later callback use
  env->GetJavaVM(&g_jvm);

  // ---- 1. Set platform paths ----
  const char *appdata_cstr = env->GetStringUTFChars(j_appdata_path, nullptr);
  const char *host_cstr = env->GetStringUTFChars(j_host_name, nullptr);

  android_set_appdata_path(appdata_cstr);
  android_set_host_name(host_cstr);

  env->ReleaseStringUTFChars(j_appdata_path, appdata_cstr);
  env->ReleaseStringUTFChars(j_host_name, host_cstr);

  // ---- 2. Create appdata directory ----
  {
    std::error_code ec;
    std::filesystem::create_directories(platf::appdata(), ec);
    if (ec) {
      return -1;
    }
  }

  // ---- 3. Init mail system ----
  mail::man = std::make_shared<safe::mail_raw_t>();

  // ---- 4. Parse config ----
  {
    char argv0[] = "sunshine";
    char *argv[] = {argv0};
    if (config::parse(1, argv)) {
      return -2;
    }
  }

  // ---- 5. Init logging ----
  g_state.log_guard = logging::init(config::sunshine.min_log_level, config::sunshine.log_file);
  if (!g_state.log_guard) {
    return -3;
  }

  BOOST_LOG(info) << "Sunshine for Android starting...";

  // ---- 6. Display device init (stub) ----
  g_state.display_guard = display_device::init(
      platf::appdata() / "display_device.state", config::video);

  // ---- 7. Task pool ----
  task_pool.start(1);

  // ---- 8. Shutdown event ----
  g_state.shutdown_event = mail::man->event<bool>(mail::shutdown);

  // ---- 9. Refresh app list ----
  proc::refresh(config::stream.file_apps);

  // ---- 10. Platform / proc / RS / input / video init ----
  g_state.platf_guard = platf::init();
  g_state.proc_guard = proc::init();
  reed_solomon_init();
  g_state.input_guard = input::init();
  video::probe_encoders();

  // Register capture callbacks (JNI → Kotlin)
  video::set_capture_callbacks(on_capture_start, on_capture_stop);

  // ---- 11. HTTP init ----
  if (http::init()) {
    BOOST_LOG(fatal) << "HTTP interface failed to initialize";
    return -4;
  }

  // ---- 12. mDNS publish (stub) ----
  g_state.mdns_guard = platf::publish::start();

  // ---- 13. Start service threads ----
  g_state.http_thread   = std::thread {nvhttp::start};
  g_state.config_thread = std::thread {confighttp::start};
  g_state.rtsp_thread   = std::thread {rtsp_stream::start};

  g_state.running.store(true);
  BOOST_LOG(info) << "Sunshine for Android started successfully";
  return 0;
}

JNIEXPORT void JNICALL
Java_im_hikaru_sunshine_SunshineBridge_nativeStop(JNIEnv *env, jobject /* thiz */) {
  if (!g_state.running.load()) {
    return;
  }

  BOOST_LOG(info) << "Sunshine for Android stopping...";

  if (g_state.shutdown_event) {
    g_state.shutdown_event->raise(true);
  }

  if (g_state.http_thread.joinable())  g_state.http_thread.join();
  if (g_state.config_thread.joinable()) g_state.config_thread.join();
  if (g_state.rtsp_thread.joinable())  g_state.rtsp_thread.join();

  task_pool.stop();
  task_pool.join();

  g_state.mdns_guard.reset();
  g_state.input_guard.reset();
  g_state.proc_guard.reset();
  g_state.platf_guard.reset();
  g_state.display_guard.reset();
  g_state.log_guard.reset();

  // Clear pairing callback
  platf::set_pairing_request_callback({});
  if (g_callback_obj) {
    env->DeleteGlobalRef(g_callback_obj);
    g_callback_obj = nullptr;
  }
  g_callback_method = nullptr;

  // Clear capture callback
  platf::set_capture_permission_request_callback({});
  if (g_capture_callback_obj) {
    env->DeleteGlobalRef(g_capture_callback_obj);
    g_capture_callback_obj = nullptr;
  }
  g_capture_permission_request_method = nullptr;
  g_capture_start_method = nullptr;
  g_capture_stop_method = nullptr;

  // Clear network info callback
  if (g_network_info_callback_obj) {
    env->DeleteGlobalRef(g_network_info_callback_obj);
    g_network_info_callback_obj = nullptr;
  }
  g_network_identifier_method = nullptr;

  g_state.running.store(false);
  BOOST_LOG(info) << "Sunshine for Android stopped";
}

JNIEXPORT jboolean JNICALL
Java_im_hikaru_sunshine_SunshineBridge_nativeIsRunning(JNIEnv *env, jobject /* thiz */) {
  return g_state.running.load() ? JNI_TRUE : JNI_FALSE;
}

JNIEXPORT void JNICALL
Java_im_hikaru_sunshine_SunshineBridge_nativeSetPairingCallback(
    JNIEnv *env, jobject /* thiz */, jobject callback) {
  if (g_callback_obj) {
    env->DeleteGlobalRef(g_callback_obj);
  }

  if (callback) {
    g_callback_obj = env->NewGlobalRef(callback);
    auto cls = env->GetObjectClass(callback);
    g_callback_method = env->GetMethodID(cls, "onPairingRequest", "()V");

    // Register the platform callback that nvhttp.cpp will call
    platf::set_pairing_request_callback(on_pairing_request);
  } else {
    g_callback_obj = nullptr;
    g_callback_method = nullptr;
    platf::set_pairing_request_callback({});
  }
}

JNIEXPORT jboolean JNICALL
Java_im_hikaru_sunshine_SunshineBridge_nativeSubmitPin(
    JNIEnv *env, jobject /* thiz */, jstring j_pin) {
  const char *pin = env->GetStringUTFChars(j_pin, nullptr);
  std::string pin_str(pin);
  env->ReleaseStringUTFChars(j_pin, pin);

  BOOST_LOG(info) << "Submitting PIN for pairing";
  bool ok = nvhttp::pin(pin_str, "");
  return ok ? JNI_TRUE : JNI_FALSE;
}

JNIEXPORT jstring JNICALL
Java_im_hikaru_sunshine_SunshineBridge_nativeGetServerInfo(JNIEnv *env, jobject /* thiz */) {
  nlohmann::json info;
  info["port"] = config::sunshine.port;
  info["hostname"] = platf::get_host_name();
  info["maxBitrateKbps"] = config::video.max_bitrate;
  info["hevcMode"] = config::video.hevc_mode;
  info["av1Mode"] = config::video.av1_mode;
  return env->NewStringUTF(info.dump().c_str());
}

JNIEXPORT void JNICALL
Java_im_hikaru_sunshine_SunshineBridge_nativeSetCaptureCallback(
    JNIEnv *env, jobject /* thiz */, jobject callback) {
  if (g_capture_callback_obj) {
    env->DeleteGlobalRef(g_capture_callback_obj);
  }

  if (callback) {
    g_capture_callback_obj = env->NewGlobalRef(callback);
    auto cls = env->GetObjectClass(callback);
    g_capture_permission_request_method = env->GetMethodID(cls, "onCapturePermissionRequest", "()Z");
    g_capture_start_method = env->GetMethodID(cls, "onCaptureStart", "(IIIII)V");
    g_capture_stop_method = env->GetMethodID(cls, "onCaptureStop", "()V");
    platf::set_capture_permission_request_callback(on_capture_permission_request);
  } else {
    g_capture_callback_obj = nullptr;
    g_capture_permission_request_method = nullptr;
    g_capture_start_method = nullptr;
    g_capture_stop_method = nullptr;
    platf::set_capture_permission_request_callback({});
  }
}

JNIEXPORT void JNICALL
Java_im_hikaru_sunshine_SunshineBridge_nativeSetNetworkInfoCallback(
    JNIEnv *env, jobject /* thiz */, jobject callback) {
  if (g_network_info_callback_obj) {
    env->DeleteGlobalRef(g_network_info_callback_obj);
  }

  if (callback) {
    g_network_info_callback_obj = env->NewGlobalRef(callback);
    auto cls = env->GetObjectClass(callback);
    g_network_identifier_method = env->GetMethodID(
        cls,
        "getNetworkIdentifier",
        "(Ljava/lang/String;)Ljava/lang/String;");
  } else {
    g_network_info_callback_obj = nullptr;
    g_network_identifier_method = nullptr;
  }
}

JNIEXPORT void JNICALL
Java_im_hikaru_sunshine_SunshineBridge_nativePushVideoFrame(
    JNIEnv *env, jobject /* thiz */,
    jbyteArray j_data, jboolean j_is_key_frame) {
  jsize len = env->GetArrayLength(j_data);
  jbyte *data = env->GetByteArrayElements(j_data, nullptr);
  std::vector<uint8_t> frame_data(data, data + len);
  env->ReleaseByteArrayElements(j_data, data, JNI_ABORT);

  auto frame_index = ++g_frame_index;
  auto is_key_frame = j_is_key_frame == JNI_TRUE;

  video::push_encoded_frame_auto(
      std::move(frame_data),
      frame_index,
      is_key_frame
  );
}

}  // extern "C"

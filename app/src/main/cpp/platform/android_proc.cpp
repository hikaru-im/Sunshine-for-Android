/**
 * Minimal proc implementation for Android (Scheme A).
 *
 * Uses the real process.h from the submodule (provides proc_t, ctx_t types).
 * We only implement the methods that nvhttp needs (get_apps, execute, terminate, etc.)
 * and do NOT compile the real process.cpp which depends on boost::process runtime.
 *
 * Provides a single "Android Screen" app so Moonlight clients can connect.
 */

#include "process.h"
#include "logging.h"

namespace proc {

using namespace std::literals;

// Global proc instance (default-constructed: empty env, empty apps, no child process)
proc_t proc;

// Method implementations for proc_t (declared in process.h, normally defined in process.cpp)

int proc_t::execute(int app_id, std::shared_ptr<rtsp_stream::launch_session_t> launch_session) {
  terminate();

  auto iter = std::find_if(_apps.begin(), _apps.end(), [app_id](const auto &app) {
    return app.id == std::to_string(app_id);
  });
  if (iter == _apps.end()) {
    BOOST_LOG(error) << "Android: couldn't find app with ID [" << app_id << ']';
    return 404;
  }

  _app_id = app_id;
  _app = *iter;
  placebo = true;
  BOOST_LOG(info) << "Android: stream session started for app " << app_id;
  return 0;
}

int proc_t::running() {
  if (placebo) {
    return _app_id;
  }

  return 0;
}

proc_t::~proc_t() {
  // No child process to clean up on Android
}

const std::vector<ctx_t> &proc_t::get_apps() const {
  return _apps;
}

std::vector<ctx_t> &proc_t::get_apps() {
  return _apps;
}

std::string proc_t::get_app_image(int app_id) {
  return "";
}

std::string proc_t::get_last_run_app_name() {
  return placebo ? _app.name : "";
}

void proc_t::terminate() {
  if (_app_id > 0 || placebo) {
    BOOST_LOG(info) << "Android: stream session terminated";
  }
  placebo = false;
  _app_id = 0;
  _app = {};
}

void refresh(const std::string &file_name) {
  auto &apps = proc.get_apps();
  apps.clear();

  ctx_t screen;
  screen.name = "Android Screen";
  screen.id = "1";
  screen.cmd = "";
  apps.push_back(std::move(screen));

  BOOST_LOG(info) << "Android: " << apps.size() << " app(s) available";
}

std::unique_ptr<platf::deinit_t> init() {
  class noop_deinit : public platf::deinit_t {};
  return std::make_unique<noop_deinit>();
}

}  // namespace proc

namespace proc {

std::string validate_app_image_path(std::string app_image_path) {
  // Android doesn't use desktop app images; just return the path as-is
  return app_image_path;
}

}  // namespace proc

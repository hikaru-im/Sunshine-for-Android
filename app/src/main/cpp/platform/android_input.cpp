/**
 * Android input stubs.
 *
 * All input injection functions are stubs that log warnings.
 * They will be implemented later using Android InputManager via JNI.
 */

#include "platform/common.h"
#include "input.h"
#include "logging.h"

namespace platf {

void freeInput(void *input) {
  // No-op: Android input doesn't allocate platform-specific state
}

input_t input() {
  return {nullptr};
}

util::point_t get_mouse_loc(input_t &input) {
  return {0, 0};
}

void move_mouse(input_t &input, int deltaX, int deltaY) {
  // TODO: inject via Android InputManager
}

void abs_mouse(input_t &input, const touch_port_t &touch_port, float x, float y) {
  // TODO: inject via Android InputManager
}

void button_mouse(input_t &input, int button, bool release) {
  // TODO: inject via Android InputManager
}

void scroll(input_t &input, int distance) {
  // TODO: inject via Android InputManager
}

void hscroll(input_t &input, int distance) {
  // TODO: inject via Android InputManager
}

void keyboard_update(input_t &input, uint16_t modcode, bool release, uint8_t flags) {
  // TODO: inject via Android InputManager
}

void gamepad_update(input_t &input, int nr, const gamepad_state_t &gamepad_state) {
  // TODO: map to Android MotionEvent
}

void unicode(input_t &input, char *utf8, int size) {
  // TODO: inject via Android InputManager
}

std::unique_ptr<client_input_t> allocate_client_input_context(input_t &input) {
  class noop_deinit : public deinit_t {};
  return std::make_unique<noop_deinit>();
}

void touch_update(client_input_t *input, const touch_port_t &touch_port, const touch_input_t &touch) {
  // TODO: inject via Android InputManager
}

void pen_update(client_input_t *input, const touch_port_t &touch_port, const pen_input_t &pen) {
  // TODO: inject via Android InputManager
}

void gamepad_touch(input_t &input, const gamepad_touch_t &touch) {
  // TODO: map to Android MotionEvent
}

void gamepad_motion(input_t &input, const gamepad_motion_t &motion) {
  // TODO: map to Android SensorManager
}

void gamepad_battery(input_t &input, const gamepad_battery_t &battery) {
  // Not applicable on Android
}

int alloc_gamepad(input_t &input, const gamepad_id_t &id, const gamepad_arrival_t &metadata, feedback_queue_t feedback_queue) {
  return 0;
}

void free_gamepad(input_t &input, int nr) {
  // No-op
}

}  // namespace platf

namespace input {

std::unique_ptr<platf::deinit_t> init() {
  class noop_deinit : public platf::deinit_t {};
  return std::make_unique<noop_deinit>();
}

bool probe_gamepads() {
  return false;
}

}  // namespace input

namespace input {

void reset(std::shared_ptr<input_t> &input) {
  // No-op: input reset not needed on Android
}

std::shared_ptr<input_t> alloc(safe::mail_t mail) {
  return nullptr;
}

void passthrough(std::shared_ptr<input_t> &input, std::vector<std::uint8_t> &&input_data) {
  // No-op: passthrough input not supported on Android
}

}  // namespace input

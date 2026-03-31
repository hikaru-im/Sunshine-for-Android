/**
 * Fake display_device/types.h — stub for Android (no display device configuration).
 * Only defines the minimum types that display_device.h and logging.cpp reference.
 */
#pragma once

#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <vector>

namespace display_device {

  // ==================== Logger ====================

  class Logger {
  public:
    enum class LogLevel {
      verbose = 0,
      debug,
      info,
      warning,
      error,
      fatal
    };

    using Callback = std::function<void(LogLevel, std::string)>;

    static Logger &get() {
      static Logger instance;
      return instance;
    }

    void setLogLevel(LogLevel) {}
    bool isLogLevelEnabled(LogLevel) const { return false; }
    void setCustomCallback(Callback) {}
    void write(LogLevel, std::string) {}

    Logger(const Logger &) = delete;
    void operator=(const Logger &) = delete;

  private:
    Logger() = default;
  };

  class LogWriter {
  public:
    explicit LogWriter(Logger::LogLevel) {}
    virtual ~LogWriter() {}

    template<class T>
    LogWriter &operator<<(T &&) { return *this; }

  private:
    Logger::LogLevel m_log_level {};
  };

}  // namespace display_device

#define DD_LOG(level) if (false) display_device::LogWriter(display_device::Logger::LogLevel::level)

// ==================== Display device types (stubs) ====================

struct EnumeratedDevice {
  std::string m_device_id;
  std::string m_friendly_name;
};

using EnumeratedDeviceList = std::vector<EnumeratedDevice>;

struct SingleDisplayConfiguration {
  enum class DevicePreparation {
    VerifyOnly,
    EnsureActive,
    EnsurePrimary,
    EnsureOnlyDisplay
  };

  std::string m_device_id {};
  DevicePreparation m_device_prep {};
};

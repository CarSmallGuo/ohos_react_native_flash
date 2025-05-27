/**
 * Copyright (c) 2024 Huawei Technologies Co., Ltd.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#pragma once
#include <glog/logging.h>
#include <hilog/log.h>
#include <pthread.h>
#include <iostream>
#include <sstream>
#include <string>

namespace rnoh {
namespace logger {

std::string getThreadSymbol() {
  char c_threadName[16] = {0};
  pthread_getname_np(pthread_self(), c_threadName, sizeof(c_threadName));
  auto threadName = std::string(c_threadName);
  if (threadName == "RNOH_JS") {
    return "__█__";
  } else if (threadName == "RNOH_BACKGROUND") {
    return "_█___";
  } else if (threadName == "RNOH_CLEANUP") {
    return "____█";
  } else if (threadName == "WorkerThread") {
    return "___█_";
  } else if (threadName.starts_with("EventRunner")) {
    return "_____█ (" + threadName + ")";
  } else {
    return "█____";
  }
}

template <typename T>
constexpr const char* getFormatSpecifier() {
  if constexpr (
      std::is_integral_v<std::decay_t<T>> &&
      !std::is_same_v<std::decay_t<T>, char>) {
    /**
     * According to OH docs, %d should be used here, however the value isn't
     * displayed correctly.
     */
    return "%{public}s";
  } else if constexpr (std::is_floating_point_v<std::decay_t<T>>) {
    /**
     * Similar situation as above.
     */
    return "%{public}s";
  } else {
    return "%{public}s";
  }
}

template <typename... Args>
std::string createFormatString() {
  std::string format = "";
  ((format += getFormatSpecifier<Args>()), ...);

  std::ostringstream stream;
  stream << getThreadSymbol() << " " << __FILE_NAME__ << ':' << __LINE__ << "> "
         << format;
  return stream.str();
}

template <typename T>
std::string stringifyArg(const T& arg) {
  std::ostringstream oss;
  oss << arg;
  return oss.str();
}

template <typename... Args>
void log(
    LogType type,
    LogLevel level,
    unsigned int domain,
    const char* tag,
    Args&&... args) {
  std::string fmt = createFormatString<Args...>();
  OH_LOG_Print(
      type, level, domain, tag, fmt.c_str(), (stringifyArg(args).c_str())...);
}

template <typename... Args>
void debug(Args&&... args) {
  log(LogType::LOG_APP,
      LogLevel::LOG_INFO,
      0xBEEF,
      "#RNOH_CPP",
      std::forward<Args>(args)...);
}

template <typename... Args>
void info(Args&&... args) {
  log(LogType::LOG_APP,
      LogLevel::LOG_INFO,
      0xBEEF,
      "#RNOH_CPP",
      std::forward<Args>(args)...);
}

template <typename... Args>
void warn(Args&&... args) {
  log(LogType::LOG_APP,
      LogLevel::LOG_WARN,
      0xBEEF,
      "#RNOH_CPP",
      std::forward<Args>(args)...);
}

template <typename... Args>
void error(Args&&... args) {
  log(LogType::LOG_APP,
      LogLevel::LOG_ERROR,
      0xBEEF,
      "#RNOH_CPP",
      std::forward<Args>(args)...);
}

template <typename... Args>
void fatal(Args&&... args) {
  log(LogType::LOG_APP,
      LogLevel::LOG_FATAL,
      0xBEEF,
      "#RNOH_CPP",
      std::forward<Args>(args)...);
}

} // namespace logger
} // namespace rnoh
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
std::string createFormatString(bool showThread, bool showFileNameAndLine) {
  std::string format = "";
  ((format += getFormatSpecifier<Args>()), ...);

  std::ostringstream stream;
  stream << getThreadSymbol() << " " << format;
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
    bool showThread,
    bool showFileNameAndLine,
    Args&&... args) {
  std::string fmt =
      createFormatString<Args...>(showThread, showFileNameAndLine);
  OH_LOG_Print(
      type, level, domain, tag, fmt.c_str(), (stringifyArg(args).c_str())...);
}

namespace logger {

// template <typename... Args>
// void debug(Args&&... args) {
//   log(LogType::LOG_APP,
//       LogLevel::LOG_DEBUG,
//       0xBEEF,
//       "#RNOH_CPP",
//       true,
//       true,
//       std::forward<Args>(args)...);
// }

void debug(const std::string& msg) {
  log(LogType::LOG_APP,
      LogLevel::LOG_DEBUG,
      0xBEEF,
      "#RNOH_CPP",
      false,
      false,
      msg);
}

template <typename... Args>
void info(Args&&... args) {
  log(LogType::LOG_APP,
      LogLevel::LOG_INFO,
      0xBEEF,
      "#RNOH_CPP",
      false,
      false,
      std::forward<Args>(args)...);
}

template <typename... Args>
void warn(Args&&... args) {
  log(LogType::LOG_APP,
      LogLevel::LOG_WARN,
      0xBEEF,
      "#RNOH_CPP",
      false,
      true,
      std::forward<Args>(args)...);
}

template <typename... Args>
void error(Args&&... args) {
  log(LogType::LOG_APP,
      LogLevel::LOG_ERROR,
      0xBEEF,
      "#RNOH_CPP",
      false,
      true,
      std::forward<Args>(args)...);
}

template <typename... Args>
void fatal(Args&&... args) {
  log(LogType::LOG_APP,
      LogLevel::LOG_FATAL,
      0xBEEF,
      "#RNOH_CPP",
      false,
      true,
      std::forward<Args>(args)...);
}

class Logger {
 public:
  explicit Logger(
      std::string const& packageName,
      std::string const& filename,
      int lineNumber,
      std::function<void(const std::string&)> logFunc)
      : m_logFunction(logFunc),
        m_packageName(packageName),
        m_filename(filename),
        m_lineNumber(lineNumber) {}

  ~Logger() {
    std::stringstream suffix;
    suffix << "[";
    if (!m_packageName.empty()) {
      suffix << m_packageName << "...";
    }
    suffix << m_filename << ":" << m_lineNumber << "]";
    m_logFunction(m_stream.str() + " " + suffix.str());
  }

  template <typename T>
  Logger& operator<<(const T& value) {
    m_stream << value;
    return *this;
  }

 private:
  std::string m_packageName;
  std::string m_filename;
  int m_lineNumber;
  std::stringstream m_stream;
  std::function<void(const std::string&)> m_logFunction;
};

} // namespace logger

char getOsSpecificDelimiter() {
#ifdef _WIN32
  return '\\';
#else
  return '/';
#endif
}

std::string deriveFullOhPackageNameFromFilename(const std::string& filename) {
  std::vector<std::string> pathSegments;
  std::stringstream ss(filename);
  std::string segment;
  char delimiter = getOsSpecificDelimiter();
  while (std::getline(ss, segment, delimiter)) {
    pathSegments.push_back(segment);
  }
  auto it = std::find(pathSegments.begin(), pathSegments.end(), "oh_modules");
  if (it != pathSegments.end() && std::next(it) != pathSegments.end()) {
    std::advance(it, 1);
    if (it != pathSegments.end() && (*it).front() == '@') {
      auto scopedPackage = it;
      if (std::next(scopedPackage) != pathSegments.end()) {
        return *it + "/" + *std::next(scopedPackage);
      }
    } else if (std::next(it) != pathSegments.end()) {
      // non-scoped package
      return *it;
    }
  }
  return "";
}

#define RNOH_DEBUG                                   \
  logger::Logger(                                    \
      deriveFullOhPackageNameFromFilename(__FILE__), \
      __FILE_NAME__,                                 \
      __LINE__,                                      \
      logger::debug)

} // namespace rnoh
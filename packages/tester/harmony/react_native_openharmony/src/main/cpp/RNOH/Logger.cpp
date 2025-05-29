/**
 * Copyright (c) 2024 Huawei Technologies Co., Ltd.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include "Logger.h"
#include <pthread.h>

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

char getOsSpecificDelimiter() {
#ifdef _WIN32
  return '\\';
#else
  return '/';
#endif
}

std::string deriveFullOhPackageNameFromFilename(const std::string& filepath) {
  if (filepath.empty()) {
    return "";
  }
  std::vector<std::string> pathSegments;
  std::stringstream ss(filepath);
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

InternalLoggingHelper::InternalLoggingHelper(
    LogLevel logLevel,
    std::string const& filepath,
    std::string const& filename,
    int lineNumber,
    bool isDisabled)
    : m_logLevel(logLevel),
      m_packageName(
          isDisabled ? "" : deriveFullOhPackageNameFromFilename(filepath)),
      m_filename(filename),
      m_lineNumber(lineNumber),
      m_isDisabled(isDisabled) {}

InternalLoggingHelper::~InternalLoggingHelper() {
  if (m_isDisabled) {
    return;
  }
  std::stringstream suffixStream;
  if (!m_packageName.empty()) {
    suffixStream << "#" << m_packageName;
    if (!m_filename.empty()) {
      suffixStream << "...";
    }
  }
  if (!m_filename.empty()) {
    suffixStream << m_filename;
    if (m_lineNumber > 0) {
      suffixStream << ":" << m_lineNumber;
    }
  }
  std::string suffix = "";
  if (!suffixStream.str().empty()) {
    suffix = " [" + suffixStream.str() + "]";
  }
  auto msg = getThreadSymbol() + " " + m_stream.str() + suffix;
  OH_LOG_Print(
      LogType::LOG_APP,
      m_logLevel,
      0xBEEF,
      "#RNOH_CPP",
      "%{public}s",
      msg.c_str());
}

} // namespace rnoh
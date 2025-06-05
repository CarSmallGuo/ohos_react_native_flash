/**
 * Copyright (c) 2024 Huawei Technologies Co., Ltd.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#pragma once
#include <hilog/log.h>
#include <react/debug/flags.h>
#include <sstream>
#include <string>

namespace rnoh {

/**
 * @internal
 */
class InternalLoggingHelper {
  std::string m_packageName;
  std::string m_filename;
  int m_lineNumber;
  std::stringstream m_stream;
  LogLevel m_logLevel;
  bool m_isDisabled;

 public:
  explicit InternalLoggingHelper(
      LogLevel logLevel,
      std::string const& filepath = "",
      std::string const& filename = "",
      int lineNumber = 0,
      bool isDisabled = false);

  ~InternalLoggingHelper();

  template <typename T>
  InternalLoggingHelper& operator<<(const T& value) {
    if (!m_isDisabled) {
      m_stream << value;
    }
    return *this;
  }
};

#ifdef REACT_NATIVE_DEBUG
/**
 * @internal
 */
#define RNOH_INTERNAL__IS_REACT_NATIVE_DEBUG_MODE true
#else
/**
 * @internal
 */
#define RNOH_INTERNAL__IS_REACT_NATIVE_DEBUG_MODE false
#endif

/**
 * @api RNOH_LIBRARY_DEVELOPER
 *
 * @brief Logs detailed diagnostic information used for troubleshooting and
 * understanding program execution flow.
 *
 * Works only in the debug build mode.
 *
 * Appends the following suffix: [#oh_package_name...filename:line_number] to
 * messages to help RNOH app developers identify which RNOH library emitted
 * a log. Use "#oh_package_name" as a log filter, to see logs from specific RNOH
 * library. Use "#RNOH" as a log filter to see all RNOH related logs.
 * Note: The OH Package name doesn't have to be the equal to RNOH library
 * name.
 *
 * Messages should be internal (RNOH library developers should target
 * themselves).
 */
#define RNOH_DEBUG         \
  InternalLoggingHelper(   \
      LogLevel::LOG_DEBUG, \
      __FILE__,            \
      __FILE_NAME__,       \
      __LINE__,            \
      !RNOH_INTERNAL__IS_REACT_NATIVE_DEBUG_MODE)

/**
 * @api RNOH_LIBRARY_DEVELOPER
 *
 * @brief Logs messages which document normal application behavior and
 * significant events.
 *
 * Appends suffix: [#oh_package_name].
 *
 * Messages should target RNOH App developers.
 */
#define RNOH_INFO InternalLoggingHelper(LogLevel::LOG_INFO, __FILE__)

/**
 * @api RNOH_LIBRARY_DEVELOPER
 *
 * @brief Logs potentially problematic situations that don't impact behavior
 * but may cause future issues.
 *
 * The message should target RNOH App developers and answer two questions:
 * 1) What is the problem?
 * 2) How can the RNOH App developer fix that problem?
 */
#define RNOH_WARN InternalLoggingHelper(LogLevel::LOG_WARN, __FILE__)

/**
 * @api RNOH_FRAMEWORK_DEVELOPER
 *
 * @brief Logs error messages for situations that impact behavior but allow
 * continued operation.
 *
 * This macro is intended for use by RNOH maintainers and RNOH framework
 * developers. RNOH library developers should throw an RNOHError to display that
 * error in the RNOHErrorDialog.
 *
 * The message should target RNOH app or library developers and answer two
 * questions: 1) What is the problem? 2) How can this problem be fixed?
 */
#define RNOH_ERROR InternalLoggingHelper(LogLevel::LOG_ERROR, __FILE__)

/**
 * @api RNOH_FRAMEWORK_DEVELOPER
 *
 * @brief Logs fatal error messages for critical failures that terminate the
 * app.
 *
 * This macro shouldn't be used. It is defined because DevEco Studio
 * supports this log level. Prefer designing to cause a compilation error
 * instead of allowing runtime fatal crashes.
 */
#define RNOH_FATAL \
  InternalLoggingHelper(LogLevel::LOG_FATAL, __FILE__, __FILE_NAME__, __LINE__)

} // namespace rnoh
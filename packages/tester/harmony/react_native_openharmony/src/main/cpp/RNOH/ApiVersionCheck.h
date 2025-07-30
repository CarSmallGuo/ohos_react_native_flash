/**
 * Copyright (c) 2024 Huawei Technologies Co., Ltd.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE-MIT file in the root directory of this source tree.
 */
#pragma once

#include <deviceinfo.h>
#include <mutex>

namespace rnoh {

#define API_VERSION_CHECK(API_LEVEL)                                        \
  inline bool IsAtLeastApi##API_LEVEL() {                                   \
    static std::once_flag flag;                                             \
    static bool cachedResult;                                               \
    std::call_once(                                                         \
        flag, [] { cachedResult = OH_GetSdkApiVersion() >= (API_LEVEL); }); \
    return cachedResult;                                                    \
  }

/**
 * @ThreadSafe
 *
 * Check if current API level is at least 20.
 * @return true if SDK level >= 20, false otherwise.
 */
API_VERSION_CHECK(20);
} // namespace rnoh

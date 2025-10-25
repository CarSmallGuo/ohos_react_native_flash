/**
 * Copyright (c) 2025 Huawei Technologies Co., Ltd.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE-MIT file in the root directory of this source tree.
 */
#pragma once
#include "ApiVersionCheck.h"

namespace rnoh {

/**
 * @ThreadSafe
 * @internal
 * @brief Check if parallelization optimization is enable by user and 
 *
 * @return true if API level >= 21 && user set PARALLEL_OPTIMIZATION_ENABLE, false otherwise.
 */
inline bool IsParallelizationWorkable() {
  #ifdef PARALLELIZATION_ENABLED
  return IsAtLeastApi21();
  #endif
  return false;
}


} // namespace rnoh
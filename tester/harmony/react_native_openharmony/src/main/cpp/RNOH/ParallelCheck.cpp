/**
 * Copyright (c) 2025 Huawei Technologies Co., Ltd.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE-MIT file in the root directory of this source tree.
 */
#include "RNOH/ParallelCheck.h"
#include "RNOH/RNInstanceCAPI.h"
#include "RNOH/RNInstance.h"
#include <mutex>

namespace rnoh {

bool PARALLEL_RUNTIME_SWITCH = false;

void SetParallelizationEnabled(bool enabled) {
  LOG(INFO) << "SwitchXXX ParallelCheck.h SetParallelizationEnabled enabled: " << enabled;
  PARALLEL_RUNTIME_SWITCH = enabled;
}

} // namespace rnoh


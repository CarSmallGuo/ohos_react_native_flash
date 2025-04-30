/**
 * Copyright (c) 2024 Huawei Technologies Co., Ltd.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE-MIT file in the root directory of this source tree.
 */

#pragma once
#include "RNOH/generated/components/BaseBlankComponentInstance.h"

namespace rnoh {

class BlankComponentInstance : public BaseBlankComponentInstance {
 public:
  using BaseBlankComponentInstance::BaseBlankComponentInstance;
  ArkUINode& getLocalRootArkUINode() override {
    throw NoArkUINodeError{};
  }
};

} // namespace rnoh

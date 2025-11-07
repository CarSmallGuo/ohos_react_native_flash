/*
 * Copyright (c) 2025 Huawei Device Co., Ltd. All rights reserved
 * Use of this source code is governed by a MIT license that can be
 * found in the LICENSE file.
 */
#pragma once

#include <RNOH/Package.h>
#include "RNOH/generated/BaseRnohTester61Package.h"

namespace rnoh {

class ReactNativeTesterHelpersPackage : public BaseRnohTester61Package {
  using Super = BaseRnohTester61Package;

 public:
  ReactNativeTesterHelpersPackage(Package::Context ctx) : Super(ctx) {}
};
} // namespace rnoh
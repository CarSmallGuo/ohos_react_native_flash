/**
 * Copyright (c) 2024 Huawei Technologies Co., Ltd.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE-MIT file in the root directory of this source tree.
 */

#include <react/featureflags/ReactNativeFeatureFlagsDefaults.h>

namespace rnoh {
class RNFeatureFlags : public facebook::react::ReactNativeFeatureFlagsDefaults {
 public:
  bool enableBridgelessArchitecture() override {
    return true;
  }
  bool enableFabricRenderer() override {
    return true;
  }
  bool enableFabricRendererExclusively() override {
    return true;
  }
  bool useTurboModules() override {
    return true;
  }
  bool useNativeViewConfigsInBridgelessMode() override {
    return true;
  }
  bool enableFixForViewCommandRace() override {
    return true;
  }
};
} // namespace rnoh
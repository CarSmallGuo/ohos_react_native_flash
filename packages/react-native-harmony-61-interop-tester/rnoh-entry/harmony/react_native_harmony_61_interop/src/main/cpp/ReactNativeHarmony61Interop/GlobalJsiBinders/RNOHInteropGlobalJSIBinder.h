/**
 * Copyright (c) 2025 Huawei Technologies Co., Ltd.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#pragma once
#include <RNOH/GlobalJSIBinder.h>

namespace rnoh {

class RNOHInteropGlobalJSIBinder : public GlobalJSIBinder {
 public:
  using GlobalJSIBinder::GlobalJSIBinder;

  void createBindings(
      facebook::jsi::Runtime& rt,
      std::shared_ptr<TurboModuleProvider> _) override {
    rt.global().setProperty(rt, "__RNOH_INTEROP_TARGET_VERSION__", 61);
  };
};

} // namespace rnoh
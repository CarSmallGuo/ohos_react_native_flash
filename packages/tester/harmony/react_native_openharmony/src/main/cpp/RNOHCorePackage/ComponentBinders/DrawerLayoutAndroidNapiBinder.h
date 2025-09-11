/**
 * Copyright (c) 2025 Huawei Technologies Co., Ltd.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE-MIT file in the root directory of this source tree.
 */

#pragma once
#include <react/renderer/components/rncore/Props.h>
#include "RNOHCorePackage/ComponentBinders/ViewComponentNapiBinder.h"

namespace rnoh {

class DrawerLayoutAndroidNapiBinder : public ViewComponentNapiBinder {
 public:
  napi_value createProps(
      napi_env env,
      facebook::react::ShadowView const shadowView) override {
    napi_value napiViewProps =
        ViewComponentNapiBinder::createProps(env, shadowView);
    if (auto props = std::dynamic_pointer_cast<
            const facebook::react::AndroidDrawerLayoutProps>(
            shadowView.props)) {
      auto propsObjBuilder =
          ArkJS(env)
              .getObjectBuilder(napiViewProps)
              .addProperty(
                  "drawerBackgroundColor", props->drawerBackgroundColor)
              .addProperty("drawerWidth", props->drawerWidth);

      return propsObjBuilder.build();
    }
    return napiViewProps;
  };
};

} // namespace rnoh

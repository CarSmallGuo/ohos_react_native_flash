/**
 * Copyright (c) 2024 Huawei Technologies Co., Ltd.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE-MIT file in the root directory of this source tree.
 */

#include "RNOH/Package.h"
#include "./TurboModule/NavigationTurboModuleSpec.h"

namespace rnoh {

class NavigationTurboModuleFactoryDelegate : public TurboModuleFactoryDelegate {
    public:
    SharedTurboModule createTurboModule(Context ctx, const std::string &name) const override {
        if (name == "NavigationTurboModule") {
            return std::make_shared<NativeNavigationTurboModuleSpecJSI>(ctx, name);
        }
        return nullptr;
    };
};

class NavigationTurboModulePackage : public Package {
    public:
        NavigationTurboModulePackage(Package::Context ctx) : Package(ctx) {}
    
        std::unique_ptr<TurboModuleFactoryDelegate> createTurboModuleFactoryDelegate() override {
            return std::make_unique<NavigationTurboModuleFactoryDelegate>();
        }

    };
} // namespace rnoh

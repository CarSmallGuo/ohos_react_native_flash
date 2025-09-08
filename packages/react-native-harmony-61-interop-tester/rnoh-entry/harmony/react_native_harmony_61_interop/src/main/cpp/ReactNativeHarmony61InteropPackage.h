/*
 * Copyright (c) 2024 Huawei Device Co., Ltd. All rights reserved
 * Use of this source code is governed by a MIT license that can be
 * found in the LICENSE file.
 */
#pragma once

#include "RNOH/generated/BaseReactNativeHarmony61InteropPackage.h"
#include "async_storage/RNCAsyncStorage.h"
#include <RNOH/Package.h>

namespace rnoh {

class RNOH61InteropTurboModuleFactoryDelegate : public TurboModuleFactoryDelegate {
public:
    SharedTurboModule createTurboModule(Context ctx, const std::string &name) const override {
        if (name == "RNCAsyncStorage") {
            return std::make_shared<RNCAsyncStorage>(ctx, name);
        }
        return nullptr;
    };
};

class ReactNativeHarmony61InteropPackage : public BaseReactNativeHarmony61InteropPackage {
    using Super = BaseReactNativeHarmony61InteropPackage;

public:
    ReactNativeHarmony61InteropPackage(Package::Context ctx) : Super(ctx) {}

    std::unique_ptr<TurboModuleFactoryDelegate> createTurboModuleFactoryDelegate() override {
        return std::make_unique<RNOH61InteropTurboModuleFactoryDelegate>();
    }
};
} // namespace rnoh
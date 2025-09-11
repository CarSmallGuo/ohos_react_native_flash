#ifndef ASYNCSTORAGEPACKAGE_H
#define ASYNCSTORAGEPACKAGE_H
/*
 * Copyright (c) 2024 Huawei Device Co., Ltd. All rights reserved
 * Use of this source code is governed by a MIT license that can be
 * found in the LICENSE file.
 */

/**
 * NOTICE: This file is copied from @react-native-oh-tpl/async-storage and adapted.
 *
 * AsyncStorage was initially part of React Native, which is why this copyright header is used.
 * It was later extracted and moved to a separate library.
 * @react-native-oh-tpl/async-storage is based on @react-native-async-storage/async-storage and has been slightly
 * adapted for OHOS.
 */

#include "RNCAsyncStorage.h"
#include "RNOH/Package.h"

using namespace rnoh;
using namespace facebook;
class NativeRNAsyncStorageFactoryDelegate : public TurboModuleFactoryDelegate {
public:
    SharedTurboModule createTurboModule(Context ctx, const std::string &name) const override {
        if (name == "RNCAsyncStorage") {
            return std::make_shared<RNCAsyncStorage>(ctx, name);
        }
        return nullptr;
    };
};

namespace rnoh {
class AsyncStoragePackage : public Package {
public:
    AsyncStoragePackage(Package::Context ctx) : Package(ctx) {}
    std::unique_ptr<TurboModuleFactoryDelegate> createTurboModuleFactoryDelegate() override {
        return std::make_unique<NativeRNAsyncStorageFactoryDelegate>();
    }
};
} // namespace rnoh
#endif

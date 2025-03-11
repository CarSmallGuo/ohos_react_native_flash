/**
 * Copyright (c) 2024 Huawei Technologies Co., Ltd.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE-MIT file in the root directory of this source tree.
 */

// NOTE: This entire file should be codegen'ed.

#include "NavigationTurboModuleSpec.h"

using namespace rnoh;
using namespace facebook;

static jsi::Value __hostFunction_NativeNavigationTurboCxxModuleSpecJSI_navigatePush(jsi::Runtime &rt,
                                                                         react::TurboModule &turboModule,
                                                                         const jsi::Value *args, size_t count) {
    return jsi::Value(static_cast<ArkTSTurboModule &>(turboModule).call(rt, "navigatePush", args, count));
}

static jsi::Value __hostFunction_NativeNavigationTurboCxxModuleSpecJSI_navigatePop(jsi::Runtime &rt,
                                                                         react::TurboModule &turboModule,
                                                                         const jsi::Value *args, size_t count) {
    return jsi::Value(static_cast<ArkTSTurboModule &>(turboModule).call(rt, "navigatePop", args, count));
}

NativeNavigationTurboModuleSpecJSI::NativeNavigationTurboModuleSpecJSI(const ArkTSTurboModule::Context ctx,
                                                               const std::string name)
    : ArkTSTurboModule(ctx, name) {
    methodMap_["navigatePush"] = MethodMetadata{2, __hostFunction_NativeNavigationTurboCxxModuleSpecJSI_navigatePush};
    methodMap_["navigatePop"] = MethodMetadata{0, __hostFunction_NativeNavigationTurboCxxModuleSpecJSI_navigatePop};
}
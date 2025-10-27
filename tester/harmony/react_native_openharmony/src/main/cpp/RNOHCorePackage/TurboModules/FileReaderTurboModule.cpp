/**
 * Copyright (c) 2024 Huawei Technologies Co., Ltd.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE-MIT file in the root directory of this source tree.
 */

#include "RNOHCorePackage/TurboModules/FileReaderTurboModule.h"
#include <chrono>
#include "RNOH/NativeLogger.h"

#include <../RNOHCangjieBridge/TurboModuleBridge/FileReader/FileReaderBridge.h>

namespace rnoh {
using namespace facebook;
using namespace cangjie;

FileReaderTurboModule::FileReaderTurboModule(
    const ArkTSTurboModule::Context ctx,
    const std::string name)
    : ArkTSTurboModule(ctx, name) {
  methodMap_ = {	
      ARK_ASYNC_METHOD_METADATA(readAsDataURL, 1),	
      ARK_ASYNC_METHOD_METADATA(readAsText, 2)};
}

} // namespace rnoh
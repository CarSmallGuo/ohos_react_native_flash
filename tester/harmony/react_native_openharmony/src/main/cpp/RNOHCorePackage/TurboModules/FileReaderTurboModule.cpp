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
      { "readAsDataURL",
        { 1,
          [] (facebook::jsi::Runtime& rt, facebook::react::TurboModule& turboModule, const facebook::jsi::Value* args, size_t count) {
            return static_cast<ArkTSTurboModule&>(turboModule).callAsync(rt, "readAsDataURL", args, count);
          } 
        } 
      },
      { "readAsText",
        { 2,
          [] (facebook::jsi::Runtime& rt, facebook::react::TurboModule& turboModule, const facebook::jsi::Value* args, size_t count) {
            // 记录开始时间
            auto start = std::chrono::high_resolution_clock::now();
            
            // 调用原始方法
            // auto result = static_cast<ArkTSTurboModule&>(turboModule).callAsync(rt, "readAsText", args, count);
            auto result = FileReaderBridge::readAsText(rt, turboModule, args, count);
            // 记录结束时间并计算耗时（微秒）
            auto end = std::chrono::high_resolution_clock::now();
            auto duration = std::chrono::duration_cast<std::chrono::microseconds>(end - start).count();
            
            // 输出耗时信息
            rnoh::nativeLogger("readAsText execution time: " + std::to_string(duration) + "μs", 1);
            
            return result;
          } 
        } 
      }};
}

} // namespace rnoh
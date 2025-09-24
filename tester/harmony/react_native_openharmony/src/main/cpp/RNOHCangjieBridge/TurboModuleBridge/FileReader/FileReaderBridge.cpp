/*
 * Copyright (c) 2024 Huawei Technologies Co., Ltd.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE-MIT file in the root directory of this source tree.
 */

#include "RNOHCangjieBridge/TurboModuleBridge/FileReader/FileReaderBridge.h"
#include <jsi/jsi.h>
#include <ReactCommon/TurboModule.h>
#include <chrono>

static ReadAsTextCallback g_readAsTextCallback;

// 实现注册回调函数
extern "C" void registerReadAsTextCallback(ReadAsTextCallback callback) {
    g_readAsTextCallback = callback;
}

// 实现C接口的readAsText函数
//extern "C" char* readAsText(const jsi::Value* args) {
//    // 检查是否已注册回调函数
//    if (g_readAsTextCallback != nullptr) {
//        // 调用注册的回调函数
//        return g_readAsTextCallback(args);
//    }
//    
//    // 如果没有注册回调函数，返回默认值或错误信息
//    static char defaultResponse[] = "Callback not registered";
//    return defaultResponse;
//}


namespace rnoh {
namespace cangjie {

namespace FileReaderBridge {
using namespace facebook;

/**
 * 实现 FileReader 的 readAsText 方法
 * 该方法将读取文件内容并返回一个 Promise
 * 
 * @param rt JSI 运行时环境
 * @param turboModule TurboModule 实例
 * @param args 方法参数数组
 * @param count 参数数量
 * @return Promise 对象，表示异步操作的结果
 */
jsi::Value readAsText(
    jsi::Runtime& rt,
    react::TurboModule& turboModule,
    const jsi::Value* args,
    size_t count) {
    // 记录开始时间，用于性能监控
    auto start = std::chrono::high_resolution_clock::now();
    
    // 验证参数数量，至少需要一个参数（文件对象）
    if (count < 1) {
        // 创建并返回一个被拒绝的 Promise
        auto promise = rt.global().getPropertyAsFunction(rt, "Promise");
        auto reject = promise.getPropertyAsFunction(rt, "reject");
        return reject.call(rt, jsi::String::createFromUtf8(rt, "readAsText requires at least one argument (file object)"));
    }
    
    try {
        // 检查第一个参数是否为对象
        if (!args[0].isObject()) {
            throw std::runtime_error("First argument must be a file object");
        }
        
        // 解析可选的第二个参数（编码格式）
        std::string encoding = "UTF-8"; // 默认编码为 UTF-8
        if (count >= 2 && args[1].isString()) {
            encoding = args[1].getString(rt).utf8(rt);
        }
        
        // 创建 Promise
        auto promise = rt.global().getPropertyAsFunction(rt, "Promise");
        
        // 定义 Promise 的 executor 函数
        auto executor = jsi::Function::createFromHostFunction(
            rt,
            jsi::PropNameID::forAscii(rt, "executor"),
            2, // resolve 和 reject 两个参数
            [&rt, &turboModule, args, count, encoding](
                jsi::Runtime& runtime,
                const jsi::Value& thisValue,
                const jsi::Value* executorArgs,
                size_t executorArgsCount) -> jsi::Value {
                // 获取 resolve 和 reject 函数
                jsi::Function resolve = executorArgs[0].asObject(runtime).asFunction(runtime);
                jsi::Function reject = executorArgs[1].asObject(runtime).asFunction(runtime);
                
                try {
                    // 这里可以根据实际需求实现文件读取逻辑
                    // 在实际应用中，可能需要从文件系统或其他来源读取文件内容
                    
                    // 模拟文件读取操作
                    // 在真实实现中，这部分应该替换为实际的文件读取逻辑
                    
                    auto blobdata = args[0].asObject(runtime);
                    auto blob = BlobMetadata{
                        blobdata.getProperty(runtime, "blobId").getString(rt).utf8(rt).c_str(),
                        (long long)(blobdata.getProperty(runtime, "offset").asNumber()),
                        (long long)(blobdata.getProperty(runtime, "size").asNumber()),
                        blobdata.getProperty(runtime, "name").getString(rt).utf8(rt).c_str(),
                        blobdata.getProperty(runtime, "type").getString(rt).utf8(rt).c_str(),
                        (long long)(blobdata.getProperty(runtime, "lastModified").asNumber())
                    };
                
                    JsiPromise promise{(void*)&runtime, (void*)&resolve, (void*)&reject};
                    //std::string fileContent = "File content read successfully"; // 模拟文件内容
                    //std::string fileContent(g_readAsTextCallback(blob));
                    // 记录结束时间并计算耗时（微秒）
                    // auto end = std::chrono::high_resolution_clock::now();
                    // auto duration = std::chrono::duration_cast<std::chrono::microseconds>(end - start).count();
                    g_readAsTextCallback(blob, promise);
                    // 打印性能信息
                    // 注意：在实际应用中，可能需要使用更合适的日志系统
                    //printf("readAsText execution time: %lldμs\n", duration);
                    
                    // 解析文件内容并解析为指定编码
                    // 这里简单地返回模拟内容
                    //resolve.call(runtime, jsi::String::createFromUtf8(runtime, fileContent));
                } catch (const std::exception& e) {
                    // 发生错误时拒绝 Promise-
                    reject.call(runtime, jsi::String::createFromUtf8(runtime, e.what()));
                }
                
                return jsi::Value::undefined();
            }
        );
        
        // 创建并返回 Promise 对象
        return promise.callAsConstructor(rt, executor);
    } catch (const std::exception& e) {
        // 发生异常时创建并返回一个被拒绝的 Promise
        auto promise = rt.global().getPropertyAsFunction(rt, "Promise");
        auto reject = promise.getPropertyAsFunction(rt, "reject");
        return reject.call(rt, jsi::String::createFromUtf8(rt, e.what()));
    }
}
} // namespace FileReaderBridge
} // namespace cangjie
} // namespace rnoh


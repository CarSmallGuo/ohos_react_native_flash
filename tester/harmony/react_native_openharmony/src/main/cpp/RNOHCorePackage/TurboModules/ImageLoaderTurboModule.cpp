/**
 * Copyright (c) 2024 Huawei Technologies Co., Ltd.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE-MIT file in the root directory of this source tree.
 */

#include "ImageLoaderTurboModule.h"
#include "RNOH/ArkTSTurboModule.h"

#include "RNOHCangjieBridge/Promise4cj.h"
#include "RNOHCangjieBridge/TurboModuleBridge/ImageLoaderBridge.h"

// 导入ImageSize结构体
typedef struct ImageSize ImageSize;

using namespace rnoh;
using namespace facebook;

rnoh::ImageLoaderTurboModule::ImageLoaderTurboModule(
    const ArkTSTurboModule::Context ctx,
    const std::string name)
    : rnoh::ArkTSTurboModule(ctx, name) {
methodMap_ = {
    { "getConstants", { 0, ImageLoaderTurboModule::getConstants } },
    { "getCacheFilePath", { 1, ImageLoaderTurboModule::getCacheFilePath } },
    { "getSize", { 1, ImageLoaderTurboModule::getSize } },
    { "getSizeWithHeaders", { 2, ImageLoaderTurboModule::getSizeWithHeaders } },
    { "prefetchImage", { 2, ImageLoaderTurboModule::prefetchImage } },
    { "abortPrefetch", { 1, ImageLoaderTurboModule::abortPrefetch } },
    { "prefetchImageWithMetadata", { 3, ImageLoaderTurboModule::prefetchImageWithMetadata } },
    { "queryCache", { 1, ImageLoaderTurboModule::queryCache } }
};
}

// 方法实现
facebook::jsi::Value ImageLoaderTurboModule::getConstants(facebook::jsi::Runtime& rt, facebook::react::TurboModule& turboModule, const facebook::jsi::Value* args, size_t count) {
    return facebook::jsi::Object(rt);
}

facebook::jsi::Value ImageLoaderTurboModule::getCacheFilePath(facebook::jsi::Runtime& rt, facebook::react::TurboModule& turboModule, const facebook::jsi::Value* args, size_t count) {
    // return static_cast<ArkTSTurboModule&>(turboModule).call(rt, "getCacheFilePath", args, count);
    return jsi::Value::undefined();
}

facebook::jsi::Value ImageLoaderTurboModule::getSize(facebook::jsi::Runtime& rt, facebook::react::TurboModule& turboModule, const facebook::jsi::Value* args, size_t count) {
    //return static_cast<ArkTSTurboModule&>(turboModule).callAsync(rt, "getSize", args, count);
    // 参数检查
    if (count < 1 || !args[0].isString()) {
        auto promise = rt.global().getPropertyAsFunction(rt, "Promise");
        auto reject = promise.getPropertyAsFunction(rt, "reject");
        return reject.call(rt, jsi::String::createFromUtf8(rt, "getSize: uri must be a string"));
    }
    
    // 提取uri参数
    try {
        auto uri = args[0].asString(rt).utf8(rt);
        auto promise = rt.global().getPropertyAsFunction(rt, "Promise");
        auto executor = jsi::Function::createFromHostFunction(
            rt,
            jsi::PropNameID::forAscii(rt, "executor"),
            2, // resolve 和 reject 两个参数
            [&rt, &turboModule, uri, count](
                jsi::Runtime& runtime,
                const jsi::Value& thisValue,
                const jsi::Value* executorArgs,
                size_t executorArgsCount) -> jsi::Value {
                
                // 获取 resolve 和 reject 函数
                jsi::Function resolve = executorArgs[0].asObject(runtime).asFunction(runtime);
                jsi::Function reject = executorArgs[1].asObject(runtime).asFunction(runtime);
                // 调用仓颉的getSize方法
                
                ImageSize imageSize = ImageLoaderBridge::getSize(uri.c_str());
                
                if(imageSize.width < 0) {
                    reject.call(runtime, jsi::String::createFromUtf8(rt, "internal error"));
                    return jsi::Value::undefined();

                }
                
                // 创建包含width和height的对象
                jsi::Object resultObj(runtime);
                resultObj.setProperty(runtime, "width", jsi::Value(imageSize.width));
                resultObj.setProperty(runtime, "height", jsi::Value(imageSize.height));
                
                // 调用 resolve 方法并传递结果对象
                resolve.call(runtime, resultObj);
                
                return jsi::Value::undefined();
            }
        );
        // 创建并返回 Promise 对象
        return promise.callAsConstructor(rt, executor);
    } catch (const std::exception& e) {
        auto promise = rt.global().getPropertyAsFunction(rt, "Promise");
        auto reject = promise.getPropertyAsFunction(rt, "reject");
        return reject.call(rt, jsi::String::createFromUtf8(rt, e.what()));
    }
}

facebook::jsi::Value ImageLoaderTurboModule::getSizeWithHeaders(facebook::jsi::Runtime& rt, facebook::react::TurboModule& turboModule, const facebook::jsi::Value* args, size_t count) {
    // 参数检查
    if (count < 2 || !args[0].isString() || !args[1].isObject()) {
        auto promise = rt.global().getPropertyAsFunction(rt, "Promise");
        auto reject = promise.getPropertyAsFunction(rt, "reject");
        return reject.call(rt, jsi::String::createFromUtf8(rt, "getSizeWithHeaders: uri must be a string and headers must be an object"));
    }
    // 提取uri和headers参数
    try {
        auto uri = args[0].asString(rt).utf8(rt);
        // 将headers对象转换为JSON字符串
        jsi::Object headersObj = args[1].asObject(rt);
        jsi::Array keys = headersObj.getPropertyNames(rt);
        std::string headersStr = "{";
        
        // 构建headers的JSON字符串
        for (size_t i = 0; i < keys.length(rt); i++) {
            if (i > 0) {
                headersStr += ",";
            }
            jsi::String key = keys.getValueAtIndex(rt, i).asString(rt);
            jsi::Value value = headersObj.getProperty(rt, key);
            headersStr += std::string("\"") + key.utf8(rt) + std::string("\":\"") + (value.isString() ? value.asString(rt).utf8(rt) : std::to_string(value.asNumber())) + std::string("\"");
        }
        headersStr += "}";
        
        auto promise = rt.global().getPropertyAsFunction(rt, "Promise");
        auto executor = jsi::Function::createFromHostFunction(
            rt,
            jsi::PropNameID::forAscii(rt, "executor"),
            2, // resolve 和 reject 两个参数
            [&rt, &turboModule, uri, headersStr, count](
                jsi::Runtime& runtime,
                const jsi::Value& thisValue,
                const jsi::Value* executorArgs,
                size_t executorArgsCount) -> jsi::Value {
                // 获取 resolve 和 reject 函数
                jsi::Function resolve = executorArgs[0].asObject(runtime).asFunction(runtime);
                jsi::Function reject = executorArgs[1].asObject(runtime).asFunction(runtime);
                // 调用仓颉的getSizeWithHeaders方法
                ImageSize imageSize = ImageLoaderBridge::getSizeWithHeaders(uri.c_str(), headersStr.c_str());
                if(imageSize.width < 0) {
                    reject.call(runtime, jsi::String::createFromUtf8(runtime, "internal error"));
                    return jsi::Value::undefined();
                }
                
                // 创建包含width和height的对象
                jsi::Object resultObj(runtime);
                resultObj.setProperty(runtime, "width", jsi::Value(imageSize.width));
                resultObj.setProperty(runtime, "height", jsi::Value(imageSize.height));
                
                // 调用 resolve 方法并传递结果对象
                resolve.call(runtime, resultObj);
                
                return jsi::Value::undefined();
            }
        );
        // 创建并返回 Promise 对象
        return promise.callAsConstructor(rt, executor);
    } catch (const std::exception& e) {
        auto promise = rt.global().getPropertyAsFunction(rt, "Promise");
        auto reject = promise.getPropertyAsFunction(rt, "reject");
        return reject.call(rt, jsi::String::createFromUtf8(rt, e.what()));
    }
}

facebook::jsi::Value ImageLoaderTurboModule::prefetchImage(facebook::jsi::Runtime& rt, facebook::react::TurboModule& turboModule, const facebook::jsi::Value* args, size_t count) {
    // 参数检查
    if (count < 1 || !args[0].isString()) {
        auto promise = rt.global().getPropertyAsFunction(rt, "Promise");
        auto reject = promise.getPropertyAsFunction(rt, "reject");
        return reject.call(rt, jsi::String::createFromUtf8(rt, "prefetchImage: uri must be a string"));
    }
    // 提取uri参数
    try {
        auto uri = args[0].asString(rt).utf8(rt);
        
        // 创建Promise对象
        auto promise = rt.global().getPropertyAsFunction(rt, "Promise");
        auto executor = jsi::Function::createFromHostFunction(
            rt,
            jsi::PropNameID::forAscii(rt, "executor"),
            2, // resolve 和 reject 两个参数
            [&rt, uri](
                jsi::Runtime& runtime,
                const jsi::Value& thisValue,
                const jsi::Value* executorArgs,
                size_t executorArgsCount) -> jsi::Value {
                // 获取 resolve 函数
                jsi::Function resolve = executorArgs[0].asObject(runtime).asFunction(runtime);
                
                // 调用同步的prefetchImage接口获取结果
                //bool result = ImageLoaderBridge::prefetchImage(uri.c_str());
                
//                // 根据结果创建返回值
//                if (result) {
//                    // 如果成功，返回true
//                    resolve.call(runtime, jsi::Value(true));
//                } else {
//                    // 如果失败，返回false
//                    resolve.call(runtime, jsi::Value(false));
//                }
                return jsi::Value::undefined();
            }
        );
        
        // 创建并返回 Promise 对象
        return promise.callAsConstructor(rt, executor);
    } catch (const std::exception& e) {
        auto promise = rt.global().getPropertyAsFunction(rt, "Promise");
        auto reject = promise.getPropertyAsFunction(rt, "reject");
        return reject.call(rt, jsi::String::createFromUtf8(rt, e.what()));
    }
}

facebook::jsi::Value ImageLoaderTurboModule::abortPrefetch(facebook::jsi::Runtime& rt, facebook::react::TurboModule& turboModule, const facebook::jsi::Value* args, size_t count) {
    // 参数检查
    if (count < 1 || !args[0].isNumber()) {
        auto promise = rt.global().getPropertyAsFunction(rt, "Promise");
        auto reject = promise.getPropertyAsFunction(rt, "reject");
        return reject.call(rt, jsi::String::createFromUtf8(rt, "abortPrefetch: uri must be a number"));
    }
    // 提取uri参数
    try {
        auto uri = static_cast<long long>(args[0].asNumber());
        
        auto promise = rt.global().getPropertyAsFunction(rt, "Promise");
        auto executor = jsi::Function::createFromHostFunction(
            rt,
            jsi::PropNameID::forAscii(rt, "executor"),
            2, // resolve 和 reject 两个参数
            [&rt, &turboModule, uri, count](
                jsi::Runtime& runtime,
                const jsi::Value& thisValue,
                const jsi::Value* executorArgs,
                size_t executorArgsCount) -> jsi::Value {
                // 获取 resolve 和 reject 函数
                jsi::Function resolve = executorArgs[0].asObject(runtime).asFunction(runtime);
                jsi::Function reject = executorArgs[1].asObject(runtime).asFunction(runtime);
                JsiPromise promise{(void*)&runtime, (void*)&resolve, (void*)&reject};
                // 调用仓颉的abortPrefetch方法
                //ImageLoaderBridge::abortPrefetch((const void*)&runtime, uri, promise);
                
                return jsi::Value::undefined();
            }
        );
        // 创建并返回 Promise 对象
        return promise.callAsConstructor(rt, executor);
    } catch (const std::exception& e) {
        auto promise = rt.global().getPropertyAsFunction(rt, "Promise");
        auto reject = promise.getPropertyAsFunction(rt, "reject");
        return reject.call(rt, jsi::String::createFromUtf8(rt, e.what()));
    }
}

facebook::jsi::Value ImageLoaderTurboModule::prefetchImageWithMetadata(facebook::jsi::Runtime& rt, facebook::react::TurboModule& turboModule, const facebook::jsi::Value* args, size_t count) {
    // 参数检查
    if (count < 1 || !args[0].isString()) {
        auto promise = rt.global().getPropertyAsFunction(rt, "Promise");
        auto reject = promise.getPropertyAsFunction(rt, "reject");
        return reject.call(rt, jsi::String::createFromUtf8(rt, "prefetchImageWithMetadata: uri must be a string"));
    }
    // 提取uri参数
    try {
        auto uri = args[0].asString(rt).utf8(rt);
        
        // 处理可选的metadata参数（如果有）
        std::string metadataStr = "{}";
        if (count >= 2 && args[1].isObject()) {
            jsi::Object metadataObj = args[1].asObject(rt);
            jsi::Array keys = metadataObj.getPropertyNames(rt);
            metadataStr = "{";
            
//            for (size_t i = 0; i < keys.length(rt); i++) {
//                if (i > 0) {
//                    metadataStr += ",";
//                }
//                jsi::String key = keys.getValueAtIndex(rt, i).asString(rt);
//                jsi::Value value = metadataObj.getProperty(rt, key);
//                metadataStr += '"' + key.utf8(rt) + '":"' + (value.isString() ? value.asString(rt).utf8(rt) : std::to_string(value.asNumber())) + '"';
//            }
            metadataStr += "}";
        }
        
        auto promise = rt.global().getPropertyAsFunction(rt, "Promise");
        auto executor = jsi::Function::createFromHostFunction(
            rt,
            jsi::PropNameID::forAscii(rt, "executor"),
            2, // resolve 和 reject 两个参数
            [&rt, &turboModule, uri, metadataStr, count](
                jsi::Runtime& runtime,
                const jsi::Value& thisValue,
                const jsi::Value* executorArgs,
                size_t executorArgsCount) -> jsi::Value {
                // 获取 resolve 和 reject 函数
                jsi::Function resolve = executorArgs[0].asObject(runtime).asFunction(runtime);
                jsi::Function reject = executorArgs[1].asObject(runtime).asFunction(runtime);
                JsiPromise promise{(void*)&runtime, (void*)&resolve, (void*)&reject};
                // 调用仓颉的prefetch方法（带metadata）
                // 注意：由于ImageLoaderBridge.h中没有prefetchWithMetadata接口，暂时使用prefetch
                ImageLoaderBridge::prefetchImageWithMetadata((void*)&runtime, uri.c_str(), metadataStr.c_str(), promise);
                
                return jsi::Value::undefined();
            }
        );
        // 创建并返回 Promise 对象
        return promise.callAsConstructor(rt, executor);
    } catch (const std::exception& e) {
        auto promise = rt.global().getPropertyAsFunction(rt, "Promise");
        auto reject = promise.getPropertyAsFunction(rt, "reject");
        return reject.call(rt, jsi::String::createFromUtf8(rt, e.what()));
    }
}

facebook::jsi::Value ImageLoaderTurboModule::queryCache(facebook::jsi::Runtime& rt, facebook::react::TurboModule& turboModule, const facebook::jsi::Value* args, size_t count) {
    // 参数检查
//    if (count < 1 || !args[0].isArray(rt)) {
//        auto promise = rt.global().getPropertyAsFunction(rt, "Promise");
//        auto reject = promise.getPropertyAsFunction(rt, "reject");
//        return reject.call(rt, jsi::String::createFromUtf8(rt, "queryCache: uris must be an array"));
//    }
    // 提取uris数组
    try {
        jsi::Array urisArray = args[0].asObject(rt).asArray(rt);
        
        // 将uris拼接成一个字符串
        std::string urisStr = "";
        for (size_t i = 0; i < urisArray.length(rt); i++) {
            if (i > 0) {
                urisStr += ",";
            }
            jsi::Value uriValue = urisArray.getValueAtIndex(rt, i);
            if (uriValue.isString()) {
                urisStr += uriValue.asString(rt).utf8(rt);
            }
        }
        
        auto promise = rt.global().getPropertyAsFunction(rt, "Promise");
        auto executor = jsi::Function::createFromHostFunction(
            rt,
            jsi::PropNameID::forAscii(rt, "executor"),
            2, // resolve 和 reject 两个参数
            [&rt, &turboModule, urisStr, count](
                jsi::Runtime& runtime,
                const jsi::Value& thisValue,
                const jsi::Value* executorArgs,
                size_t executorArgsCount) -> jsi::Value {
                // 获取 resolve 和 reject 函数
                jsi::Function resolve = executorArgs[0].asObject(runtime).asFunction(runtime);
                jsi::Function reject = executorArgs[1].asObject(runtime).asFunction(runtime);
                JsiPromise promise{(void*)&runtime, (void*)&resolve, (void*)&reject};
                // 调用仓颉的queryCache方法
                //ImageLoaderBridge::queryCache((void*)&runtime, urisStr.c_str(), promise);
                
                return jsi::Value::undefined();
            }
        );
        // 创建并返回 Promise 对象
        return promise.callAsConstructor(rt, executor);
    } catch (const std::exception& e) {
        auto promise = rt.global().getPropertyAsFunction(rt, "Promise");
        auto reject = promise.getPropertyAsFunction(rt, "reject");
        return reject.call(rt, jsi::String::createFromUtf8(rt, e.what()));
    }
}


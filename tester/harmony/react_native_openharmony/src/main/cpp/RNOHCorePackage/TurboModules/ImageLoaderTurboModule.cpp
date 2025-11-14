/**
 * Copyright (c) 2024 Huawei Technologies Co., Ltd.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE-MIT file in the root directory of this source tree.
 */

#include "ImageLoaderTurboModule.h"
#include "RNOH/ArkTSTurboModule.h"

#include "ImageLoaderBridge.h"
#include "../PromiseHolder.h"
#include <memory> // 添加memory头文件以支持std::shared_ptr
#include <thread> // 添加thread头文件以支持std::thread

#include "react/bridging/Promise.h"
#include "react/bridging/Bool.h"

// 导入ImageSize结构体
typedef struct ImageSize ImageSize;

using namespace rnoh;
using namespace facebook;

rnoh::ImageLoaderTurboModule::ImageLoaderTurboModule(
    const ArkTSTurboModule::Context ctx,
    const std::string name)
    : rnoh::ArkTSTurboModule(ctx, name) {
methodMap_ = {
//        ARK_METHOD_METADATA(getConstants, 0),
//        ARK_METHOD_METADATA(getCacheFilePath, 1),
//        ARK_ASYNC_METHOD_METADATA(getSize, 1),
//        ARK_ASYNC_METHOD_METADATA(getSizeWithHeaders, 2),
//        ARK_ASYNC_METHOD_METADATA(prefetchImage, 2),
//        ARK_ASYNC_METHOD_METADATA(abortPrefetch, 2),
//        ARK_ASYNC_METHOD_METADATA(prefetchImageWithMetadata, 3),
//        ARK_ASYNC_METHOD_METADATA(queryCache, 1)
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
    return jsi::Value::undefined();
}

facebook::jsi::Value ImageLoaderTurboModule::getSize(facebook::jsi::Runtime& rt, facebook::react::TurboModule& turboModule, const facebook::jsi::Value* args, size_t count) {
    // 参数检查
    if (count < 1 || !args[0].isString()) {
        auto promise = rt.global().getPropertyAsFunction(rt, "Promise");
        auto reject = promise.getPropertyAsFunction(rt, "reject");
        return reject.call(rt, jsi::String::createFromUtf8(rt, "getSize: uri must be a string"));
    }
    
    try {
        auto uri = args[0].asString(rt).utf8(rt);
        const auto callInvoker = dynamic_cast<ImageLoaderTurboModule *>(&turboModule)->jsInvoker_;
        
        // 创建AsyncPromise对象，使用std::pair<int32_t, int32_t>来存储width和height
        auto asyncPromise = std::make_shared<react::AsyncPromise<std::pair<int32_t, int32_t>>>(rt, callInvoker);
        auto promiseHolder = new PromiseHolder<std::pair<int32_t, int32_t>>(asyncPromise);
        
        // 直接调用ImageLoaderBridge::getSize，将promiseHolder作为第一个参数
        ImageLoaderBridge::getSize((void *)promiseHolder, uri.c_str());
        
        return asyncPromise->get(rt);
    } catch (const std::exception& e) {
        auto promise = rt.global().getPropertyAsFunction(rt, "Promise");
        auto reject = promise.getPropertyAsFunction(rt, "reject");
        return reject.call(rt, jsi::String::createFromUtf8(rt, e.what()));
    }
}

facebook::jsi::Value ImageLoaderTurboModule::getSizeWithHeaders(facebook::jsi::Runtime& rt, facebook::react::TurboModule& turboModule, const facebook::jsi::Value* args, size_t count) {
    // 参数检查
    if (count < 1 || !args[0].isString()) {
        auto promise = rt.global().getPropertyAsFunction(rt, "Promise");
        auto reject = promise.getPropertyAsFunction(rt, "reject");
        return reject.call(rt, jsi::String::createFromUtf8(rt, "getSizeWithHeaders: uri must be a string"));
    }
    
    try {
        auto uri = args[0].asString(rt).utf8(rt);
        
        // 处理headers参数（如果提供）
        std::string headersJson = "{}";
        if (count > 1 && args[1].isObject()) {
            // 使用JavaScript的JSON.stringify()方法将headers对象转换为JSON字符串
            auto jsonObj = rt.global().getPropertyAsObject(rt, "JSON");
            auto stringify = jsonObj.getPropertyAsFunction(rt, "stringify");
            auto jsonString = stringify.call(rt, args[1]);
            if (jsonString.isString()) {
                headersJson = jsonString.asString(rt).utf8(rt);
            }
        }
        
        const auto callInvoker = dynamic_cast<ImageLoaderTurboModule *>(&turboModule)->jsInvoker_;
        
        // 创建AsyncPromise对象，使用std::pair<int32_t, int32_t>来存储width和height
        auto asyncPromise = std::make_shared<react::AsyncPromise<std::pair<int32_t, int32_t>>>(rt, callInvoker);
        auto promiseHolder = new PromiseHolder<std::pair<int32_t, int32_t>>(asyncPromise);
        
        // 直接调用ImageLoaderBridge::getSizeWithHeaders，将promiseHolder作为第一个参数
        ImageLoaderBridge::getSizeWithHeaders((void *)promiseHolder, uri.c_str(), headersJson.c_str());
        
        return asyncPromise->get(rt);
    } catch (const std::exception& e) {
        auto promise = rt.global().getPropertyAsFunction(rt, "Promise");
        auto reject = promise.getPropertyAsFunction(rt, "reject");
        return reject.call(rt, jsi::String::createFromUtf8(rt, e.what()));
    }
}

facebook::jsi::Value ImageLoaderTurboModule::prefetchImage(facebook::jsi::Runtime& rt, facebook::react::TurboModule& turboModule, const facebook::jsi::Value* args, size_t count) {
    const auto callInvoker = dynamic_cast<ImageLoaderTurboModule *>(&turboModule)->jsInvoker_;
    auto asyncPromise = std::make_shared<react::AsyncPromise<bool>>(rt, callInvoker);
    auto promiseHolder = new PromiseHolder<bool>(asyncPromise);
    auto uri = args[0].asString(rt).utf8(rt);
  
    ImageLoaderBridge::prefetchImage((void *)promiseHolder, uri.c_str(), 0);

    return asyncPromise->get(rt);
}

facebook::jsi::Value ImageLoaderTurboModule::abortPrefetch(facebook::jsi::Runtime& rt, facebook::react::TurboModule& turboModule, const facebook::jsi::Value* args, size_t count) {
    // 参数检查
    if (count < 1 || !args[0].isNumber()) {
        auto promise = rt.global().getPropertyAsFunction(rt, "Promise");
        auto reject = promise.getPropertyAsFunction(rt, "reject");
        return reject.call(rt, jsi::String::createFromUtf8(rt, "abortPrefetch: requestId must be a number"));
    }
    
    try {
        auto requestId = static_cast<long long>(args[0].asNumber());
        const auto callInvoker = dynamic_cast<ImageLoaderTurboModule *>(&turboModule)->jsInvoker_;
        
        // 创建AsyncPromise对象，使用bool类型
        auto asyncPromise = std::make_shared<react::AsyncPromise<bool>>(rt, callInvoker);
        auto promiseHolder = new PromiseHolder<bool>(asyncPromise);
        
        // 直接调用ImageLoaderBridge::abortPrefetch，将promiseHolder作为第一个参数
        ImageLoaderBridge::abortPrefetch((void *)promiseHolder, requestId);
        
        return asyncPromise->get(rt);
    } catch (const std::exception& e) {
        auto promise = rt.global().getPropertyAsFunction(rt, "Promise");
        auto reject = promise.getPropertyAsFunction(rt, "reject");
        return reject.call(rt, jsi::String::createFromUtf8(rt, e.what()));
    }
}

facebook::jsi::Value ImageLoaderTurboModule::prefetchImageWithMetadata(facebook::jsi::Runtime& rt, facebook::react::TurboModule& turboModule, const facebook::jsi::Value* args, size_t count) {
    auto promise = rt.global().getPropertyAsFunction(rt, "Promise");
    auto resolve = promise.getPropertyAsFunction(rt, "resolve");
    return resolve.call(rt, jsi::Value(rt, false));
}

facebook::jsi::Value ImageLoaderTurboModule::queryCache(facebook::jsi::Runtime& rt, facebook::react::TurboModule& turboModule, const facebook::jsi::Value* args, size_t count) {
    // 参数检查
    if (count < 1 || !args[0].asObject(rt).isArray(rt)) {
        auto promise = rt.global().getPropertyAsFunction(rt, "Promise");
        auto reject = promise.getPropertyAsFunction(rt, "reject");
        return reject.call(rt, jsi::String::createFromUtf8(rt, "queryCache: uris must be an array"));
    }
    
    try {
        auto urisArray = args[0].asObject(rt).asArray(rt);
        std::vector<std::string> uris;
        
        // 将JS数组转换为C++向量
        for (size_t i = 0; i < urisArray.size(rt); i++) {
            auto uriValue = urisArray.getValueAtIndex(rt, i);
            if (uriValue.isString()) {
                uris.push_back(uriValue.asString(rt).utf8(rt));
            }
        }
        
        const auto callInvoker = dynamic_cast<ImageLoaderTurboModule *>(&turboModule)->jsInvoker_;
        
        // 创建AsyncPromise对象，使用std::string类型
        auto asyncPromise = std::make_shared<react::AsyncPromise<std::string>>(rt, callInvoker);
        auto promiseHolder = new PromiseHolder<std::string>(asyncPromise);
        
        // 将uris向量转换为适合ImageLoaderBridge::queryCache的格式
        std::string urisStr = "[";
        for (size_t i = 0; i < uris.size(); i++) {
            if (i > 0) urisStr += ",";
            urisStr += '"' + uris[i] + '"';
        }
        urisStr += "]";
        
        // 直接调用ImageLoaderBridge::queryCache，将promiseHolder作为第一个参数
        ImageLoaderBridge::queryCache((void *)promiseHolder, urisStr.c_str());
        
        return asyncPromise->get(rt);
    } catch (const std::exception& e) {
        auto promise = rt.global().getPropertyAsFunction(rt, "Promise");
        auto reject = promise.getPropertyAsFunction(rt, "reject");
        return reject.call(rt, jsi::String::createFromUtf8(rt, e.what()));
    }
}


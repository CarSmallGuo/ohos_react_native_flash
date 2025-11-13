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
    //return static_cast<ArkTSTurboModule&>(turboModule).call(rt, "getCacheFilePath", args, count);
    return jsi::Value::undefined();
}

facebook::jsi::Value ImageLoaderTurboModule::getSize(facebook::jsi::Runtime& rt, facebook::react::TurboModule& turboModule, const facebook::jsi::Value* args, size_t count) {
    // 参数检查
    if (count < 1 || !args[0].isString()) {
        auto promise = rt.global().getPropertyAsFunction(rt, "Promise");
        auto reject = promise.getPropertyAsFunction(rt, "reject");
        return reject.call(rt, jsi::String::createFromUtf8(rt, "getSize: uri must be a string"));
    }
    
    // 提取uri参数
    try {
        auto uri = args[0].asString(rt).utf8(rt);
        const auto callInvoker = dynamic_cast<ImageLoaderTurboModule *>(&turboModule)->jsInvoker_;
        
        auto promise = rt.global().getPropertyAsFunction(rt, "Promise");
        auto executor = jsi::Function::createFromHostFunction(
            rt,
            jsi::PropNameID::forAscii(rt, "executor"),
            2, // resolve 和 reject 两个参数
            [callInvoker, uri](
                jsi::Runtime& runtime,
                const jsi::Value& thisValue,
                const jsi::Value* executorArgs,
                size_t executorArgsCount) -> jsi::Value {
                
                // 获取resolve和reject函数
                auto resolvevalue = std::make_shared<jsi::Value>(executorArgs[0].asObject(runtime));
                auto rejectvalue = std::make_shared<jsi::Value>(executorArgs[1].asObject(runtime));
            
                auto resolver = [&runtime, resolvevalue, callInvoker](ImageSize imageSize) {
                    callInvoker->invokeAsync([&runtime, resolvevalue, imageSize](){
                        // 创建包含width和height的对象
                        jsi::Array resultObj(runtime, 2);
                        resultObj.setValueAtIndex(runtime, 0, jsi::Value(imageSize.width));
                        resultObj.setValueAtIndex(runtime, 1, jsi::Value(imageSize.height));
                        
                        // 调用 resolve 方法并传递结果对象
                        resolvevalue->asObject(runtime).asFunction(runtime).call(runtime, resultObj);
                    });
                };
            
                auto rejecter = [&runtime, rejectvalue, callInvoker](const std::string& error) {
                    callInvoker->invokeAsync([&runtime, rejectvalue, error](){
                        rejectvalue->asObject(runtime).asFunction(runtime).call(runtime, jsi::String::createFromUtf8(runtime, error));
                    });
                };
            
                // 保存需要的数据副本
                std::string uriCopy = uri;
                
                // 创建线程异步执行getSize操作
                std::thread([resolver, rejecter, uriCopy]() {
                    try {
                        // 在新线程中执行getSize操作
                        ImageSize imageSize = ImageLoaderBridge::getSize(uriCopy.c_str());
                        
                        if(imageSize.width < 0) {
                            rejecter("internal error");
                        } else {
                            resolver(imageSize);
                        }
                    } catch (const std::exception& e) {
                        // 在出现异常时拒绝Promise
                        rejecter(e.what());
                    }
                }).detach();
                
                // 返回undefined，JS端通过Promise获取结果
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
    if (count < 1 || !args[0].isString()) {
        auto promise = rt.global().getPropertyAsFunction(rt, "Promise");
        auto reject = promise.getPropertyAsFunction(rt, "reject");
        return reject.call(rt, jsi::String::createFromUtf8(rt, "getSizeWithHeaders: uri must be a string"));
    }
    
    // 提取uri参数和headers参数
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
        
        auto promise = rt.global().getPropertyAsFunction(rt, "Promise");
        auto executor = jsi::Function::createFromHostFunction(
            rt,
            jsi::PropNameID::forAscii(rt, "executor"),
            2, // resolve 和 reject 两个参数
            [callInvoker, uri, headersJson](
                jsi::Runtime& runtime,
                const jsi::Value& thisValue,
                const jsi::Value* executorArgs,
                size_t executorArgsCount) -> jsi::Value {
                
                // 获取resolve和reject函数
               auto resolvevalue = std::make_shared<jsi::Value>(executorArgs[0].asObject(runtime));
               auto rejectvalue = std::make_shared<jsi::Value>(executorArgs[1].asObject(runtime));
           
               auto resolver = [&runtime, resolvevalue, callInvoker](ImageSize imageSize) {
                   callInvoker->invokeAsync([&runtime, resolvevalue, imageSize](){
                       // 创建包含width和height的对象
                       jsi::Object resultObj(runtime);
                       resultObj.setProperty(runtime, "width", jsi::Value(imageSize.width));
                       resultObj.setProperty(runtime, "height", jsi::Value(imageSize.height));
                       
                       // 调用 resolve 方法并传递结果对象
                       resolvevalue->asObject(runtime).asFunction(runtime).call(runtime, resultObj);
                   });
               };
           
               auto rejecter = [&runtime, rejectvalue, callInvoker](const std::string& error) {
                   callInvoker->invokeAsync([&runtime, rejectvalue, error](){
                       rejectvalue->asObject(runtime).asFunction(runtime).call(runtime, jsi::String::createFromUtf8(runtime, error));
                   });
               };
           
               // 保存需要的数据副本
               std::string uriCopy = uri;
               std::string headersJsonCopy = headersJson;
               
               // 创建线程异步执行getSizeWithHeaders操作
               std::thread([resolver, rejecter, uriCopy, headersJsonCopy]() {
                   try {
                       // 在新线程中执行getSizeWithHeaders操作
                       ImageSize imageSize = ImageLoaderBridge::getSizeWithHeaders(uriCopy.c_str(), headersJsonCopy.c_str());

                       if(imageSize.width < 0) {
                           rejecter("internal error");
                       } else {
                           resolver(imageSize);
                       }
                   } catch (const std::exception& e) {
                       // 在出现异常时拒绝Promise
                       rejecter(e.what());
                   }
               }).detach();
                
                // 返回undefined，JS端通过Promise获取结果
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
    const auto callInvoker = dynamic_cast<ImageLoaderTurboModule *>(&turboModule)->jsInvoker_;
    auto asyncPromise = std::make_shared<react::AsyncPromise<bool>>(rt, callInvoker);
    auto promiseHolder = new PromiseHolder<bool>(asyncPromise);
    auto uri = args[0].asString(rt).utf8(rt);
  
    ImageLoaderBridge::prefetchImage((void *)promiseHolder, uri.c_str(), 0);

    return asyncPromise->get(rt);
//    // 参数检查
//    if (count < 1 || !args[0].isString()) {
//        auto promise = rt.global().getPropertyAsFunction(rt, "Promise");
//        auto reject = promise.getPropertyAsFunction(rt, "reject");
//        return reject.call(rt, jsi::String::createFromUtf8(rt, "prefetchImage: uri must be a string"));
//    }
//    
//    // 提取uri参数和可选的requestId参数
//    try {
//        auto uri = args[0].asString(rt).utf8(rt);
//        long long requestId = 0; // 默认值为0
//        if (count >= 2 && args[1].isNumber()) {
//            requestId = static_cast<long long>(args[1].asNumber());
//        }
//        
//        const auto callInvoker = dynamic_cast<ImageLoaderTurboModule *>(&turboModule)->jsInvoker_;
//        
//        // 创建Promise对象
//        auto promise = rt.global().getPropertyAsFunction(rt, "Promise");
//        
//        // 创建executor函数
//        auto executor = jsi::Function::createFromHostFunction(
//            rt,
//            jsi::PropNameID::forAscii(rt, "executor"),
//            2, // resolve 和 reject 两个参数
//            [callInvoker, uri, requestId](
//                jsi::Runtime& runtime,
//                const jsi::Value& thisValue,
//                const jsi::Value* executorArgs,
//                size_t executorArgsCount) -> jsi::Value {
//                // 获取resolve和reject函数
//                auto resolvevalue = std::make_shared<jsi::Value>(executorArgs[0].asObject(runtime));
//                auto rejectvalue = std::make_shared<jsi::Value>(executorArgs[1].asObject(runtime));
//            
//                auto resolver = [&runtime, resolvevalue, callInvoker](bool result) {
//                    callInvoker->invokeAsync([&runtime, resolvevalue,result](){
//                        resolvevalue->asObject(runtime).asFunction(runtime).call(runtime, jsi::Value(true));
//                    });
//                };
//
//                auto rejecter = [&runtime, rejectvalue, callInvoker](const std::string& error) {
//                    callInvoker->invokeAsync([&runtime, rejectvalue, error](){
//                        rejectvalue->asObject(runtime).asFunction(runtime).call(runtime, jsi::String::createFromUtf8(runtime, error));
//                    });
//                };
//            
//            
//                // 保存需要的数据副本
//                std::string uriCopy = uri;
//                double requestIdCopy = requestId;
//                
//                // 创建线程异步执行prefetchImage操作
//                std::thread([&runtime, resolver, rejecter, uriCopy, requestIdCopy]() {
//                    try {
//                        // 在新线程中执行prefetchImage操作
//                        auto result = ImageLoaderBridge::prefetchImage(uriCopy.c_str(), requestIdCopy);
//                        if (result) {
//                            // 使用Promise的resolve方法，它内部会处理线程安全问题
//                            resolver(result);
//                        } else {
//                            rejecter(std::string("error"));
//                        }
//                        
//                    } catch (const std::exception& e) {
//                        // 在出现异常时拒绝Promise
//
//                    }
//                }).detach();
//                
//                // 返回undefined，JS端通过Promise获取结果
//                return jsi::Value::undefined();
//            }
//        );
//        // 创建并返回 Promise 对象
//        return promise.callAsConstructor(rt, executor);
//    } catch (const std::exception& e) {
//        auto promise = rt.global().getPropertyAsFunction(rt, "Promise");
//        auto reject = promise.getPropertyAsFunction(rt, "reject");
//        return reject.call(rt, jsi::String::createFromUtf8(rt, e.what()));
//    }
}

facebook::jsi::Value ImageLoaderTurboModule::abortPrefetch(facebook::jsi::Runtime& rt, facebook::react::TurboModule& turboModule, const facebook::jsi::Value* args, size_t count) {
    // 参数检查
    if (count < 1 || !args[0].isNumber()) {
        auto promise = rt.global().getPropertyAsFunction(rt, "Promise");
        auto reject = promise.getPropertyAsFunction(rt, "reject");
        return reject.call(rt, jsi::String::createFromUtf8(rt, "abortPrefetch: requestId must be a number"));
    }
    
    // 提取requestId参数
    try {
        auto requestId = static_cast<long long>(args[0].asNumber());
        const auto callInvoker = dynamic_cast<ImageLoaderTurboModule *>(&turboModule)->jsInvoker_;
        
        auto promise = rt.global().getPropertyAsFunction(rt, "Promise");
        auto executor = jsi::Function::createFromHostFunction(
            rt,
            jsi::PropNameID::forAscii(rt, "executor"),
            2, // resolve 和 reject 两个参数
            [callInvoker, requestId](
                jsi::Runtime& runtime,
                const jsi::Value& thisValue,
                const jsi::Value* executorArgs,
                size_t executorArgsCount) -> jsi::Value {
                
                // 获取resolve和reject函数
                auto resolvevalue = std::make_shared<jsi::Value>(executorArgs[0].asObject(runtime));
                auto rejectvalue = std::make_shared<jsi::Value>(executorArgs[1].asObject(runtime));
            
                auto resolver = [&runtime, resolvevalue, callInvoker]() {
                    callInvoker->invokeAsync([&runtime, resolvevalue](){
                        resolvevalue->asObject(runtime).asFunction(runtime).call(runtime, jsi::Value());
                    });
                };
            
                auto rejecter = [&runtime, rejectvalue, callInvoker](const std::string& error) {
                    callInvoker->invokeAsync([&runtime, rejectvalue, error](){
                        rejectvalue->asObject(runtime).asFunction(runtime).call(runtime, jsi::String::createFromUtf8(runtime, error));
                    });
                };
            
                // 保存需要的数据副本
                long long requestIdCopy = requestId;
                
                // 创建线程异步执行abortPrefetch操作
                std::thread([resolver, rejecter, requestIdCopy]() {
                    try {
                        // 在新线程中执行abortPrefetch操作
                        ImageLoaderBridge::abortPrefetch(requestIdCopy);
                        resolver();
                    } catch (const std::exception& e) {
                        // 在出现异常时拒绝Promise
                        rejecter(e.what());
                    }
                }).detach();
                
                // 返回undefined，JS端通过Promise获取结果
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
        const auto callInvoker = dynamic_cast<ImageLoaderTurboModule *>(&turboModule)->jsInvoker_;
        
        auto promise = rt.global().getPropertyAsFunction(rt, "Promise");
        auto executor = jsi::Function::createFromHostFunction(
            rt,
            jsi::PropNameID::forAscii(rt, "executor"),
            2, // resolve 和 reject 两个参数
            [callInvoker, uri](
                jsi::Runtime& runtime,
                const jsi::Value& thisValue,
                const jsi::Value* executorArgs,
                size_t executorArgsCount) -> jsi::Value {
                
                // 获取resolve和reject函数
                auto resolvevalue = std::make_shared<jsi::Value>(executorArgs[0].asObject(runtime));
                auto rejectvalue = std::make_shared<jsi::Value>(executorArgs[1].asObject(runtime));
            
                auto resolver = [&runtime, resolvevalue, callInvoker](bool result) {
                    callInvoker->invokeAsync([&runtime, resolvevalue, result](){
                        resolvevalue->asObject(runtime).asFunction(runtime).call(runtime, jsi::Value(result));
                    });
                };
            
                auto rejecter = [&runtime, rejectvalue, callInvoker](const std::string& error) {
                    callInvoker->invokeAsync([&runtime, rejectvalue, error](){
                        rejectvalue->asObject(runtime).asFunction(runtime).call(runtime, jsi::String::createFromUtf8(runtime, error));
                    });
                };
            
                // 保存需要的数据副本
                std::string uriCopy = uri;
                
                // 创建线程异步执行prefetchImageWithMetadata操作
                std::thread([resolver, rejecter, uriCopy]() {
                    try {
                        // 在新线程中执行prefetchImageWithMetadata操作
                        //bool result = ImageLoaderBridge::prefetchImageWithMetadata(uriCopy.c_str());
                        resolver(false);
                    } catch (const std::exception& e) {
                        // 在出现异常时拒绝Promise
                        rejecter(e.what());
                    }
                }).detach();
                
                // 返回undefined，JS端通过Promise获取结果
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
    if (count < 1 || !args[0].asObject(rt).isArray(rt)) {
        auto promise = rt.global().getPropertyAsFunction(rt, "Promise");
        auto reject = promise.getPropertyAsFunction(rt, "reject");
        return reject.call(rt, jsi::String::createFromUtf8(rt, "queryCache: uris must be an array"));
    }
    
    // 提取uris数组参数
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
        
        auto promise = rt.global().getPropertyAsFunction(rt, "Promise");
        auto executor = jsi::Function::createFromHostFunction(
            rt,
            jsi::PropNameID::forAscii(rt, "executor"),
            2, // resolve 和 reject 两个参数
            [callInvoker, uris](
                jsi::Runtime& runtime,
                const jsi::Value& thisValue,
                const jsi::Value* executorArgs,
                size_t executorArgsCount) -> jsi::Value {
                
                // 获取resolve和reject函数
                auto resolvevalue = std::make_shared<jsi::Value>(executorArgs[0].asObject(runtime));
                auto rejectvalue = std::make_shared<jsi::Value>(executorArgs[1].asObject(runtime));
            
                auto resolver = [&runtime, resolvevalue, callInvoker](const std::string& resultJson) {
                    callInvoker->invokeAsync([&runtime, resolvevalue, resultJson](){
                        // 解析JSON字符串并返回结果
                        try {
                            // 使用JavaScript的JSON.parse方法将JSON字符串转换为对象
                            auto jsonObj = runtime.global().getPropertyAsObject(runtime, "JSON");
                            auto parse = jsonObj.getPropertyAsFunction(runtime, "parse");
                            jsi::Value resultObj = parse.call(runtime, jsi::String::createFromUtf8(runtime, resultJson));
                            resolvevalue->asObject(runtime).asFunction(runtime).call(runtime, resultObj);
                        } catch (const std::exception& e) {
                            // 解析失败时返回空对象
                            jsi::Object emptyObj(runtime);
                            resolvevalue->asObject(runtime).asFunction(runtime).call(runtime, emptyObj);
                        }
                    });
                };
            
                auto rejecter = [&runtime, rejectvalue, callInvoker](const std::string& error) {
                    callInvoker->invokeAsync([&runtime, rejectvalue, error](){
                        rejectvalue->asObject(runtime).asFunction(runtime).call(runtime, jsi::String::createFromUtf8(runtime, error));
                    });
                };
            
                // 保存需要的数据副本
                std::vector<std::string> urisCopy = uris;
                
                // 创建线程异步执行queryCache操作
                std::thread([resolver, rejecter, urisCopy]() {
                    try {
                        // 在新线程中执行queryCache操作
                        // 将uris向量转换为适合ImageLoaderBridge::queryCache的格式
                        // 这里假设需要构建一个逗号分隔的字符串
                        std::string urisStr = "[";
                        for (size_t i = 0; i < urisCopy.size(); i++) {
                            if (i > 0) urisStr += ",";
                            urisStr += '"' + urisCopy[i] + '"';
                        }
                        urisStr += "]";
                        
                        // 调用ImageLoaderBridge::queryCache
                        char* result = ImageLoaderBridge::queryCache(urisStr.c_str());
                        if (result != nullptr) {
                            std::string resultStr(result);
                            free(result);
                            resolver(resultStr);
                        } else {
                            resolver("{}"); // 返回空对象
                        }
                    } catch (const std::exception& e) {
                        // 在出现异常时拒绝Promise
                        rejecter(e.what());
                    }
                }).detach();
                
                // 返回undefined，JS端通过Promise获取结果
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


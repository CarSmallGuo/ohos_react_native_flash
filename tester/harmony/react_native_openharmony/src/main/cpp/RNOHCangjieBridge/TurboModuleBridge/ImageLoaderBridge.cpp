/*
 * Copyright (c) 2024 Huawei Technologies Co., Ltd.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE-MIT file in the root directory of this source tree.
 */

#include "../include/ImageLoaderBridge.h"
#include "../PromiseHolder.h"

#include "react/bridging/Promise.h"
#include "react/bridging/Bool.h"

static GetSizeCallback g_getSizeCallback = nullptr;
static GetSizeWithHeadersCallback g_getSizeWithHeadersCallback = nullptr;
static PrefetchImageCallback g_prefetchImageCallback = nullptr;
static AbortPrefetchCallback g_abortPrefetchCallback = nullptr;
static QueryCacheCallback g_queryCacheCallback = nullptr;

// 实现注册回调函数
extern "C" void registerGetSizeCallback(GetSizeCallback callback) {
    g_getSizeCallback = callback;
}

extern "C" void registerGetSizeWithHeadersCallback(GetSizeWithHeadersCallback callback) {
    g_getSizeWithHeadersCallback = callback;
}

extern "C" void registerPrefetchImageCallback(PrefetchImageCallback callback) {
    g_prefetchImageCallback = callback;
}

extern "C" void registerAbortPrefetchCallback(AbortPrefetchCallback callback) {
    g_abortPrefetchCallback = callback;
}

extern "C" void registerQueryCacheCallback(QueryCacheCallback callback) {
    g_queryCacheCallback = callback;
}

extern "C" void promiseCallBack(void* promise, bool value) {
    // 检查promise是否为空
    if (promise) {
        // 将void*转换为PromiseHolder<bool>*指针
        PromiseHolder<bool>* promiseHolder = static_cast<PromiseHolder<bool>*>(promise);
        // 获取AsyncPromise指针
        facebook::react::AsyncPromise<bool>* asyncPromise = promiseHolder->getPromise();
        // 检查AsyncPromise指针是否有效
        if (asyncPromise) {
            // 调用resolve函数传递bool值
            asyncPromise->resolve(value);
        }
        // 释放PromiseHolder对象的内存
        delete promiseHolder;
    }
}


// 实现提供给外部调用的接口，放在ImageLoaderBridge名字空间中
namespace ImageLoaderBridge {
    ImageSize getSize(const char* uri) {
        if (g_getSizeCallback != nullptr) {
            return g_getSizeCallback(uri);
        } else {
            // 如果回调未注册，返回默认值
            ImageSize defaultSize = {-1, -1};
            return defaultSize;
        }
    }

    ImageSize getSizeWithHeaders(const char* uri, const char* headers) {
        if (g_getSizeWithHeadersCallback != nullptr) {
            return g_getSizeWithHeadersCallback(uri, headers);
        } else {
            // 如果回调未注册，返回默认值
            ImageSize defaultSize = {-1, -1};
            return defaultSize;
        }
    }

    bool prefetchImage(void* promise, const char* uri, long long requestId) {
        if (g_prefetchImageCallback != nullptr) {
           return g_prefetchImageCallback(promise, uri, requestId);
        }
        return false;
    }

    void abortPrefetch(long long id) {
        if (g_abortPrefetchCallback != nullptr) {
            g_abortPrefetchCallback(id);
        }
    }

    char* queryCache(const char* uri) {
        if (g_queryCacheCallback != nullptr) {
            return g_queryCacheCallback(uri);
        } else {
            // 如果回调未注册，返回空字符串
            return nullptr;
        }
    }
}

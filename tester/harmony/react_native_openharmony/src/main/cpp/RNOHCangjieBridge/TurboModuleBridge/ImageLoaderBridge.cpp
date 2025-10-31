/*
 * Copyright (c) 2024 Huawei Technologies Co., Ltd.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE-MIT file in the root directory of this source tree.
 */

#include "RNOHCangjieBridge/TurboModuleBridge/ImageLoaderBridge.h"

static GetSizeCallback g_getSizeCallback = nullptr;
static GetSizeWithHeadersCallback g_getSizeWithHeadersCallback = nullptr;
static PrefetchImageCallback g_prefetchImageCallback = nullptr;
static AbortPrefetchCallback g_abortPrefetchCallback = nullptr;
static PrefetchImageWithMetadataCallback g_prefetchImageWithMetadataCallback = nullptr;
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

extern "C" void registerPrefetchImageWithMetadataCallback(PrefetchImageWithMetadataCallback callback) {
    g_prefetchImageWithMetadataCallback = callback;
}

extern "C" void registerQueryCacheCallback(QueryCacheCallback callback) {
    g_queryCacheCallback = callback;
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

    bool prefetchImage(const char* uri, long long requestId) {
        //if (g_prefetchImageCallback != nullptr) {
            // 调用回调函数，传入JsiPromise对象、uri和requestId
            // 注意：JsiPromise中现在存储的是React Native的Promise对象，它会处理线程安全问题
           return g_prefetchImageCallback(uri, requestId);
        // } else {
        //     // 如果回调未注册，拒绝promise
        //     jsi_promise_reject(promise, "PrefetchImage callback not registered");
        // }
    }

    void abortPrefetch(long long id) {
        if (g_abortPrefetchCallback != nullptr) {
            g_abortPrefetchCallback(id);
        }
    }

    void prefetchImageWithMetadata(const void* jsiruntime, const char* uri, const char* metadata, JsiPromise promise) {
        if (g_prefetchImageWithMetadataCallback != nullptr) {
            g_prefetchImageWithMetadataCallback(jsiruntime, uri, metadata, promise);
        } else {
            jsi_promise_reject(promise, "PrefetchImageWithMetadata callback not registered");
        }
    }

    char* queryCache(const char* uri) {
        if (g_queryCacheCallback != nullptr) {
            return g_queryCacheCallback(uri);
        } else {
            // 如果回调未注册，返回空字符串
            return NULL;
        }
    }
}

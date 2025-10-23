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
    void getSize(const void* jsiruntime, const char* uri, JsiPromise promise) {
        if (g_getSizeCallback != nullptr) {
            g_getSizeCallback(jsiruntime, uri, promise);
        } else {
            jsi_promise_reject(promise, "GetSize callback not registered");
        }
    }

    void getSizeWithHeaders(const void* jsiruntime, const char* uri, const char* headers, JsiPromise promise) {
        if (g_getSizeWithHeadersCallback != nullptr) {
            g_getSizeWithHeadersCallback(jsiruntime, uri, headers, promise);
        } else {
            jsi_promise_reject(promise, "GetSizeWithHeaders callback not registered");
        }
    }

    void prefetchImage(const void* jsiruntime, const char* uri, JsiPromise promise) {
        if (g_prefetchImageCallback != nullptr) {
            g_prefetchImageCallback(jsiruntime, uri, promise);
        } else {
            jsi_promise_reject(promise, "PrefetchImage callback not registered");
        }
    }

    void abortPrefetch(const void* jsiruntime, long long uri, JsiPromise promise) {
        if (g_abortPrefetchCallback != nullptr) {
            g_abortPrefetchCallback(jsiruntime, uri, promise);
        } else {
            jsi_promise_reject(promise, "AbortPrefetch callback not registered");
        }
    }

    void prefetchImageWithMetadata(const void* jsiruntime, const char* uri, const char* metadata, JsiPromise promise) {
        if (g_prefetchImageWithMetadataCallback != nullptr) {
            g_prefetchImageWithMetadataCallback(jsiruntime, uri, metadata, promise);
        } else {
            jsi_promise_reject(promise, "PrefetchImageWithMetadata callback not registered");
        }
    }

    void queryCache(const void* jsiruntime, const char* uris, JsiPromise promise) {
        if (g_queryCacheCallback != nullptr) {
            g_queryCacheCallback(jsiruntime, uris, promise);
        } else {
            jsi_promise_reject(promise, "QueryCache callback not registered");
        }
    }
}

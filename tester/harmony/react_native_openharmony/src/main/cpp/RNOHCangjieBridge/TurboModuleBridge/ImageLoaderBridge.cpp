/*
 * Copyright (c) 2024 Huawei Technologies Co., Ltd.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE-MIT file in the root directory of this source tree.
 */

#include "ImageLoaderBridge.h"
#include "../PromiseHolder.h"

// Static callback function pointers
static GetSizeCallback g_getSizeCallback = nullptr;
static GetSizeWithHeadersCallback g_getSizeWithHeadersCallback = nullptr;
static PrefetchImageCallback g_prefetchImageCallback = nullptr;
static AbortPrefetchCallback g_abortPrefetchCallback = nullptr;
static QueryCacheCallback g_queryCacheCallback = nullptr;

// Registration callback function implementations
extern "C" {
    void registerGetSizeCallback(GetSizeCallback callback) {
        g_getSizeCallback = callback;
    }

    void registerGetSizeWithHeadersCallback(GetSizeWithHeadersCallback callback) {
        g_getSizeWithHeadersCallback = callback;
    }

    void registerPrefetchImageCallback(PrefetchImageCallback callback) {
        g_prefetchImageCallback = callback;
    }

    void registerAbortPrefetchCallback(AbortPrefetchCallback callback) {
        g_abortPrefetchCallback = callback;
    }

    void registerQueryCacheCallback(QueryCacheCallback callback) {
        g_queryCacheCallback = callback;
    }
}

extern "C" void CJ_PromiseResolve_ImageSize(void* promiseHolder, ImageSize value){
    if (promiseHolder) {
        PromiseHolder<ImageSize>* promiseHolder = static_cast<PromiseHolder<ImageSize>*>(promiseHolder);
        facebook::react::AsyncPromise<ImageSize>* asyncPromise = promiseHolder->getPromise();
        if (asyncPromise) {
            asyncPromise->resolve(value);
        }
        delete promiseHolder;
    }
}

// 实现提供给外部调用的接口，放在ImageLoaderBridge名字空间中
namespace ImageLoaderBridge {
    void getSize(void* promiseHolder, const char* uri) {
        if (g_getSizeCallback) {
            g_getSizeCallback(promiseHolder, uri);
        } else {
            CJ_PromiseReject(promiseHolder, "GetSize callback not registered");
        }
    }

    void getSizeWithHeaders(void* promiseHolder, const char* uri, const char* headers) {
        if (g_getSizeWithHeadersCallback) {
            g_getSizeWithHeadersCallback(promiseHolder, uri, headers);
        } else {
            CJ_PromiseReject(promiseHolder, "GetSizeWithHeaders callback not registered");
        }
    }

    bool prefetchImage(void* promise, const char* uri, long long requestId) {
        if (g_prefetchImageCallback) {
            return g_prefetchImageCallback(promise, uri, requestId);
        } else {
            CJ_PromiseReject(promise, "PrefetchImage callback not registered");
            return false;
        }
    }

    void abortPrefetch(void* promiseHolder, long long id) {
        if (g_abortPrefetchCallback) {
            g_abortPrefetchCallback(promiseHolder, id);
        } else {
            CJ_PromiseReject(promiseHolder, "AbortPrefetch callback not registered");
        }
    }

    void queryCache(void* promiseHolder, const char* uri) {
        if (g_queryCacheCallback) {
            g_queryCacheCallback(promiseHolder, uri);
        } else {
            CJ_PromiseReject(promiseHolder, "QueryCache callback not registered");
        }
    }
}

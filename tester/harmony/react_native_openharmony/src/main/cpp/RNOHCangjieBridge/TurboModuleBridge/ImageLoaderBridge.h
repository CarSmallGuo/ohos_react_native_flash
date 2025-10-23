/*
 * Copyright (c) 2024 Huawei Technologies Co., Ltd.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE-MIT file in the root directory of this source tree.
 */

#ifndef IMAGE_LOADER_BRIDGE_H
#define IMAGE_LOADER_BRIDGE_H

#include <cstdint>
#include <cstring>

#include "../Promise4cj.h"

// 定义JsiPromise类型
// typedef void* JsiPromise;

// // 声明外部函数
// extern "C" {
//     void jsi_promise_resolve(JsiPromise promise, const char* result);
//     void jsi_promise_reject(JsiPromise promise, const char* error);
// }

// 定义回调函数类型
typedef void (*GetSizeCallback)(const void* jsiruntime, const char* uri, JsiPromise promise);
typedef void (*GetSizeWithHeadersCallback)(const void* jsiruntime, const char* uri, const char* headers, JsiPromise promise);
typedef void (*PrefetchImageCallback)(const void* jsiruntime, const char* uri, JsiPromise promise);
typedef void (*AbortPrefetchCallback)(const void* jsiruntime, long long uri, JsiPromise promise);
typedef void (*PrefetchImageWithMetadataCallback)(const void* jsiruntime, const char* uri, const char* metadata, JsiPromise promise);
typedef void (*QueryCacheCallback)(const void* jsiruntime, const char* uris, JsiPromise promise);

// 声明注册回调函数的接口
extern "C" {
    void registerGetSizeCallback(GetSizeCallback callback);
    void registerGetSizeWithHeadersCallback(GetSizeWithHeadersCallback callback);
    void registerPrefetchImageCallback(PrefetchImageCallback callback);
    void registerAbortPrefetchCallback(AbortPrefetchCallback callback);
    void registerPrefetchImageWithMetadataCallback(PrefetchImageWithMetadataCallback callback);
    void registerQueryCacheCallback(QueryCacheCallback callback);
}

// 声明提供给外部调用的接口，放在ImageLoaderBridge名字空间中
namespace ImageLoaderBridge {
    void getSize(const void* jsiruntime, const char* uri, JsiPromise promise);
    void getSizeWithHeaders(const void* jsiruntime, const char* uri, const char* headers, JsiPromise promise);
    void prefetchImage(const void* jsiruntime, const char* uri, JsiPromise promise);
    void abortPrefetch(const void* jsiruntime, long long uri, JsiPromise promise);
    void prefetchImageWithMetadata(const void* jsiruntime, const char* uri, const char* metadata, JsiPromise promise);
    void queryCache(const void* jsiruntime, const char* uris, JsiPromise promise);
}

#endif // IMAGE_LOADER_BRIDGE_H
/*
 * Copyright (c) 2024 Huawei Technologies Co., Ltd.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE-MIT file in the root directory of this source tree.
 */

#ifndef IMAGE_LOADER_BRIDGE_H
#define IMAGE_LOADER_BRIDGE_H

#include <cstdint>
#include <jsi/jsi.h>
#include "react/bridging/Base.h"

// ImageSize structure definition
struct ImageSize {
    int32_t width;
    int32_t height;
};

namespace facebook::react {
template <>
struct Bridging<ImageSize> {
    static jsi::Object toJs(jsi::Runtime &runtime, const ImageSize &imageSize) {
        jsi::Object result(runtime);
        result.setProperty(runtime, "width", (double)imageSize.width);
        result.setProperty(runtime, "height", (double)imageSize.height);
        return result;
    }
};
} // namespace facebook::react

// Callback function type definitions
typedef void (*GetSizeCallback)(void* promiseHolder, const char* uri);
typedef void (*GetSizeWithHeadersCallback)(void* promiseHolder, const char* uri, const char* headers);
typedef bool (*PrefetchImageCallback)(void* promise, const char* uri, long long requestId);
typedef void (*AbortPrefetchCallback)(void* promiseHolder, long long id);
typedef char* (*QueryCacheCallback)(void* promiseHolder, const char* uri);

// Registration callback function interfaces
extern "C" {
    void registerGetSizeCallback(GetSizeCallback callback);
    void registerGetSizeWithHeadersCallback(GetSizeWithHeadersCallback callback);
    void registerPrefetchImageCallback(PrefetchImageCallback callback);
    void registerAbortPrefetchCallback(AbortPrefetchCallback callback);
    void registerQueryCacheCallback(QueryCacheCallback callback);
    void CJ_PromiseResolve_ImageSize(void* promise, ImageSize value);
}

// External interface declarations in ImageLoaderBridge namespace
namespace ImageLoaderBridge {
    void getSize(void* promiseHolder, const char* uri);
    void getSizeWithHeaders(void* promiseHolder, const char* uri, const char* headers);
    bool prefetchImage(void* promise, const char* uri, long long requestId);
    void abortPrefetch(void* promiseHolder, long long id);
    void queryCache(void* promiseHolder, const char* uri);
}

#endif // IMAGE_LOADER_BRIDGE_H


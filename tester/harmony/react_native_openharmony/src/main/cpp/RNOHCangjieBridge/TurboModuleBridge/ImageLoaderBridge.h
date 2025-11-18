#ifndef IMAGE_LOADER_BRIDGE_H
#define IMAGE_LOADER_BRIDGE_H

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
    void CJ_OnImageSourceMapUpdate(double rnInstanceId, const char* remoteUri, const char* fileUri);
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
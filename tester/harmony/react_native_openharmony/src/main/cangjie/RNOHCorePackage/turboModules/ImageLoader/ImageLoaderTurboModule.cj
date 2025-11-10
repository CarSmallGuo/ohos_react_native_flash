package reactnative_ohcj.RNOHCorePackage.turboModules.ImageLoader

import reactnative_ohcj.RemoteImageLoader.*
import std.collection.HashMap
import ohos.image.ImageInfo

var turboModule: ?ImageLoaderTurboModule = None

public class ImageLoaderTurboModule {
    private  let imageLoader: RemoteImageLoader

    public init() {
        imageLoader = RemoteImageLoader(
            RemoteImageMemoryCache(128),
            RemoteImageDiskCache(128, ctx.getOrThrow().cacheDir),
            ctx.getOrThrow()
        )
    }

    public func getSize(uri: String): (Int32, Int32) {
        let imageSource: RemoteImageSource = this.imageLoader.getImageSource(uri)
        let imageInfo: ImageInfo = imageSource.getImageSource().getImageInfo()
        return (imageInfo.size.width, imageInfo.size.height)
    }

    public func getSizeWithHeaders(uri: String, headers: HashMap<String, String>): (Int32, Int32) {
        let destHeaders = HashMap<String, String>()

        if(headers["crossOrigin"] == "use-credentials") {
            destHeaders['Access-Control-Allow-Credentials'] = 'true'
        }

        if(let Some(policy) <- headers.get("referrerPolicy")) {
            destHeaders["Referrer-Policy"] = policy
        }

        let imageSource: RemoteImageSource = this.imageLoader.getImageSource(uri, headers: destHeaders)
        let imageInfo: ImageInfo = imageSource.getImageSource().getImageInfo()
        return (imageInfo.size.width, imageInfo.size.height)
    }

    public func prefetchImage(uri: String, requestId!: Int64 = 0): Bool {
        let data: Bool = this.imageLoader.prefetch(uri, requestId);
        return data;
    }

    public func queryCache(uris: Array<String>): HashMap<String, String> {
        let map = HashMap<String, String>()
        for(uri in uris) {
            if (let Some(cache) <- this.imageLoader.queryCache(uri)) {
                map[uri] = cache
            }
        }
        return map
    }

    public func abortPrefetch(requestId: Int64): Unit {
        this.imageLoader.abortPrefetch(requestId)
    }
}
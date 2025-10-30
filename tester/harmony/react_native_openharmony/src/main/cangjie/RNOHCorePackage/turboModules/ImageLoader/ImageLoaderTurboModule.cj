package reactnative_ohcj.RNOHCorePackage.turboModules.ImageLoader

import reactnative_ohcj.RemoteImageLoader.*

import std.collection.HashMap
import ohos.hilog.Hilog
import std.time.DateTime

var turboModule: ?ImageLoaderTurboModule = None

public class ImageLoaderTurboModule {

    private  let imageLoader: RemoteImageLoader

    public init() {
        imageLoader = RemoteImageLoader(
            RemoteImageMemoryCache(128),
            RemoteImageDiskCache(128, ctx.getOrThrow().uiAbilityContext.cacheDir),
            ctx.getOrThrow()
            // TODO
            // {
            //     (remoteUri, fileUri) =>
            //         ctx.rnInstance.postMessageToCpp('UPDATE_IMAGE_SOURCE_MAP', {
            //         remoteUri,
            //         fileUri,
            // }
        )
    }

    public func getSize(uri: String):(Int32, Int32) {
        let imageSource = this.imageLoader.getImageSource(uri)
        let imageInfo = imageSource.getImageSource().getImageInfo()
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

        let imageSource = this.imageLoader.getImageSource(uri, headers: destHeaders)
        let imageInfo = imageSource.getImageSource().getImageInfo()
        return (imageInfo.size.width, imageInfo.size.height)
    }

    public func prefetchImage(uri: String, requestId!: Int64 = 0): Bool {
//        let startTime = DateTime.now()
        let data = this.imageLoader.prefetch(uri, requestId);
//        let endTime = DateTime.now()
//        Hilog.error(0, "RNOH Test", "[RNOH Test] - [Cangjie] prefetch time: ${endTime - startTime}, uri: ${uri}")
        return data;
    }

    public func queryCache(uris: Array<String>): HashMap<String, String> {
        Hilog.info(0, "ImageLoaderTurboModule", "queryCache: args ${uris.toString()}")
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
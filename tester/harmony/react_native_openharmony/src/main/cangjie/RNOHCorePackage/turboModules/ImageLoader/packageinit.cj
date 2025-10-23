/**
 * Created on 2025/10/14
 */
package reactnative_ohcj.RNOHCorePackage.turboModules.ImageLoader

import reactnative_ohcj.RNOH.RNOHContext

var ctx: ?RNOHContext = None


public func packageInit(context: RNOHContext): Unit {
    ctx = context
    turboModule = ImageLoaderTurboModule()
    unsafe {
        registerGetSizeCallback(CGetSize)
        registerGetSizeWithHeadersCallback(CGetSizeWithHeaders)
        registerPrefetchImageCallback(CPrefetchImage)
        registerAbortPrefetchCallback(CAbortPrefetch)
        registerPrefetchImageWithMetadataCallback(CPrefetchImageWithMetadata)
        registerQueryCacheCallback(CQueryCache)
    }
}
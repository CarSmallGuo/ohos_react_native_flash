package reactnative_ohcj.RNOHCorePackage.turboModules.ImageLoader

/**
 * Type alias for Promise holder used in foreign function interface
 * Represents a pointer to a Promise object that can be resolved or rejected
 */
type PromiseHolder = CPointer<Unit>

/**
 * Foreign function interface declarations for ImageLoader C++ bridge
 * These functions enable communication between Cangjie and C++ code
 * for image loading operations including size retrieval, prefetching,
 * cache querying, and request abortion.
 */
foreign {
    func registerGetSizeCallback(callback: CFunc<(PromiseHolder, CString) -> Unit>): Unit
    func registerGetSizeWithHeadersCallback(callback: CFunc<(PromiseHolder, CString, CString) -> Unit>): Unit
    func registerPrefetchImageCallback(callback: CFunc<(PromiseHolder, CString, Int64) -> Unit>): Unit
    func registerAbortPrefetchCallback(callback: CFunc<(PromiseHolder, Int64) -> Unit>): Unit
    func registerQueryCacheCallback(callback: CFunc<(PromiseHolder, CString) -> Unit>): Unit
    func CJ_OnImageSourceMapUpdate(rnInstanceId: Float64, remoteUri: CString, fileUri: CString): Unit
}
package reactnative_ohcj.RemoteImageLoader

import reactnative_ohcj.RNOH.{RNOHContext, fetchDataFromUrl, FetchOptions, FetchResult}
import ohos.base.*
import ohos.file_fs.{File, FileFs}
import ohos.hilog.Hilog
import ohos.image.*
import ohos.request.agent.*
import std.collection.*
import std.collection.concurrent.*
import std.sync.*

public class RemoteImageLoader {
    private let activeRequestByUrl = ConcurrentHashMap<String, Future<FetchResult>>()
    private let activePrefetchByUrl = ConcurrentHashMap<String, Future<Bool>>()
    public let abortPrefetchByUrl = ConcurrentHashMap<Int64, Task>()

    private let memoryCache: RemoteImageMemoryCache
    private let diskCache: RemoteImageDiskCache
    private let context: RNOHContext

    public init(
        memoryCache: RemoteImageMemoryCache,
        diskCache: RemoteImageDiskCache,
        context: RNOHContext
    ) {
        this.memoryCache = memoryCache
        this.diskCache = diskCache
        this.context = context
    }

    private func fetchImage(url: String, headers!: Option<HashMap<String, String>> = None<HashMap<String, String>>): FetchResult {
        if (let Some(request) <- activeRequestByUrl.get(url)) {
            return request.get()
        }

        let options: FetchOptions = FetchOptions(headers, true)
        let result: Future<FetchResult> = spawn {
            fetchDataFromUrl(url, options: options)
        }
        activeRequestByUrl.add(url, result)

        let resultData: FetchResult = result.get()
        activeRequestByUrl.remove(url)
        return resultData
    }

    public func getImageSource(uri: String, headers!: Option<HashMap<String, String>> = None<HashMap<String, String>>): RemoteImageSource {
        if (uri.startsWith("data:")) {
            let imageSource: ImageSource = createImageSource(uri)
            return RemoteImageSource(imageSource, "")
        }

        if (this.memoryCache.has(uri)) {
            return this.memoryCache.get(uri).getOrThrow()
        }

        // If the image is being prefetched, wait until it's downloaded,
        // ignoring any errors that occur (we'll try to download it to memory instead)
        if (let Some(request) <- activePrefetchByUrl.get(uri)) {
            request.get()
        }

        if (this.diskCache.has(uri)) {
            let location = "file://${this.diskCache.getLocation(uri)}"
            let imageSource: ImageSource = createImageSource(location)
            let remoteImageSource: RemoteImageSource = RemoteImageSource(imageSource, location)
            this.memoryCache.set(uri, remoteImageSource)
            return remoteImageSource
        }

        let response: FetchResult = this.fetchImage(uri, headers: headers)

        // If more than one component tried fetching at the same time,
        // it's possible the source is now in the cache.
        // Check it first before creating a new source
        if (this.memoryCache.has(uri)) {
            return this.memoryCache.get(uri).getOrThrow()
        }

        let imageSource: ImageSource = createImageSource(String.fromUtf8(response.result.getOrThrow()))

        // NOTE: workaround for `Image` component not supporting redirects or ImageSource sources.
        // If the image is an animated GIF, we cannot convert it to a PixelMap
        // since that would display a single frame only.
        // Instead, when redirected, we attach the `location` url to the imageSource object
        // and use it as the source parameter for `Image`
        let location: String = response.headers.getOrThrow().get("location") ?? uri
        let remoteImageSource: RemoteImageSource = RemoteImageSource(imageSource, location)
        this.memoryCache.set(uri, remoteImageSource)

        if (!this.activePrefetchByUrl.contains(uri) && !this.diskCache.has(uri)) {
            spawn {
                    let fsave = spawn {
                        this.saveFile(uri, response.result.getOrThrow())
                        true
                    }
                    this.activePrefetchByUrl.add(uri, fsave)
                    fsave.get()
                    this.activePrefetchByUrl.remove(uri)
            }
        }

        return remoteImageSource
    }

    private func saveFile(uri: String, arrayBuffer: Array<UInt8>): Bool {
        let path: String = this.diskCache.getLocation(uri)
        let file: File = FileFs.open(path, mode: READ_WRITE.mode | CREATE.mode)
        FileFs.write(file.fd, arrayBuffer)
        FileFs.close(file)
        this.diskCache.set(uri, true)

        return true
    }

    public func abortPrefetch(requestId: Int64): Unit {
        if (let Some(request) <- this.abortPrefetchByUrl.remove(requestId)) {
            request.stop()
        }
    }

    public func prefetch(uri: String, requestId: Int64): Bool {
        if (this.diskCache.has(uri)) {
            return true
        }

        if (let Some(request) <- activePrefetchByUrl.get(uri)) {
            return request.get()
        }

        // Evict the image from cache if present
        if (this.memoryCache.has(uri)) {
            this.memoryCache.remove(uri)
        }

        let result: Bool = this.downloadFile(uri, requestId)
        return result
    }

    private func performDownload(url: String, filePath: String, requestId: Int64): Unit {
        try {
            let Semp = Semaphore(1)
            Semp.acquire(amount: 1)
            let downloadTask: Task = create(
                this.context.stageContext,
                Config(
                    action: Action.DOWNLOAD,
                    url: url,
                    saveas: filePath
                )
            )

            this.abortPrefetchByUrl.add(requestId, downloadTask)
            let callback = DownloadCallback(this, requestId, Semp)

            downloadTask.on("response", callback)
            downloadTask.start()

            // 这里会等downloadTask激活response后再执行
            Semp.acquire(amount: 1)
            return
        } catch (e: Exception) {
            Hilog.error(0, "RemoteImageLoader", "performDownload err: ${e.toString()}")
        }
    }

    private func downloadFile(uri: String, requestId: Int64): Bool {
        let path: String = this.diskCache.getLocation(uri)
        let tempPath = path + "_tmp"

        try {
            // Download to a temporary location to avoid risks of corrupted files from incomplete downloads, 
            // as request.downloadFile does not clean up failed downloads automatically.
            if (FileFs.access(tempPath)) {
                FileFs.unlink(tempPath)
            }
            this.performDownload(uri, tempPath, requestId)
            FileFs.moveFile(tempPath, path)
            this.diskCache.set(uri, true)

            return true
        } catch (error: Exception) {
            Hilog.error(0, "RemoteImageLoader", "downloadFile uri: ${uri}, path: ${path}, errinfo: ${error.toString()}")
            return false
        }
    }

    public func queryCache(uri: String): Option<String> {
        if (this.diskCache.has(uri)) {
            return Some<String>("disk")
        }

        if (this.memoryCache.has(uri)) {
            return Some<String>("memory")
        }

        return None<String>
    }

    public func getPrefetchResult(uri: String): String {
        if (this.diskCache.has(uri)) {
            return "file://${this.diskCache.getLocation(uri)}"
        }
        return uri
    }
}

class DownloadCallback <: Callback1Argument<HttpResponseMessage> {
    public let loader: RemoteImageLoader
    public let requestId: Int64
    private let semp: Semaphore

    public init(loader: RemoteImageLoader, requestId: Int64, semp: Semaphore) {
        this.loader = loader
        this.requestId = requestId
        this.semp = semp
    }

    public open func invoke(res: HttpResponseMessage): Unit {
        this.loader.abortPrefetchByUrl.remove(this.requestId)

        semp.release(amount: 1)
        if (res.statusCode != 200) {
            throw Exception("download fail: ${res.statusCode}")
        }
    }
}

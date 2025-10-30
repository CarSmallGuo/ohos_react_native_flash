package reactnative_ohcj.RemoteImageLoader

internal import std.collection.*
internal import std.console.*

import ohos.file_fs.*
import std.regex.*
import std.fs.*
import std.time.*
import ohos.hilog.Hilog
import std.time.*

let EMPTY_CACHE_KEY: String = ""

public class RemoteImageDiskCache <: RemoteImageCache<Bool> {

    private var cacheDir: String = ""
    
    public init(maxSize: Int64, cacheDir: String) {
        super(maxSize)
        this.cacheDir = cacheDir

        let starttime = DateTime.now()

        Directory.walk(cacheDir, {
            info =>
                this.set(info.name.replace("//", ""), true)
                true
        })
        let totaltime = (DateTime.now() - starttime).toMicroseconds()
        Hilog.info(0, "RemoteImageDiskCache", "${cacheDir} initalize ${this.size()} cost ${totaltime} microseconds")
    }

    public func remove(key: String): Unit {
        let cachedKey = this.getCacheKey(key)
        if(this.data.contains(cachedKey)) {
        
            FileFs.unlink(cachedKey)
            this.data.remove(cachedKey)
        }
    }

    public func clear(): Unit {
       this.data.removeIf( {
           key, _ =>
               let cachedKey = this.getCacheKey(key)
               FileFs.unlink(cachedKey)
               true
       })
    }

    public func set(key: String, value: Bool): Unit {
        let cachedKey = this.getCacheKey(key);
        if (cachedKey.isEmpty()) {
            //console.warn('Cache key not provided, not using cache');
            return;
        }
        // Hilog.info(0, "RemoteImageDiskCache", "set cache ${cachedKey} ,value ${value}")
        return super.set(cachedKey, value);
    }

    public func has(key: String): Bool {
        let cachedKey = this.getCacheKey(key);
        Hilog.info(0, "RemoteImageDiskCache", "get cache ${cachedKey}")

        if (super.has(cachedKey)) {
            try {
                Hilog.info(0, "RemoteImageDiskCache", "get cache in disk ${getFilePath(cachedKey)}")
                return FileFs.stat(this.getFilePath(cachedKey)).isFile();
            } catch (e: Exception) {
                Hilog.error(0, "RemoteImageDiskCache", "get cache ${cachedKey} error: ${e.toString()}")
                return false
            }
        }
        return false;
    }

      // this method does not check if the file exists and is also used to determine file path for prefetch
    public func getLocation(key: String): String {
        let cachedKey = this.getCacheKey(key);
        return this.getFilePath(cachedKey);
    }

    private func getFilePath(key: String): String {
        return this.cacheDir + "/" + key
    }

    private func getCacheKey(uri: String): String {
        let reg = Regex("[^a-zA-Z0-9 -]")
        reg.replaceAll(uri, "")
    }

}


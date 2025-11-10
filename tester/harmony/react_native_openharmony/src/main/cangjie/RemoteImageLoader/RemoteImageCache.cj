package reactnative_ohcj.RemoteImageLoader

import std.sync.*

public open class RemoteImageCache<T> {
    protected let data: TinyLinkedHashMap<String, T>
    protected let maxSize: Int64
    protected let readWriteLock = ReadWriteLock()

    public init(maxSize: Int64) {
        this.data = TinyLinkedHashMap<String, T>(maxSize)
        this.maxSize = maxSize
    }

    public open func set(key: String, value: T): Unit {
        synchronized(readWriteLock.writeLock) {
            this.data.add(key, value)
            // Check if memoryCache size exceeds maxSize, and if so, remove the oldest entry
            if (this.data.size > this.maxSize) {
                data.removeFirst()
            }
        }
    }

    public open func get(key: String): ?T {
        synchronized(readWriteLock.readLock) {
            return this.data.get(key)
        }
    }

    public open func has(key: String): Bool {
        synchronized(readWriteLock.readLock) {
            return this.data.contains(key)
        }
    }

    public open func remove(key: String): Unit {
        synchronized(readWriteLock.writeLock) {
            this.data.remove(key)
        }
    }

    public open func clear(): Unit {
        synchronized(readWriteLock.writeLock) {
            this.data.clear()
        }
    }

    public open func size(): Int64 {
        synchronized(readWriteLock.readLock) {
            return this.data.size
        }
    }
}

public class RemoteImageMemoryCache <: RemoteImageCache<RemoteImageSource> {
    public init(maxSize: Int64) {
        super(maxSize)
    }
}

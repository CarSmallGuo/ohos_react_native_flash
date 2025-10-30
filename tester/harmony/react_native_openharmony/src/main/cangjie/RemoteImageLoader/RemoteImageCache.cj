package reactnative_ohcj.RemoteImageLoader

internal import std.collection.*

public open class RemoteImageCache<T> {
    protected var data: TinyLinkedHashMap<String, T> = TinyLinkedHashMap<String, T>()
    protected var maxSize: Int64 = 0

    public init(maxSize: Int64) {
        this.data = TinyLinkedHashMap<String, T>()
        this.maxSize = maxSize
    }

    public open func set(key: String, value: T) {
        this.data.add(key, value)

        // Check if memoryCache size exceeds maxSize, and if so, remove the oldest entry
        // TODO
        if(this.data.size > this.maxSize) {
            data.removeFirst()
        }
    }

    public open func get(key: String): ?T {
        return this.data.get(key)
    }

    public open func has(key: String): Bool {
        return this.data.contains(key)
    }

    public open func remove(key: String): Unit {
        this.data.remove(key)
    }

    public open func clear() {
        this.data.clear()
    }

    public open func size(): Int64 {
        return this.data.size
    }
}

public class RemoteImageMemoryCache <: RemoteImageCache<RemoteImageSource> {
     public init(maxSize: Int64) {
        super(maxSize)
    }
}

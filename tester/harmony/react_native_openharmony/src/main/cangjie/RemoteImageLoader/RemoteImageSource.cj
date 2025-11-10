package reactnative_ohcj.RemoteImageLoader

internal import ohos.base.*
import ohos.image.*

public class RemoteImageSource {
    private let pixelMap: ?PixelMap = None<PixelMap>
    private let imageSource: ImageSource
    private let location: String

    public init(imageSource: ImageSource, location: String) {
        this.imageSource = imageSource
        this.location = location
    }

    public func getImageSource(): ImageSource {
        return this.imageSource
    }

    public func getLocation(): String {
        return this.location
    }
}


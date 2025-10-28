package reactnative_ohcj.RemoteImageLoader

internal import ohos.base.*
import ohos.*
internal import ohos.resource_manager.*
import ohos.image.*

public class RemoteImageSource {
    private var pixelMap: ?PixelMap = None<PixelMap>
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

    // Note: asynchronous call is removed
//    public func getPixelMap(): PixelMap {
//        if(let Some(map) <- pixelMap) {
//            return map
//        }
//        return this.createPixelMap()
//    }

    // Note: asynchronous call is removed
//    private func createPixelMap(): PixelMap {
//        var pixelMap: PixelMap =
//            if (this.imageSource.getFrameCount() == 1) {
//                this.imageSource.createPixelMap()
//            } else {
//                throw Exception("Cannot create a PixelMap for an animated image")
//            }
//
//        this.pixelMap = Some(pixelMap)
//        return pixelMap
//    }
}


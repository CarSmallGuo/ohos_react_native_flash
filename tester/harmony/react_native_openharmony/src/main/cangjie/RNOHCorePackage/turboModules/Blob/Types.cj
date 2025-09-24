/**
 * Created on 2025/9/23
 */
package reactnative_ohcj.RNOHCorePackage.turboModules.Blob

// BlobMetadata = {
//   blobId: string,
//   offset: number,
//   size: number,
//   name?: string,
//   type?: string,
//   lastModified?: number,
// }

@C
public struct BlobMetadata {
    let blobId: CString
    let offset: Int64
    let size: Int64
    let name: CString
    let `type`: CString
    let lastModified: Int64

    public init(id: CString, offset: Int64, size: Int64, name: CString, `type`: CString, lastModified: Int64) {
        this.blobId = id
        this.offset = offset
        this.size = size
        this.name = name
        this.`type` = `type`
        this.lastModified = lastModified
    }
}
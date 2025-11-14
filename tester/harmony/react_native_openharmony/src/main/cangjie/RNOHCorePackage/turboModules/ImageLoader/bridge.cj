/*
 * Copyright (c) 2024 Huawei Technologies Co., Ltd.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE-MIT file in the root directory of this source tree.
 */

package reactnative_ohcj.RNOHCorePackage.turboModules.ImageLoader

import std.io.*
import std.collection.HashMap
import std.regex.*
import stdx.encoding.json.stream.*
import ohos.hilog.Hilog

// Define the ImageSize structure.
@C
struct ImageSize {
    let width: Int32
    let height: Int32

    init(width: Int32, height: Int32) {
        this.width = width
        this.height = height
    }
}

@C
func CGetSize(uri: CString): ImageSize {
    if (let Some(module) <- turboModule) {
        try {
            let result = module.getSize(uri.toString())
            return ImageSize(Int32(result[0]), Int32(result[1]))
        } catch (e: Exception) {
            // Return default value when an exception occurs.
            return ImageSize(-1, -1)
        }
    } else {
        // Return default value when the module is not initialized.
        return ImageSize(-1, -1)
    }
}

@C
func CGetSizeWithHeaders(uri: CString, headers: CString): ImageSize {
    if (turboModule.isNone()) {
        // Return default value when the module is not initialized.
        return ImageSize(-1, -1)
    }

    let module = turboModule.getOrThrow()
    try {
        let headerString = headers.toString()
        let headerMap = HashMap<String, String>.fromJson(
            JsonReader(ByteBuffer(unsafe{ headerString.rawData() }))
        )

        let result = module.getSizeWithHeaders(uri.toString(), headerMap)
        // Return the ImageSize structure directly.
        return ImageSize(result[0], result[1])
    } catch (e: Exception) {
        // Return default value when an exception occurs.
        return ImageSize(-1, -1)
    }
}

@C
func CPrefetchImage(promise: CPointer<Unit>, uri: CString, requestId: Int64): Bool {
    let source = uri.toString()
    spawn {
        if (let Some(module) <- turboModule) {
            try {
                let result = module.prefetchImage(source, requestId: requestId)
                unsafe { promiseCallBack(promise, result) }
            } catch (e: Exception) {
                Hilog.error(0, "CPrefetchImage", e.toString())
            }
        }
    }

    return false
}

@C
func CAbortPrefetch(uri: Int64): Unit {
    if (let Some(module) <- turboModule) {
        module.abortPrefetch(uri)
    }
}

/*
 * uris: JSON string array.
 */
@C
func CQueryCache(uris: CString): CPointer<Byte> {
    if (let Some(module) <- turboModule) {
        try {
            // Use JSON.parse to parse the JSON string array.
            // Use the regular expression to extract all string values from the JSON string array.
            // Match all strings enclosed in double quotes in the JSON array.
            let regex = Regex("\"([^\"]*)\"")
            let maches = regex.findAll(uris.toString(), group: false)
            let arrUri = Array<String>(maches.size, repeat: "")
            for (i in 0..maches.size) {
                let matchstring = maches[i].matchString()
                arrUri[i] = matchstring[1..matchstring.size - 1]
            }

            let result = module.queryCache(arrUri)
            let sb = StringBuilder()
            sb.append("{")
            var it = result.iterator()
            while (true) {
                if (let Some(value) <- it.next()) {
                    sb.append("\"")
                    sb.append(value[0])
                    sb.append("\":")
                    sb.append("\"")
                    sb.append(value[1])
                    sb.append("\"")
                    if (it.next().isSome()) {
                        sb.append(",")
                    }
                } else {
                    break;
                }
            }

            sb.append("}")
            // need to free
            return unsafe { LibC.mallocCString(sb.toString()).getChars() }
        } catch (e: Exception) {
            return CPointer<Byte>()
        }
    }
    return CPointer<Byte>()
}


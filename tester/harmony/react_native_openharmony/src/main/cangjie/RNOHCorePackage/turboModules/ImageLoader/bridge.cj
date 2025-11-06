/*
 * Copyright (c) 2024 Huawei Technologies Co., Ltd.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE-MIT file in the root directory of this source tree.
 */

package reactnative_ohcj.RNOHCorePackage.turboModules.ImageLoader

import ohos.hilog.Hilog

import std.io.*
import std.collection.HashMap
import std.regex.*

import stdx.encoding.json.stream.*

// 定义ImageSize结构体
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
            return ImageSize(
                Int32(result[0]),
                Int32(result[1])
            )
        } catch (e: Exception) {
            // 发生异常时返回默认值
            return ImageSize(-1, -1)
        }
    } else {
        // 模块未初始化时返回默认值
        return ImageSize(-1, -1)
    }
}

@C
func CGetSizeWithHeaders(uri: CString, headers: CString): ImageSize {

    if (let Some(module) <- turboModule) {
        try {
            let headerString = headers.toString()
            let headerMap = HashMap<String, String>.fromJson(JsonReader(ByteBuffer(unsafe{headerString.rawData()})))

            let result = module.getSizeWithHeaders(uri.toString(), headerMap)
            // 直接返回ImageSize结构体
            return ImageSize(result[0], result[1])
        } catch (e: Exception) {
            // 发生异常时返回默认值
            return ImageSize(-1, -1)
        }
    } else {
        // 模块未初始化时返回默认值
        return ImageSize(-1, -1)
    }
}

@C
func CPrefetchImage(uri: CString, requestid: Int64): Bool {
    let _uri = uri.toString()
    if (let Some(module) <- turboModule) {
        try {
            let result = module.prefetchImage(_uri, requestId: requestid)
            return result
        } catch (e: Exception) {
            Hilog.error(0, "CPrefetchImage", e.toString())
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
 * uris: Json类型的字符串数组
 */
@C
func CQueryCache(uris: CString): CPointer<Byte> {
    if (let Some(module) <- turboModule) {
        try {
            // 
            // 使用JSON.parse解析JSON字符串数组
            // 使用正则表达式从JSON字符串数组中提取所有字符串值
            // 匹配JSON数组中所有用双引号包围的字符串
            let regex = Regex("\"([^\"]*)\"")
            let maches = regex.findAll(uris.toString(), group: false)
            let arr_uri = Array<String>(maches.size, {i => String()})
            for (i in 0..maches.size) {
                let matchstring = maches[i].matchString()
                arr_uri[i] = matchstring[1..matchstring.size - 1]
            }

            let result = module.queryCache(arr_uri)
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
            Hilog.info(0, "CQueryCache", "CQueryCache result ${sb}")
            // need to free
            return unsafe { LibC.mallocCString(sb.toString()).getChars() }
        } catch (e: Exception) {
            return CPointer<Byte>()
        }
    }
    return CPointer<Byte>()
}


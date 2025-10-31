/*
 * Copyright (c) 2024 Huawei Technologies Co., Ltd.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE-MIT file in the root directory of this source tree.
 */

package reactnative_ohcj.RNOHCorePackage.turboModules.ImageLoader

import reactnative_ohcj.Bridging.*
import stdx.encoding.json.stream.*
import std.io.*
import std.collection.HashMap
import std.regex.*
import ohos.hilog.Hilog

let err: CString = unsafe { LibC.mallocCString("package ImageLoader should init first") }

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
            let headerMap = unsafe { HashMap<String, String>.fromJson(JsonReader(ByteBuffer(headerString.rawData()))) }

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
    //let promisebox = Promise(promise)
    let _uri = uri.toString()
    //spawn {
        Hilog.info(0, "CPrefetchImage", "start prefetchimage ${_uri}")
        if (let Some(module) <- turboModule) {
            try {
                let result = module.prefetchImage(_uri, requestId: requestid)
                Hilog.info(0, "CPrefetchImage", "end prefetchimage ${_uri}")
                return result

                // 使用promise返回结果
                //let r = promisebox.resolve(result)
                //Hilog.info(0, "CPrefetchImage", "resolve ${r}")
            } catch (e: Exception) {
                // 发生异常时拒绝promise
                //promise.reject(e.toString())
            }
        } else {
            // 模块未初始化时拒绝promise
            //promise.reject(err)
        }
    return false
    //}
}

@C
func CAbortPrefetch(uri: Int64): Unit {
    if (let Some(module) <- turboModule) {
        module.abortPrefetch(uri)
    }
}

@C
func CPrefetchImageWithMetadata(jsiruntime: CPointer<Unit>, uri: CString, metadata: CString, promise: JsiPromise): Unit {
    if (let Some(module) <- turboModule) {
        try {
            //module.prefetchImageWithMetadata(uri.toString(), metadata.toString())
            unsafe {
                let result = createJsiValue(jsiruntime, false)
                promise.resolve(result)
                // TODO： 资源释放
            }
        } catch (e: Exception) {
            promise.reject(e.toString())
        }
    } else {
        promise.reject(err)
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
            Hilog.info(0, "ImageLoaderTurboModule", "querycache result: ${sb}")
            // need to free
            return unsafe { LibC.mallocCString(sb.toString()).getChars() }
        } catch (e: Exception) {
            return CPointer<Byte>()
        }
    }
    return CPointer<Byte>()
}



class Promise{
    let data: JsiPromise

    init(data: JsiPromise) {
        this.data = data
    }

    func resolve(value: Bool): Int32 {
        data.resolve(value)
    }
}
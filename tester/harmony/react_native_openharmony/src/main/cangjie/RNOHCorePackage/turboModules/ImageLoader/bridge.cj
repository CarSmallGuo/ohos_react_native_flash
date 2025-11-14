/*
 * Copyright (c) 2024 Huawei Technologies Co., Ltd.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE-MIT file in the root directory of this source tree.
 */

package reactnative_ohcj.RNOHCorePackage.turboModules.ImageLoader

import std.io.*
import std.collection.HashMap
import stdx.encoding.json.stream.*
import reactnative_ohcj.Bridge.*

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
func CGetSize(promise:PromiseHolder, uri: CString): Unit {
    let strUri = uri.toString()
    if (let Some(module) <- turboModule) {
        spawn{
            try{
                let result = module.getSize(strUri)
                unsafe {CJ_PromiseResolve_ImageSize(promise, ImageSize(result[0], result[1]))}
            }catch(e: Exception) {
                PromiseReject(promise, e.toString())
            }
        }
    }
}

@C
func CGetSizeWithHeaders(promise: PromiseHolder, uri: CString, headers: CString): Unit {
    let headerString = headers.toString()
    if (let Some(module) <- turboModule) {
        spawn{
            try{
                let headerMap = HashMap<String, String>.fromJson(JsonReader(ByteBuffer(unsafe{ headerString.rawData() })))
                let result = module.getSizeWithHeaders(uri.toString(), headerMap)
                unsafe {CJ_PromiseResolve_ImageSize(promise, ImageSize(result[0], result[1]))}
            }catch(e: Exception) {
                PromiseReject(promise, e.toString())
            }
        }
    }
}

@C
func CPrefetchImage(promise: PromiseHolder, uri: CString, requestid: Int64): Unit {
    let strUri = uri.toString()
    spawn {
        if (let Some(module) <- turboModule) {
            try {
                let result = module.prefetchImage(strUri, requestId: requestid)
                // 这里应该有处理result的代码，可能需要调用promiseResolve或其他函数
                PromiseResolve(promise, result)
            } catch (e: Exception) {
                PromiseReject(promise, e.toString())
            }
        }
    }
}

@C
func CAbortPrefetch(promise: PromiseHolder, id: Int64): Unit {
    if (let Some(module) <- turboModule) {
        spawn {
            try {
                module.abortPrefetch(id)
                // 这里应该有处理成功情况的代码，可能需要调用promiseResolve或其他函数
                PromiseResolve(promise, true)
            }catch(e: Exception) {
                PromiseReject(promise, e.toString())
            }
        }
    }
}

/*
 * uris: Json类型的字符串数组
 */
@C
func CQueryCache(promise: PromiseHolder, uri: CString): Unit {
    let strUri = uri.toString()
    spawn {
        if (let Some(module) <- turboModule) {
            try {
                let result = module.queryCache(strUri)
                PromiseResolve(promise, result)
            } catch (e: Exception) {
                PromiseReject(promise, e.toString())
            }
        }
    }
}


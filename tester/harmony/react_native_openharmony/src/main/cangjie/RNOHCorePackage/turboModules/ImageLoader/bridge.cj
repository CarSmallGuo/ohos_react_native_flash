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
import stdx.encoding.json.{JsonObject, JsonInt, JsonArray}

@C
func CGetSize(promise: PromiseHolder, uri: CString): Unit {
    let strUri = uri.toString()
    if (let Some(module) <- turboModule) {
        spawn {
            try {
                let result = module.getSize(strUri)
                let resultArray = JsonArray()
                resultArray.add(JsonInt(Int64(result[0])))
                resultArray.add(JsonInt(Int64(result[1])))
                PromiseResolve(promise, resultArray)
            } catch (e: Exception) {
                PromiseReject(promise, e.toString())
            }
        }
    }
}

@C
func CGetSizeWithHeaders(promise: PromiseHolder, uri: CString, headers: CString): Unit {
    let uriString = uri.toString()
    let headerString = headers.toString()
    if (let Some(module) <- turboModule) {
        spawn {
            try {
                let headerMap = HashMap<String, String>.fromJson(JsonReader(ByteBuffer(unsafe{ headerString.rawData() })))
                let result = module.getSizeWithHeaders(uriString, headerMap)
                let resultJson = JsonObject()
                resultJson.put("width", JsonInt(Int64(result[0])))
                resultJson.put("height", JsonInt(Int64(result[1])))
                PromiseResolve(promise, resultJson)
            } catch (e: Exception) {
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
                PromiseResolve(promise, result[0])
                let cacheLocation = result[1]
                unsafe {
                    CJ_OnImageSourceMapUpdate(rnInstanceId, LibC.mallocCString(strUri), LibC.mallocCString(cacheLocation))
                }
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
                PromiseResolve(promise, true)
            } catch (e: Exception) {
                PromiseReject(promise, e.toString())
            }
        }
    }
}

// uris: JSON string array.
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


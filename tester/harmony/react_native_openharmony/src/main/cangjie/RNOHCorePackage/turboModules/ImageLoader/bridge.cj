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

let err: CString = unsafe{LibC.mallocCString("package ImageLoader should init first")}

@C
func CGetSize(jsiruntime: CPointer<Unit>, uri: CString, promise: JsiPromise): Unit {
    if(let Some(module) <- turboModule) {
        try {
            //let result = module.getSize(uri.toString())
            let result = [1,2]
            unsafe {
                let resultArray = createJsiArray(jsiruntime, 2u64)
                let element1 = createJsiValue(jsiruntime, Float64(result[0]))
                let element2 = createJsiValue(jsiruntime, Float64(result[1]))
                setJsiArrayElement(jsiruntime, resultArray, 0, element1)
                setJsiArrayElement(jsiruntime, resultArray, 1, element2)
                promise.resolve(resultArray)
                // TODO： 资源释放
            }
        }catch(e: Exception) {
            promise.reject(e.toString())
        }
    } else {
        promise.reject(err)
    }
}

@C
func CGetSizeWithHeaders(jsiruntime: CPointer<Unit>, uri: CString, headers: CString, promise: JsiPromise): Unit {
    if(let Some(module) <- turboModule) {
        try {
            let headerString = headers.toString()
            let headerMap = unsafe { HashMap<String, String>.fromJson(JsonReader(ByteBuffer(headerString.rawData())))}

            let result = module.getSizeWithHeaders(uri.toString(), headerMap)
            // headers 应该是map
            unsafe {
                let resultArray = createJsiArray(jsiruntime, 2)
                let element1 = createJsiValue(jsiruntime, Float64(result[0]))
                let element2 = createJsiValue(jsiruntime, Float64(result[1]))
                setJsiArrayElement(jsiruntime, resultArray, 0, element1)
                setJsiArrayElement(jsiruntime, resultArray, 1, element2)
                promise.resolve(resultArray)
                // TODO： 资源释放
            }
        }catch(e: Exception) {
            promise.reject(e.toString())
        }
    } else {
        promise.reject(err)
    }
}

@C
func CPrefetchImage(jsiruntime: CPointer<Unit>, uri: CString, promise: JsiPromise): Unit {
    if(let Some(module) <- turboModule) {
        try {
            module.prefetchImage(uri.toString())
            unsafe {
                let result = createJsiValue(jsiruntime, true)
                promise.resolve(result)
                // TODO： 资源释放
            }
        }catch(e: Exception) {
            promise.reject(e.toString())
        }
    } else {
        promise.reject(err)
    }
}

@C
func CAbortPrefetch(jsiruntime: CPointer<Unit>, uri: Int64, promise: JsiPromise): Unit {
    if(let Some(module) <- turboModule) {
        try {
            module.abortPrefetch(uri)
            unsafe {
                let result = createJsiValue(jsiruntime, true)
                promise.resolve(result)
                // TODO： 资源释放
            }
        }catch(e: Exception) {
            promise.reject(e.toString())
        }
    } else {
        promise.reject(err)
    }
}

@C
func CPrefetchImageWithMetadata(jsiruntime: CPointer<Unit>, uri: CString, metadata: CString, promise: JsiPromise): Unit {
    if(let Some(module) <- turboModule) {
        try {
            //module.prefetchImageWithMetadata(uri.toString(), metadata.toString())
            unsafe {
                let result = createJsiValue(jsiruntime, false)
                promise.resolve(result)
                // TODO： 资源释放
            }
        }catch(e: Exception) {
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
func CQueryCache(jsiruntime: CPointer<Unit>, uris: CString, promise: JsiPromise): Unit {
    if(let Some(module) <- turboModule) {
        try {
            // 
            let uri_array = uris.toString().split(",")
            let result = module.queryCache(uri_array)
            unsafe {
                let resultObj = createJsiObject(jsiruntime)
                for(item in result) {
                    let value = createJsiValue(jsiruntime, item[1])
                    setJsiObjectProperty(jsiruntime, resultObj, item[0], value)
                }
                promise.resolve(resultObj)
                // TODO： 资源释放
            }
        }catch(e: Exception) {
            promise.reject(e.toString())
        }
    } else {
        promise.reject(err)
    }
}

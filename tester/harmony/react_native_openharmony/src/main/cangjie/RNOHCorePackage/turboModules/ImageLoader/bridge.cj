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

// 定义ImageSize结构体
@C
struct ImageSize{
    let width: Int32
    let height: Int32

    init(width: Int32, height: Int32){
        this.width = width
        this.height = height
    }
}

@C
func CGetSize(uri: CString): ImageSize {
    if(let Some(module) <- turboModule) {
        try {
            let result = module.getSize(uri.toString())
            return ImageSize(
                 Int32(result[0]),
                 Int32(result[1])
            )
        }catch(e: Exception) {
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
    if(let Some(module) <- turboModule) {
        try {
            let headerString = headers.toString()
            let headerMap = unsafe { HashMap<String, String>.fromJson(JsonReader(ByteBuffer(headerString.rawData())))} 

            let result = module.getSizeWithHeaders(uri.toString(), headerMap)
            // 直接返回ImageSize结构体
            return ImageSize(result[0], result[1])
        }catch(e: Exception) {
            // 发生异常时返回默认值
            return ImageSize(-1, -1)
        }
    } else {
        // 模块未初始化时返回默认值
        return ImageSize(-1, -1)
    }
}

@C
func CPrefetchImage(uri: CString): Bool {
    if(let Some(module) <- turboModule) {
        try {
            let result = module.prefetchImage(uri.toString())
            // 直接返回布尔值
            return result
        }catch(e: Exception) {
            // 发生异常时返回false
            return false
        }
    } else {
        // 模块未初始化时返回false
        return false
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

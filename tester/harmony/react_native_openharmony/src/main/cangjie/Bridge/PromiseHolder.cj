/**
 * Created on 2025/11/13
 */
package reactnative_ohcj.Bridge

import std.collection.HashMap
import stdx.encoding.json.*

public type PromiseHolder = CPointer<Unit>

foreign {
    func CJ_PromiseResolveBool(promise: PromiseHolder, value: Bool): Unit
    func CJ_PromiseResolveString(promise: PromiseHolder, value: CString): Unit
    func CJ_PromiseResolveInt32(promise: PromiseHolder, value: Int32): Unit
    func CJ_PromiseResolveDouble(promise: PromiseHolder, value: Float64): Unit
    func CJ_PromiseReject(promise: PromiseHolder, errorMessage: CString): Unit
    func CJ_PromiseResolveObject(promise: PromiseHolder, value: CString): Unit;
}

public func PromiseReject(promise: PromiseHolder, errMsg: String): Unit {
    unsafe {
        let cErrMsg = LibC.mallocCString(errMsg)
        CJ_PromiseReject(promise, cErrMsg)
        LibC.free(cErrMsg)
    }    
}

public func PromiseResolve(promise: PromiseHolder, value: Bool): Unit {
    unsafe{
        CJ_PromiseResolveBool(promise, value)
    }
}

public func PromiseResolve(promise: PromiseHolder, value: String): Unit {
    unsafe{
        let cValue = LibC.mallocCString(value)
        CJ_PromiseResolveString(promise, cValue)
        LibC.free(cValue)
    }
}

public func PromiseResolve(promise: PromiseHolder, value: Int32): Unit {
    unsafe{
        CJ_PromiseResolveInt32(promise, value)
    }
}

public func PromiseResolve(promise: PromiseHolder, value: Float64): Unit {
    unsafe{
        CJ_PromiseResolveDouble(promise, value)
    }
}

public func PromiseResolve(promise: PromiseHolder, value: Array<String>): Unit {
    let jsonValues = Array<JsonValue>(value.size, {i => JsonString(value[i])})
    let jsonString = JsonArray(jsonValues).toString()
    unsafe {
        let cJsonString = LibC.mallocCString(jsonString)
        CJ_PromiseResolveObject(promise, cJsonString)
        LibC.free(cJsonString)
    }

}

public func PromiseResolve(promise: PromiseHolder, data: HashMap<String, String>): Unit {
    let jsonValues = HashMap<String, JsonValue>()
    for((key, value) in data) {
        jsonValues.add(key, JsonString(value))
    }
    let jsonString = JsonObject(jsonValues).toString()
        unsafe {
        let cJsonString = LibC.mallocCString(jsonString)
        CJ_PromiseResolveObject(promise, cJsonString)
        LibC.free(cJsonString)
    }
}
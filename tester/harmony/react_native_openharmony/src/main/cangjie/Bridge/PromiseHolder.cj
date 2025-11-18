/**
 * Created on 2025/11/13
 */
package reactnative_ohcj.Bridge

import std.collection.HashMap
import stdx.encoding.json.*
import ohos.cert.DataBlob

public type PromiseHolder = CPointer<Unit>

@C
struct CJ_Object {
    let data: CPointer<Unit>
    let valueKind: Int32
    init(data: CPointer<Unit>, valueKind: Int32) {
        this.data = data
        this.valueKind = valueKind
    }
}

let CJ_UndefinedKind = 0i32
let CJ_NullKind = 1i32
let CJ_BooleanKind = 2i32
let CJ_NumberKind = 3i32
let CJ_SymbolKind = 4i32
let CJ_PointerKind = 4i32 // Alias for SymbolKind
let CJ_BigIntKind = 5i32
let CJ_StringKind = 6i32
let CJ_ObjectKind = 7i32

foreign {
    func CJ_PromiseResolve(promise: PromiseHolder, value: CJ_Object): Unit
    func CJ_PromiseReject(promise: PromiseHolder, errorMessage: CString): Unit
}

public func PromiseReject(promise: PromiseHolder, errMsg: String): Unit {
    unsafe {
        let cErrMsg = LibC.mallocCString(errMsg)
        CJ_PromiseReject(promise, cErrMsg)
    }
}

public func PromiseResolve(promise: PromiseHolder): Unit {
    unsafe {
        CJ_PromiseResolve(promise, CJ_Object(CPointer<Unit>(), CJ_UndefinedKind))
    }
}

public func PromiseResolve(promise: PromiseHolder, value: Bool): Unit {
    unsafe {
        let cValue = LibC.malloc<Bool>(count: 1)
        cValue.write(value)
        CJ_PromiseResolve(promise, CJ_Object(CPointer<Unit>(cValue), CJ_BooleanKind))
    }
}

public func PromiseResolve(promise: PromiseHolder, value: String): Unit {
    unsafe {
        let cValue = LibC.mallocCString(value).getChars()
        CJ_PromiseResolve(promise, CJ_Object(CPointer<Unit>(cValue), CJ_StringKind))
    }
}

public func PromiseResolve(promise: PromiseHolder, value: Int32): Unit {
    unsafe {
        let cValue = LibC.malloc<Int32>(count: 1)
        cValue.write(value)
        CJ_PromiseResolve(promise, CJ_Object(CPointer<Unit>(cValue), CJ_NumberKind))
    }
}


public func PromiseResolve(promise: PromiseHolder, data: HashMap<String, String>): Unit {
    let jsonValues = HashMap<String, JsonValue>()
    for ((key, value) in data) {
        jsonValues.add(key, JsonString(value))
    }
    let jsonString = JsonObject(jsonValues).toString()
    unsafe {
        let cJsonString = LibC.mallocCString(jsonString).getChars()
        CJ_PromiseResolve(promise, CJ_Object(CPointer<Unit>(cJsonString), CJ_ObjectKind))
    }
}

public func PromiseResolve(promise: PromiseHolder, data: HashMap<String, ?String>): Unit {
    let jsonValues = HashMap<String, JsonValue>()
    for ((key, value) in data) {
        if(let Some(v) <- value) {
            jsonValues.add(key, JsonString(v))
        } else {
            jsonValues.add(key, JsonNull())
        }
    }
    let jsonString = JsonObject(jsonValues).toString()
    unsafe {
        let cJsonString = LibC.mallocCString(jsonString).getChars()
        CJ_PromiseResolve(promise, CJ_Object(CPointer<Unit>(cJsonString), CJ_ObjectKind))
    }
}

public func PromiseResolve(promise: PromiseHolder, data: JsonValue): Unit {
    let jsonString = data.toString()
    unsafe {
        let cJsonString = LibC.mallocCString(jsonString).getChars()
        CJ_PromiseResolve(promise, CJ_Object(CPointer<Unit>(cJsonString), CJ_ObjectKind))
    }
}

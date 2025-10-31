/**
 * Created on 2025/9/22
 */
package reactnative_ohcj.Bridging

@C
public struct JsiPromise{
    let _promise: CPointer<Unit>
    let _call: CPointer<Unit>
    let _reject: CPointer<Unit>

    init(promise: CPointer<Unit>, call: CPointer<Unit>, reject: CPointer<Unit>) {
        this._promise = promise
        this._call = call
        this._reject = reject
    }

    // 新增：使用JsiValue解析resolvePromise
    public func resolve(value: JsiValue) {
        unsafe {
            jsi_promise_resolve_with_jsi_value(this, value)
        }
    }

    public func resolve(value: Bool): Int32 {
        unsafe {
            jsi_promise_resolve_boolean(this, value)
        }
    }

    public func reject(error: CString) {
        unsafe {
            jsi_promise_reject(this, error)
        }
    }

    public func reject(error: String) {
        unsafe {
            let info = LibC.mallocCString(error)
            jsi_promise_reject(this, info)
            LibC.free(info)
        }
    }
}

foreign {
    // 解析Promise
    func jsi_promise_resolve(promise: JsiPromise, value: CPointer<Unit>, valueKind: Int64): Unit
    
    // 新增：使用JsiValue解析Promise
    func jsi_promise_resolve_with_jsi_value(promise: JsiPromise, value: JsiValue): Unit
    
    // 拒绝Promise
    func jsi_promise_reject(promise: JsiPromise, error: CString): Unit

    func jsi_promise_resolve_boolean(promise: JsiPromise, value: Bool): Int32
}
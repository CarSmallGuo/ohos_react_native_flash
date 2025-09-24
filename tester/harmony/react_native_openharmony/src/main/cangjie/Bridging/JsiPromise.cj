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

    public func resolve(value: CPointer<Unit>, valueKind: Int64) {
        unsafe {
            jsi_promise_resolve(this, value, valueKind)
        }
    }

    public func reject(error: CString) {
        unsafe {
            jsi_promise_reject(this, error)
        }
    }
}

foreign {
    // 解析Promise
    func jsi_promise_resolve(promise: JsiPromise, value: CPointer<Unit>, valueKind: Int64): Unit
    
    // 拒绝Promise
    func jsi_promise_reject(promise: JsiPromise, error: CString): Unit
}
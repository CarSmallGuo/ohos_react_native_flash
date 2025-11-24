/**
 * Created on 2025/9/15
 */
package reactnative_ohcj

internal import ohos.ark_interop.JSModule
internal import ohos.ark_interop.JSContext
internal import ohos.ark_interop.JSCallInfo
internal import ohos.ark_interop.JSValue
internal import cj_res_react_native_openharmony.app


import ohos.hilog.*

func initGlobalFuncs(runtime: JSContext, callInfo: JSCallInfo): JSValue {
    Hilog.info(0, "reactnative_ohcj",  "init gloval cangjie API")

    unsafe {
        set_callback_of_cjlog(cjlog)
    }

    return runtime.undefined().toJSValue()
}

let EXPORT_MODULE = JSModule.registerModule {
    runtime, exports => exports["initGlobalFuncs"] = runtime.function(initGlobalFuncs).toJSValue()
}

foreign func set_callback_of_cjlog(f: CFunc<(CString) -> Unit>): Unit

@C
func cjlog(str: CString): Unit {
    let logInfo = str.toString()
    Hilog.info(0, "cangjie API", logInfo)
    return
}



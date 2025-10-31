#include "Promise4cj.h"
#include <react/nativemodule/core/ReactCommon/TurboModuleUtils.h>
#include <memory>

using namespace  facebook;
using namespace facebook::react;
using namespace facebook::jsi;

extern "C" {

    JsiPromise* jsi_promise_create(void * runtime, void* call, void* reject) {
        auto promise = new JsiPromise;
        promise->runtime = runtime;
        // 使用传入的call和reject函数指针
        promise->_call = call;
        promise->_reject = reject;
        return promise;
    }

    // 注意：在实际应用中，可能需要修改函数签名以传入Runtime对象
    // 例如：void jsi_promise_resolve(JsiPromise promise, jsi::Runtime* runtime, const void* value, int valuekind)
//    void jsi_promise_resolve(JsiPromise promise, const void* value, int valuekind) {
//        // 安全检查，避免空指针访问
//        if (value == nullptr || promise.runtime == nullptr) {
//            return;
//        }
//        
//        // 直接使用promise结构体，不需要指针解引用
//        //auto cppPromise = static_cast<Promise*>(promise._promise);
//        auto runtime = static_cast<Runtime*>(promise.runtime);
//        // 根据valuekind参数（对应jsi::Value::ValueKind枚举）处理不同类型的值
//        switch (valuekind) {
//            case 0: // UndefinedKind
//            case 1: // NullKind
//            case 2: // BooleanKind
//            case 3: // NumberKind
//            case 4: // SymbolKind
//            case 5: // BigIntKind
//            case 6: // StringKind
//                // 将promise._call转换为jsi::Function并调用
//                if (promise._call != nullptr) {
//                    // 将call指针转换为jsi::Function
//                    auto jsFunction = static_cast<Function*>(promise._call);
//                    
//                    // 注意：根据JsiPromise结构体定义，没有runtime成员
//                    // 在React Native中，Runtime对象通常是通过函数参数传递的
//                    // 建议修改函数签名以传入Runtime对象：
//                    // void jsi_promise_resolve(JsiPromise promise, jsi::Runtime* runtime, const void* value, int valuekind)
//                    
//                    // 在当前实现中，我们无法直接获取Runtime对象
//                    // 因此，我们使用Promise类的resolve方法作为备选方案
//                    std::string result((char*)value);
//                    jsFunction->call(*runtime, jsi::String::createFromUtf8(*runtime, result));
//                    //cppPromise->resolve(*static_cast<const Value*>(value));
//                }
//                break;
//            
//            case 7: // ObjectKind
//            default: {
//                // 默认处理方式：直接使用传入的值
//                //cppPromise->resolve(*static_cast<const Value*>(value)); // 传递value的解引用
//                break;
//            }
//        }
//    }

    // Promise 解析函数（接受JsiValue参数）
    void jsi_promise_resolve_with_jsi_value(JsiPromise promise, struct JsiValue* jsiValue) {
        // 安全检查，避免空指针访问
        if (jsiValue == nullptr || promise.runtime == nullptr || jsiValue->internalValue == nullptr) {
            return;
        }
        
        // 将promise._call转换为jsi::Function并调用
        if (promise._call != nullptr) {
            // 获取JSI运行时和内部值
            auto runtime = static_cast<Runtime*>(promise.runtime);
            auto jsFunction = static_cast<Function*>(promise._call);
            auto internalValue = static_cast<Value*>(jsiValue->internalValue);
            
            // 调用resolve函数，传入JSI值
            jsFunction->call(*runtime, *internalValue);
        }
    }

    // Promise 解析函数（接受布尔值参数）
    int jsi_promise_resolve_boolean(JsiPromise promise, bool value) {
        // 安全检查，避免空指针访问
        if (promise._call != nullptr) {
            try {
                // 将_call视为facebook::react::Promise对象指针
                auto cppPromise = static_cast<facebook::react::Promise*>(promise._call);
            
                cppPromise->resolve(value);
                //cppPromise->allowRelease();
                return 1;
            } catch (...) {
                // 捕获所有异常，防止崩溃
                return 0;
            }
        }
        return 2;
    }

    void jsi_promise_reject(JsiPromise promise, const char* error) {
        // 安全检查，避免空指针访问
        if (error == nullptr || promise._reject == nullptr) {
            return;
        }

        try {
            // 将_reject视为facebook::react::Promise对象指针
            auto cppPromise = static_cast<facebook::react::Promise*>(promise._reject);
            cppPromise->reject(error);
        } catch (...) {
            // 捕获所有异常，防止崩溃
        }
    }
}

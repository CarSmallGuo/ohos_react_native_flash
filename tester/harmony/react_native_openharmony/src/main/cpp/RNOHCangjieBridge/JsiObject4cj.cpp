//
// JsiObject4cj.cpp - JSI对象操作C接口实现
//

#include "JsiObject4cj.h"
#include <jsi/jsi.h>
#include <string.h>
#include <vector>

using namespace facebook;

// C++帮助函数：获取内部的jsi::Value对象
static jsi::Value* getInternalValue(struct JsiValue* value) {
    if (!value) return nullptr;
    return static_cast<jsi::Value*>(value->internalValue);
}

// C++帮助函数：获取内部的jsi::Runtime对象
static jsi::Runtime* getInternalRuntime(void* runtime) {
    if (!runtime) return nullptr;
    return static_cast<jsi::Runtime*>(runtime);
}

// C++帮助函数：创建JsiValue包装器
static struct JsiValue* createJsiValueWrapper(jsi::Value* internalValue, struct JsiRuntime* runtime) {
    if (!internalValue || !runtime) return nullptr;
    
    struct JsiValue* wrapper = (struct JsiValue*)malloc(sizeof(struct JsiValue));
    if (!wrapper) return nullptr;
    
    wrapper->internalValue = internalValue;
    wrapper->runtime = runtime;
    
    return wrapper;
}

// 创建一个空对象
struct JsiValue* jsiObject_create(struct JsiRuntime* runtime) {
    if (!runtime) return nullptr;
    
    jsi::Runtime* internalRuntime = getInternalRuntime(runtime);
    if (!internalRuntime) return nullptr;
    
    try {
        jsi::Value* internalValue = new jsi::Value(jsi::Object(*internalRuntime));
        return createJsiValueWrapper(internalValue, runtime);
    } catch (...) {
        return nullptr;
    }
}

// 从现有JsiValue获取对象
struct JsiValue* jsiObject_fromValue(struct JsiValue* value) {
    if (!value || !jsiValue_isObject(value)) {
        return nullptr;
    }
    
    // 返回原始值，但增加引用计数（如果有必要）
    // 在这个简单实现中，我们只是返回原始值的副本
    struct JsiValue* result = (struct JsiValue*)malloc(sizeof(struct JsiValue));
    if (!result) return nullptr;
    
    result->internalValue = value->internalValue;
    result->runtime = value->runtime;
    
    return result;
}

// 设置对象的属性
void jsiObject_setProperty(struct JsiValue* object, const char* name, struct JsiValue* value) {
    if (!object || !name || !value || !jsiValue_isObject(object)) {
        return;
    }
    
    jsi::Runtime* runtime = getInternalRuntime(object->runtime);
    jsi::Value* internalObject = getInternalValue(object);
    jsi::Value* internalValue = getInternalValue(value);
    
    if (!runtime || !internalObject || !internalValue) {
        return;
    }
    
    try {
        internalObject->asObject(*runtime).setProperty(*runtime, name, *internalValue);
    } catch (...) {
        // 忽略异常
    }
}

// 获取对象的属性
struct JsiValue* jsiObject_getProperty(struct JsiValue* object, const char* name) {
    if (!object || !name || !jsiValue_isObject(object)) {
        return nullptr;
    }
    
    jsi::Runtime* runtime = getInternalRuntime(object->runtime);
    jsi::Value* internalObject = getInternalValue(object);
    
    if (!runtime || !internalObject) {
        return nullptr;
    }
    
    try {
        jsi::Value* resultValue = new jsi::Value(
            internalObject->asObject(*runtime).getProperty(*runtime, name)
        );
        return createJsiValueWrapper(resultValue, object->runtime);
    } catch (...) {
        return nullptr;
    }
}

// 检查对象是否具有指定属性
bool jsiObject_hasProperty(struct JsiValue* object, const char* name) {
    if (!object || !name || !jsiValue_isObject(object)) {
        return false;
    }
    
    jsi::Runtime* runtime = getInternalRuntime(object->runtime);
    jsi::Value* internalObject = getInternalValue(object);
    
    if (!runtime || !internalObject) {
        return false;
    }
    
    try {
        return internalObject->asObject(*runtime).hasProperty(*runtime, name);
    } catch (...) {
        return false;
    }
}

// 删除对象的属性
bool jsiObject_deleteProperty(struct JsiValue* object, const char* name) {
    if (!object || !name || !jsiValue_isObject(object)) {
        return false;
    }
    
    jsi::Runtime* runtime = getInternalRuntime(object->runtime);
    jsi::Value* internalObject = getInternalValue(object);
    
    if (!runtime || !internalObject) {
        return false;
    }
    
    try {
        // 使用设置属性为undefined的方式替代删除属性
        internalObject->asObject(*runtime).setProperty(*runtime, name, jsi::Value::undefined());
        return true;
    } catch (...) {
        return false;
    }
}

// 获取对象的所有属性名称
const char** jsiObject_getPropertyNames(struct JsiValue* object, size_t* outCount) {
    if (!object || !outCount || !jsiValue_isObject(object)) {
        *outCount = 0;
        return nullptr;
    }
    
    jsi::Runtime* runtime = getInternalRuntime(object->runtime);
    jsi::Value* internalObject = getInternalValue(object);
    
    if (!runtime || !internalObject) {
        *outCount = 0;
        return nullptr;
    }
    
    try {
        jsi::Array propertyNames = internalObject->asObject(*runtime).getPropertyNames(*runtime);
        size_t count = propertyNames.size(*runtime);
        
        const char** names = (const char**)malloc(sizeof(const char*) * count);
        if (!names) {
            *outCount = 0;
            return nullptr;
        }
        
        for (size_t i = 0; i < count; ++i) {
            jsi::String jsString = propertyNames.getValueAtIndex(*runtime, i).getString(*runtime);
            std::string str = jsString.utf8(*runtime);
            
            char* nameCopy = (char*)malloc(str.length() + 1);
            if (!nameCopy) {
                // 释放已分配的内存
                for (size_t j = 0; j < i; ++j) {
                    free((void*)names[j]);
                }
                free(names);
                *outCount = 0;
                return nullptr;
            }
            
            strcpy(nameCopy, str.c_str());
            names[i] = nameCopy;
        }
        
        *outCount = count;
        return names;
    } catch (...) {
        *outCount = 0;
        return nullptr;
    }
}

// 释放jsiObject_getPropertyNames返回的属性名称数组
void jsiObject_releasePropertyNames(const char** names, size_t count) {
    if (!names) return;
    
    for (size_t i = 0; i < count; ++i) {
        free((void*)names[i]);
    }
    
    free(names);
}

// 创建一个数组
struct JsiValue* jsiObject_createArray(struct JsiRuntime* runtime) {
    if (!runtime) return nullptr;
    
    jsi::Runtime* internalRuntime = getInternalRuntime(runtime);
    if (!internalRuntime) return nullptr;
    
    try {
        jsi::Value* internalValue = new jsi::Value(jsi::Array(*internalRuntime, 0));
        return createJsiValueWrapper(internalValue, runtime);
    } catch (...) {
        return nullptr;
    }
}

// 获取数组长度
size_t jsiObject_getArrayLength(struct JsiValue* array) {
    if (!array || !jsiValue_isObject(array)) {
        return 0;
    }
    
    jsi::Runtime* runtime = getInternalRuntime(array->runtime);
    jsi::Value* internalArray = getInternalValue(array);
    
    if (!runtime || !internalArray) {
        return 0;
    }
    
    try {
        return internalArray->asObject(*runtime).asArray(*runtime).size(*runtime);
    } catch (...) {
        return 0;
    }
}

// 设置数组元素
void jsiObject_setArrayElement(struct JsiValue* array, size_t index, struct JsiValue* value) {
    if (!array || !value || !jsiValue_isObject(array)) {
        return;
    }
    
    jsi::Runtime* runtime = getInternalRuntime(array->runtime);
    jsi::Value* internalArray = getInternalValue(array);
    jsi::Value* internalValue = getInternalValue(value);
    
    if (!runtime || !internalArray || !internalValue) {
        return;
    }
    
    try {
        jsi::Array jsArray = internalArray->asObject(*runtime).asArray(*runtime);
        jsArray.setValueAtIndex(*runtime, index, *internalValue);
    } catch (...) {
        // 忽略异常
    }
}

// 获取数组元素
struct JsiValue* jsiObject_getArrayElement(struct JsiValue* array, size_t index) {
    if (!array || !jsiValue_isObject(array)) {
        return nullptr;
    }
    
    jsi::Runtime* runtime = getInternalRuntime(array->runtime);
    jsi::Value* internalArray = getInternalValue(array);
    
    if (!runtime || !internalArray) {
        return nullptr;
    }
    
    try {
        jsi::Array jsArray = internalArray->asObject(*runtime).asArray(*runtime);
        jsi::Value* resultValue = new jsi::Value(jsArray.getValueAtIndex(*runtime, index));
        return createJsiValueWrapper(resultValue, array->runtime);
    } catch (...) {
        return nullptr;
    }
}

// 函数回调包装器
struct FunctionCallbackContext {
    void* userContext;
    struct JsiValue* (*callback)(void*, struct JsiValue*, struct JsiValue**, size_t);
    struct JsiRuntime* runtime;
};

// JSI函数回调实现
//static jsi::Value jsFunctionCallback(jsi::Runtime& runtime, const jsi::Value& thisValue, const jsi::Value* args, size_t count) {
//    // 获取回调上下文
//    FunctionCallbackContext* context = static_cast<FunctionCallbackContext*>(
//        args[count].asObject(runtime).getProperty(runtime, "context").getObject(runtime).asHostObject(runtime)
//    );
//    
//    // 转换参数
//    std::vector<struct JsiValue*> jsiArgs;
//    jsiArgs.reserve(count);
//    
//    for (size_t i = 0; i < count; ++i) {
//        jsi::Value* internalValue = new jsi::Value(args[i]);
//        struct JsiValue* wrapper = createJsiValueWrapper(internalValue, context->runtime);
//        if (wrapper) {
//            jsiArgs.push_back(wrapper);
//        }
//    }
//    
//    // 转换this值
//    jsi::Value* internalThisValue = new jsi::Value(thisValue);
//    struct JsiValue* thisWrapper = createJsiValueWrapper(internalThisValue, context->runtime);
//    
//    // 调用用户回调
//    struct JsiValue* result = context->callback(
//        context->userContext,
//        thisWrapper,
//        jsiArgs.data(),
//        jsiArgs.size()
//    );
//    
//    // 释放资源
//    for (auto arg : jsiArgs) {
//        jsiValue_destroy(arg);
//    }
//    jsiValue_destroy(thisWrapper);
//    
//    // 转换结果
//    if (result) {
//        jsi::Value* internalResult = getInternalValue(result);
//        jsi::Value jsiResult = *internalResult;
//        jsiValue_destroy(result);
//        return jsiResult;
//    }
//    
//    return jsi::Value::undefined();
//}

// 创建一个函数对象
//struct JsiValue* jsiObject_createFunction(
//    struct JsiRuntime* runtime,
//    const char* name,
//    void* context,
//    struct JsiValue* (*callback)(void* context, struct JsiValue* thisValue, struct JsiValue** args, size_t argsCount)
//) {
//    if (!runtime || !callback) {
//        return nullptr;
//    }
//    
//    jsi::Runtime* internalRuntime = getInternalRuntime(runtime);
//    if (!internalRuntime) {
//        return nullptr;
//    }
//    
//    try {
//        // 创建回调上下文
//        auto callbackContext = std::make_shared<FunctionCallbackContext>();
//        callbackContext->userContext = context;
//        callbackContext->callback = callback;
//        callbackContext->runtime = runtime;
//        
//        // 创建函数对象
//        jsi::Function func = jsi::Function::createFromHostFunction(
//            *internalRuntime,
//            jsi::PropNameID::forAscii(*internalRuntime, name ? name : ""),
//            1, // 至少有一个额外的参数用于传递上下文
//            [callbackContext](jsi::Runtime& runtime, const jsi::Value& thisValue, const jsi::Value* args, size_t count) {
//                // 这里处理实际的调用
//                return jsFunctionCallback(runtime, thisValue, args, count);
//            }
//        );
//        
//        // 存储上下文到函数对象中
//        jsi::Object contextObj = jsi::Object(*internalRuntime);
//        contextObj.setPropertyAsHostObject(*internalRuntime, "context", callbackContext);
//        
//        jsi::Value* internalValue = new jsi::Value(func);
//        return createJsiValueWrapper(internalValue, runtime);
//    } catch (...) {
//        return nullptr;
//    }
//}

// 调用对象的方法
//struct JsiValue* jsiObject_callMethod(
//    struct JsiValue* object,
//    const char* methodName,
//    struct JsiValue** args,
//    size_t argsCount
//) {
//    if (!object || !methodName || !jsiValue_isObject(object)) {
//        return nullptr;
//    }
//    
//    struct JsiValue* method = jsiObject_getProperty(object, methodName);
//    if (!method) {
//        return nullptr;
//    }
//    
//    struct JsiValue* result = jsiObject_callFunction(method, object, args, argsCount);
//    jsiValue_destroy(method);
//    
//    return result;
//}

// 调用函数对象
//struct JsiValue* jsiObject_callFunction(
//    struct JsiValue* function,
//    struct JsiValue* thisValue,
//    struct JsiValue** args,
//    size_t argsCount
//) {
//    if (!function || !jsiValue_isObject(function)) {
//        return nullptr;
//    }
//    
//    jsi::Runtime* runtime = getInternalRuntime(function->runtime);
//    jsi::Value* internalFunction = getInternalValue(function);
//    
//    if (!runtime || !internalFunction) {
//        return nullptr;
//    }
//    
//    try {
//        // 转换this值
//        jsi::Value jsiThisValue;
//        if (thisValue && jsiValue_isObject(thisValue)) {
//            jsiThisValue = *getInternalValue(thisValue);
//        } else {
//            jsiThisValue = jsi::Value::undefined();
//        }
//        
//        // 转换参数
//        std::vector<jsi::Value> jsiArgs;
//        jsiArgs.reserve(argsCount);
//        
//        for (size_t i = 0; i < argsCount; ++i) {
//            if (args[i]) {
//                jsiArgs.push_back(*getInternalValue(args[i]));
//            } else {
//                jsiArgs.push_back(jsi::Value::undefined());
//            }
//        }
//        
//        // 调用函数
//        jsi::Value result = internalFunction->asObject(*runtime).asFunction(*runtime).call(
//            *runtime,
//            jsiThisValue,
//            jsiArgs.data(),
//            jsiArgs.size()
//        );
//        
//        jsi::Value* internalResult = new jsi::Value(result);
//        return createJsiValueWrapper(internalResult, function->runtime);
//    } catch (...) {
//        return nullptr;
//    }
//}

// 创建一个代理对象
//struct JsiValue* jsiObject_createProxy(
//    struct JsiRuntime* runtime,
//    struct JsiValue* target,
//    struct JsiValue* handler
//) {
//    if (!runtime || !target || !handler || !jsiValue_isObject(target) || !jsiValue_isObject(handler)) {
//        return nullptr;
//    }
//    
//    jsi::Runtime* internalRuntime = getInternalRuntime(runtime);
//    jsi::Value* internalTarget = getInternalValue(target);
//    jsi::Value* internalHandler = getInternalValue(handler);
//    
//    if (!internalRuntime || !internalTarget || !internalHandler) {
//        return nullptr;
//    }
//    
//    try {
//        // 使用global.Proxy创建代理对象
//        jsi::Object global = internalRuntime->global();
//        jsi::Function proxyConstructor = global.getPropertyAsFunction(*internalRuntime, "Proxy");
//        
//        jsi::Value result = proxyConstructor.call(
//            *internalRuntime,
//            *internalTarget,
//            *internalHandler
//        );
//        
//        jsi::Value* internalResult = new jsi::Value(result);
//        return createJsiValueWrapper(internalResult, runtime);
//    } catch (...) {
//        return nullptr;
//    }
//}

//// 检查对象是否是构造函数
//bool jsiObject_isConstructor(struct JsiValue* object) {
//    if (!object || !jsiValue_isObject(object)) {
//        return false;
//    }
//    
//    jsi::Runtime* runtime = getInternalRuntime(object->runtime);
//    jsi::Value* internalObject = getInternalValue(object);
//    
//    if (!runtime || !internalObject) {
//        return false;
//    }
//    
//    try {
//        // 尝试将对象转换为函数并调用new操作符
//        jsi::Function func = internalObject->asObject(*runtime).asFunction(*runtime);
//        return func.isConstructor(*runtime);
//    } catch (...) {
//        return false;
//    }
//}

// 使用new操作符调用构造函数
//struct JsiValue* jsiObject_new(
//    struct JsiValue* constructor,
//    struct JsiValue** args,
//    size_t argsCount
//) {
//    if (!constructor || !jsiValue_isObject(constructor)) {
//        return nullptr;
//    }
//    
//    jsi::Runtime* runtime = getInternalRuntime(constructor->runtime);
//    jsi::Value* internalConstructor = getInternalValue(constructor);
//    
//    if (!runtime || !internalConstructor) {
//        return nullptr;
//    }
//    
//    try {
//        // 转换参数
//        std::vector<jsi::Value> jsiArgs;
//        jsiArgs.reserve(argsCount);
//        
//        for (size_t i = 0; i < argsCount; ++i) {
//            if (args[i]) {
//                jsiArgs.push_back(*getInternalValue(args[i]));
//            } else {
//                jsiArgs.push_back(jsi::Value::undefined());
//            }
//        }
//        
//        // 调用构造函数
//        jsi::Value result = internalConstructor->asObject(*runtime).asFunction(*runtime).callAsConstructor(
//            *runtime,
//            jsiArgs.data(),
//            jsiArgs.size()
//        );
//        
//        jsi::Value* internalResult = new jsi::Value(result);
//        return createJsiValueWrapper(internalResult, constructor->runtime);
//    } catch (...) {
//        return nullptr;
//    }
//}

// 获取对象的原型
struct JsiValue* jsiObject_getPrototype(struct JsiValue* object) {
    if (!object || !jsiValue_isObject(object)) {
        return nullptr;
    }
    
    jsi::Runtime* runtime = getInternalRuntime(object->runtime);
    jsi::Value* internalObject = getInternalValue(object);
    
    if (!runtime || !internalObject) {
        return nullptr;
    }
    
    try {
        jsi::Value* resultValue = new jsi::Value(
            internalObject->asObject(*runtime).getProperty(*runtime, "__proto__")
        );
        return createJsiValueWrapper(resultValue, object->runtime);
    } catch (...) {
        return nullptr;
    }
}

// 设置对象的原型
void jsiObject_setPrototype(struct JsiValue* object, struct JsiValue* prototype) {
    if (!object || !prototype || !jsiValue_isObject(object) || !jsiValue_isObject(prototype)) {
        return;
    }
    
    jsi::Runtime* runtime = getInternalRuntime(object->runtime);
    jsi::Value* internalObject = getInternalValue(object);
    jsi::Value* internalPrototype = getInternalValue(prototype);
    
    if (!runtime || !internalObject || !internalPrototype) {
        return;
    }
    
    try {
        internalObject->asObject(*runtime).setProperty(*runtime, "__proto__", *internalPrototype);
    } catch (...) {
        // 忽略异常
    }
}
// Created on 2025/9/22.
//
// Node APIs are not fully supported. To solve the compilation error of the interface cannot be found,
// please include "napi/native_api.h".

#include "JsiValue4cj.h"
#include <jsi/jsi.h>
#include <string.h>

using namespace facebook;

// 定义JsiRuntime结构体
struct JsiRuntime {
    jsi::Runtime* internalRuntime; // 指向实际的jsi::Runtime对象
};

// C++帮助函数：获取内部的jsi::Value对象
static jsi::Value* getInternalValue(struct JsiValue* value) {
    if (!value) return nullptr;
    return static_cast<jsi::Value*>(value->internalValue);
}

// C++帮助函数：获取内部的jsi::Runtime对象
static jsi::Runtime* getInternalRuntime(struct JsiRuntime* runtime) {
    if (!runtime) return nullptr;
    return static_cast<jsi::Runtime*>(runtime->internalRuntime);
}

// 创建一个新的JsiValue结构体
static struct JsiValue* createJsiValueWrapper(jsi::Value* internalValue, struct JsiRuntime* runtime) {
    if (!internalValue || !runtime) return nullptr;
    
    struct JsiValue* wrapper = (struct JsiValue*)malloc(sizeof(struct JsiValue));
    if (!wrapper) return nullptr;
    
    wrapper->internalValue = internalValue;
    wrapper->runtime = runtime;
    
    return wrapper;
}

// 创建一个undefined值
struct JsiValue* jsiValue_createUndefined(struct JsiRuntime* runtime) {
    if (!runtime) return nullptr;
    
    jsi::Value* internalValue = new jsi::Value();
    return createJsiValueWrapper(internalValue, runtime);
}

// 创建一个null值
struct JsiValue* jsiValue_createNull(struct JsiRuntime* runtime) {
    if (!runtime) return nullptr;
    
    jsi::Value* internalValue = new jsi::Value(nullptr);
    return createJsiValueWrapper(internalValue, runtime);
}

// 创建一个布尔值
struct JsiValue* jsiValue_createBoolean(struct JsiRuntime* runtime, bool value) {
    if (!runtime) return nullptr;
    
    jsi::Value* internalValue = new jsi::Value(value);
    return createJsiValueWrapper(internalValue, runtime);
}

// 创建一个数字值
struct JsiValue* jsiValue_createNumber(struct JsiRuntime* runtime, double value) {
    if (!runtime) return nullptr;
    
    jsi::Value* internalValue = new jsi::Value(value);
    return createJsiValueWrapper(internalValue, runtime);
}

// 创建一个字符串值
struct JsiValue* jsiValue_createString(struct JsiRuntime* runtime, const char* str) {
    if (!runtime || !str) return nullptr;
    
    jsi::Runtime* internalRuntime = getInternalRuntime(runtime);
    if (!internalRuntime) return nullptr;
    
    try {
        // 使用JSI运行时创建字符串值
        jsi::Value* internalValue = new jsi::Value(jsi::String::createFromUtf8(*internalRuntime, str));
        return createJsiValueWrapper(internalValue, runtime);
    } catch (...) {
        return nullptr;
    }
}

// 创建一个对象值
struct JsiValue* jsiValue_createObject(struct JsiRuntime* runtime) {
    if (!runtime) return nullptr;
    
    jsi::Runtime* internalRuntime = getInternalRuntime(runtime);
    if (!internalRuntime) return nullptr;
    
    try {
        // 使用JSI运行时创建对象值
        jsi::Value* internalValue = new jsi::Value(jsi::Object(*internalRuntime));
        return createJsiValueWrapper(internalValue, runtime);
    } catch (...) {
        return nullptr;
    }
}

// 创建一个数组值
struct JsiValue* jsiValue_createArray(struct JsiRuntime* runtime, size_t length) {
    if (!runtime) return nullptr;
    
    jsi::Runtime* internalRuntime = getInternalRuntime(runtime);
    if (!internalRuntime) return nullptr;
    
    try {
        // 使用JSI运行时创建数组值
        jsi::Value* internalValue = new jsi::Value(jsi::Array(*internalRuntime, length));
        return createJsiValueWrapper(internalValue, runtime);
    } catch (...) {
        return nullptr;
    }
}

// 销毁JsiValue对象
void jsiValue_destroy(struct JsiValue* value) {
    if (!value) return;
    
    jsi::Value* internalValue = getInternalValue(value);
    if (internalValue) {
        // 释放JsiValue对象
        delete internalValue;
    }
    
    free(value);
}

// 检查值是否为undefined
bool jsiValue_isUndefined(struct JsiValue* value) {
    if (!value) return true;
    jsi::Value* internalValue = getInternalValue(value);
    return internalValue ? internalValue->isUndefined() : true;
}

// 检查值是否为null
bool jsiValue_isNull(struct JsiValue* value) {
    if (!value) return false;
    jsi::Value* internalValue = getInternalValue(value);
    return internalValue ? internalValue->isNull() : false;
}

// 检查值是否为布尔值
bool jsiValue_isBoolean(struct JsiValue* value) {
    if (!value) return false;
    jsi::Value* internalValue = getInternalValue(value);
    return internalValue ? internalValue->isBool() : false;
}

// 检查值是否为数字
bool jsiValue_isNumber(struct JsiValue* value) {
    if (!value) return false;
    jsi::Value* internalValue = getInternalValue(value);
    return internalValue ? internalValue->isNumber() : false;
}

// 检查值是否为字符串
bool jsiValue_isString(struct JsiValue* value) {
    if (!value) return false;
    jsi::Value* internalValue = getInternalValue(value);
    return internalValue ? internalValue->isString() : false;
}

// 检查值是否为对象
bool jsiValue_isObject(struct JsiValue* value) {
    if (!value) return false;
    jsi::Value* internalValue = getInternalValue(value);
    return internalValue ? internalValue->isObject() : false;
}

// 获取布尔值
bool jsiValue_getBoolean(struct JsiValue* value) {
    if (!value || !jsiValue_isBoolean(value)) {
        return false;
    }
    
    jsi::Value* internalValue = getInternalValue(value);
    if (!internalValue) return false;
    
    try {
        return internalValue->asBool();
    } catch (...) {
        return false;
    }
}

// 获取数字值
double jsiValue_getNumber(struct JsiValue* value) {
    if (!value || !jsiValue_isNumber(value)) {
        return 0.0;
    }
    
    jsi::Value* internalValue = getInternalValue(value);
    if (!internalValue) return 0.0;
    
    try {
        return internalValue->getNumber();
    } catch (...) {
        return 0.0;
    }
}

// 获取字符串值
char* jsiValue_getString(struct JsiValue* value) {
    if (!value || !value->runtime) {
        return nullptr;
    }
    
    jsi::Value* internalValue = getInternalValue(value);
    if (!internalValue) {
        return nullptr;
    }
    
    jsi::Runtime* internalRuntime = getInternalRuntime(value->runtime);
    if (!internalRuntime) {
        return nullptr;
    }
    
    try {
        // 使用JSI运行时获取字符串内容
        jsi::String jsString = internalValue->getString(*internalRuntime);
        std::string str = jsString.utf8(*internalRuntime);
        
        // 复制字符串内容
        char* result = (char*)malloc(str.length() + 1);
        if (!result) return nullptr;
        
        strcpy(result, str.c_str());
        return result;
    } catch (...) {
        return nullptr;
    }
}

// 设置对象的属性
void jsiValue_setProperty(struct JsiValue* object, const char* name, struct JsiValue* value) {
    if (!object || !name || !value || !object->runtime) {
        return;
    }
    
    // 检查object是否为对象类型
    if (!jsiValue_isObject(object)) {
        return;
    }
    
    jsi::Value* internalObject = getInternalValue(object);
    jsi::Value* internalValue = getInternalValue(value);
    jsi::Runtime* internalRuntime = getInternalRuntime(object->runtime);
    
    if (!internalObject || !internalValue || !internalRuntime) {
        return;
    }
    
    try {
        // 获取jsi::Object
        jsi::Object jsObject = internalObject->asObject(*internalRuntime);
        // 设置属性
        jsObject.setProperty(*internalRuntime, jsi::String::createFromUtf8(*internalRuntime, name), *internalValue);
    } catch (...) {
        // 发生异常时静默返回
        return;
    }
}

// 从JSON字符串创建JsiValue
//struct JsiValue* jsiValue_createFromJsonUtf8(struct JsiRuntime* runtime, const unsigned char * json, size_t length) {
//    if (!runtime || !json) return nullptr;
//
//    jsi::Runtime* internalRuntime = getInternalRuntime(runtime);
//    if (!internalRuntime) return nullptr;
//
//    try {
//        // 使用JSI运行时解析JSON字符串
//        jsi::String jsonString = jsi::String::createFromUtf8(*internalRuntime, json, length);
//        jsi::Value* internalValue = new jsi::Value(internalRuntime->global().getPropertyAsFunction(*internalRuntime, "JSON").call(*internalRuntime, {"parse", jsonString}));
//
//        return createJsiValueWrapper(internalValue, runtime);
//    } catch (...) {
//        return nullptr;
//    }
//}

// 设置数组元素
void jsiValue_setArrayElement(struct JsiValue* array, size_t index, struct JsiValue* value) {
    if (!array || !value || !array->runtime) {
        return;
    }
    
    // 检查array是否为对象类型
    if (!jsiValue_isObject(array)) {
        return;
    }
    
    jsi::Value* internalArray = getInternalValue(array);
    jsi::Value* internalValue = getInternalValue(value);
    jsi::Runtime* internalRuntime = getInternalRuntime(array->runtime);
    
    if (!internalArray || !internalValue || !internalRuntime) {
        return;
    }
    
    // 确保传入的是数组类型
    try {
        jsi::Object jsObj = internalArray->asObject(*internalRuntime);
        if (!jsObj.isArray(*internalRuntime)) {
            return;
        }
    } catch (...) {
        return;
    }
    
    try {
        // 获取jsi::Object（用于设置数组元素）
        jsi::Array jsArrayObj = internalArray->asObject(*internalRuntime).asArray(*internalRuntime);
        // 设置数组元素
        jsArrayObj.setValueAtIndex(*internalRuntime, index, *internalValue);
    } catch (...) {
        // 发生异常时静默返回
        return;
    }
}



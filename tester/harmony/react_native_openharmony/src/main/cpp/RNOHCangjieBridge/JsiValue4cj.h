// Created on 2025/9/22.
//
// Node APIs are not fully supported. To solve the compilation error of the interface cannot be found,
// please include "napi/native_api.h".

#include <stddef.h>  // 为了使用size_t类型

#ifndef HARMONY_JSIVALUE4CJ_H
#define HARMONY_JSIVALUE4CJ_H

#ifdef __cplusplus
extern "C" {
#endif

// 前向声明
struct JsiValue;
struct JsiRuntime;

// 定义JSI值类型枚举
enum JsiValueType {
    JSI_VALUE_TYPE_UNDEFINED = 0,
    JSI_VALUE_TYPE_NULL = 1,
    JSI_VALUE_TYPE_BOOLEAN = 2,
    JSI_VALUE_TYPE_NUMBER = 3,
    JSI_VALUE_TYPE_STRING = 4,
    JSI_VALUE_TYPE_OBJECT = 5
};

// C结构体定义，用于封装jsi::Value
struct JsiValue {
    void* internalValue; // 指向实际的jsi::Value对象
    struct JsiRuntime* runtime; // 指向JSI运行时
};

// 创建一个undefined值
struct JsiValue* jsiValue_createUndefined(struct JsiRuntime* runtime);

// 创建一个null值
struct JsiValue* jsiValue_createNull(struct JsiRuntime* runtime);

// 创建一个布尔值
struct JsiValue* jsiValue_createBoolean(struct JsiRuntime* runtime, bool value);

// 创建一个数字值
struct JsiValue* jsiValue_createNumber(struct JsiRuntime* runtime, double value);

// 创建一个字符串值
struct JsiValue* jsiValue_createString(struct JsiRuntime* runtime, const char* str);

// 创建一个对象值
struct JsiValue* jsiValue_createObject(struct JsiRuntime* runtime);

// 创建一个数组值
struct JsiValue* jsiValue_createArray(struct JsiRuntime* runtime, size_t length);

// 销毁JsiValue对象
void jsiValue_destroy(struct JsiValue* value);

// 获取值的类型
enum JsiValueType jsiValue_getType(struct JsiValue* value);

// 检查值是否为undefined
bool jsiValue_isUndefined(struct JsiValue* value);

// 检查值是否为null
bool jsiValue_isNull(struct JsiValue* value);

// 检查值是否为布尔值
bool jsiValue_isBoolean(struct JsiValue* value);

// 检查值是否为数字
bool jsiValue_isNumber(struct JsiValue* value);

// 检查值是否为字符串
bool jsiValue_isString(struct JsiValue* value);

// 检查值是否为对象
bool jsiValue_isObject(struct JsiValue* value);

// 获取布尔值
bool jsiValue_getBoolean(struct JsiValue* value);

// 获取数字值
double jsiValue_getNumber(struct JsiValue* value);

// 获取字符串值
// 注意：调用者需要负责释放返回的字符串
char* jsiValue_getString(struct JsiValue* value);

// 设置对象的属性
void jsiValue_setProperty(struct JsiValue* object, const char* name, struct JsiValue* value);

// 获取对象的属性
struct JsiValue* jsiValue_getProperty(struct JsiValue* object, const char* name);

// 检查对象是否具有指定属性
bool jsiValue_hasProperty(struct JsiValue* object, const char* name);

// 删除对象的属性
bool jsiValue_deleteProperty(struct JsiValue* object, const char* name);

// 设置数组元素
void jsiValue_setArrayElement(struct JsiValue* array, size_t index, struct JsiValue* value);

// 从JSON字符串创建JsiValue
//struct JsiValue* jsiValue_createFromJsonUtf8(struct JsiRuntime* runtime, const unsigned char* json, size_t length);

#ifdef __cplusplus
}
#endif

#endif //HARMONY_JSIVALUE4CJ_H

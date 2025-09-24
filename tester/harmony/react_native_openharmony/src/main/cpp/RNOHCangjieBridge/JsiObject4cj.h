//
// JsiObject4cj.h - C接口封装JSI对象操作
//

#ifndef HARMONY_JSI_OBJECT_4CJ_H
#define HARMONY_JSI_OBJECT_4CJ_H

#ifdef __cplusplus
extern "C" {
#endif

#include "JsiValue4cj.h"

// 创建一个空对象
struct JsiValue* jsiObject_create(struct JsiRuntime* runtime);

// 从现有JsiValue获取对象
// 如果JsiValue不是对象类型，返回nullptr
struct JsiValue* jsiObject_fromValue(struct JsiValue* value);

// 设置对象的属性
void jsiObject_setProperty(struct JsiValue* object, const char* name, struct JsiValue* value);

// 获取对象的属性
struct JsiValue* jsiObject_getProperty(struct JsiValue* object, const char* name);

// 检查对象是否具有指定属性
bool jsiObject_hasProperty(struct JsiValue* object, const char* name);

// 删除对象的属性
bool jsiObject_deleteProperty(struct JsiValue* object, const char* name);

// 获取对象的所有属性名称
// 返回的数组需要调用者释放
// outCount参数用于返回属性名称的数量
const char** jsiObject_getPropertyNames(struct JsiValue* object, size_t* outCount);

// 释放jsiObject_getPropertyNames返回的属性名称数组
void jsiObject_releasePropertyNames(const char** names, size_t count);

// 创建一个数组
struct JsiValue* jsiObject_createArray(struct JsiRuntime* runtime);

// 获取数组长度
size_t jsiObject_getArrayLength(struct JsiValue* array);

// 设置数组元素
void jsiObject_setArrayElement(struct JsiValue* array, size_t index, struct JsiValue* value);

// 获取数组元素
struct JsiValue* jsiObject_getArrayElement(struct JsiValue* array, size_t index);

// 创建一个函数对象
struct JsiValue* jsiObject_createFunction(
    struct JsiRuntime* runtime,
    const char* name,
    void* context,
    struct JsiValue* (*callback)(void* context, struct JsiValue* thisValue, struct JsiValue** args, size_t argsCount)
);

// 调用对象的方法
struct JsiValue* jsiObject_callMethod(
    struct JsiValue* object,
    const char* methodName,
    struct JsiValue** args,
    size_t argsCount
);

// 调用函数对象
struct JsiValue* jsiObject_callFunction(
    struct JsiValue* function,
    struct JsiValue* thisValue,
    struct JsiValue** args,
    size_t argsCount
);

// 创建一个代理对象
struct JsiValue* jsiObject_createProxy(
    struct JsiRuntime* runtime,
    struct JsiValue* target,
    struct JsiValue* handler
);

// 检查对象是否是构造函数
bool jsiObject_isConstructor(struct JsiValue* object);

// 使用new操作符调用构造函数
struct JsiValue* jsiObject_new(
    struct JsiValue* constructor,
    struct JsiValue** args,
    size_t argsCount
);

// 获取对象的原型
struct JsiValue* jsiObject_getPrototype(struct JsiValue* object);

// 设置对象的原型
void jsiObject_setPrototype(struct JsiValue* object, struct JsiValue* prototype);

#ifdef __cplusplus
}
#endif

#endif // HARMONY_JSI_OBJECT_4CJ_H
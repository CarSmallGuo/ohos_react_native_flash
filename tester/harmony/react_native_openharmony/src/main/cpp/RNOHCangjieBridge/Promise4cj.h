/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#pragma once

#ifdef __cplusplus
extern "C" {
#endif
// Promise 结构体
typedef struct JsiPromise {
    void* runtime;
    void* _call;
    void* _reject;
} JsiPromise;

// Promise 函数, 把 C++ 的 Promise 转换为 C 的 Promise，同时接受call和reject函数指针
JsiPromise* jsi_promise_create(void * cppPromisePtr, void* call, void* reject);

// Promise 解析函数，用于将 Promise 标记为成功状态
// valuekind 对应 jsi::Value::ValueKind 枚举类型
void jsi_promise_resolve(JsiPromise promise, const void* value, int valuekind);

// Promise 拒绝函数，用于将 Promise 标记为失败状态
void jsi_promise_reject(JsiPromise promise, const char* error);

#ifdef __cplusplus
}
#endif
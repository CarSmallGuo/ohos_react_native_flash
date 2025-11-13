//
// Created on 2025/11/12.
//
// Node APIs are not fully supported. To solve the compilation error of the interface cannot be found,
// please include "napi/native_api.h".

#ifndef HARMONY_PROMISEHOLDER_H
#define HARMONY_PROMISEHOLDER_H

#include <string>

#include "react/bridging/Bridging.h"

// Rejectable虚基类，用于提供统一的reject接口
class Rejectable {
public:
    // 虚析构函数
    virtual ~Rejectable() = default;
    
    // 虚函数，用于拒绝Promise
    virtual void reject(const std::string& errorMessage) = 0;
};

// PromiseHolder模板类用于保存AsyncPromise的shared_ptr，并继承Rejectable接口
template<typename T>
class PromiseHolder : public Rejectable {
private:
    // 保存AsyncPromise<T>的shared_ptr
    std::shared_ptr<facebook::react::AsyncPromise<T>> m_promise;
    
public:
    // 构造函数，接收AsyncPromise<T>的shared_ptr
    explicit PromiseHolder(std::shared_ptr<facebook::react::AsyncPromise<T>> promise) : m_promise(promise) {}
    
    // 获取AsyncPromise指针的方法
    facebook::react::AsyncPromise<T>* getPromise() const {
        return m_promise.get();
    }
    
    // 实现Rejectable接口的reject方法
    void reject(const std::string& errorMessage) override {
        if (m_promise && m_promise.get()) {
            m_promise->reject(errorMessage);
        }
    }
    
    // 析构函数
    ~PromiseHolder() = default;
};

// 纯C函数，用于处理bool类型的Promise回调
extern "C" void promiseCallbackBool(void* promise, bool value) {
    // 检查promise是否为空
    if (promise) {
        // 将void*转换为PromiseHolder<bool>*指针
        PromiseHolder<bool>* promiseHolder = static_cast<PromiseHolder<bool>*>(promise);
        // 获取AsyncPromise指针
        facebook::react::AsyncPromise<bool>* asyncPromise = promiseHolder->getPromise();
        // 检查AsyncPromise指针是否有效
        if (asyncPromise) {
            // 调用resolve函数传递bool值
            asyncPromise->resolve(value);
        }
        // 释放PromiseHolder对象的内存
        delete promiseHolder;
    }
}

// 纯C函数，用于处理char*类型的Promise回调
extern "C" void promiseCallbackString(void* promise, char* value) {
    // 检查promise是否为空
    if (promise) {
        // 将void*转换为PromiseHolder<std::string>*指针
        PromiseHolder<std::string>* promiseHolder = static_cast<PromiseHolder<std::string>*>(promise);
        // 获取AsyncPromise指针
        facebook::react::AsyncPromise<std::string>* asyncPromise = promiseHolder->getPromise();
        // 检查AsyncPromise指针是否有效
        if (asyncPromise) {
            // 调用resolve函数传递字符串值
            if (value) {
                asyncPromise->resolve(std::string(value));
            } else {
                asyncPromise->resolve(std::string());
            }
        }
        // 释放PromiseHolder对象的内存
        delete promiseHolder;
    }
}

// 纯C函数，用于处理int类型的Promise回调
extern "C" void promiseCallbackInt(void* promise, int value) {
    // 检查promise是否为空
    if (promise) {
        // 将void*转换为PromiseHolder<int>*指针
        PromiseHolder<int>* promiseHolder = static_cast<PromiseHolder<int>*>(promise);
        // 获取AsyncPromise指针
        facebook::react::AsyncPromise<int>* asyncPromise = promiseHolder->getPromise();
        // 检查AsyncPromise指针是否有效
        if (asyncPromise) {
            // 调用resolve函数传递整数值
            asyncPromise->resolve(value);
        }
        // 释放PromiseHolder对象的内存
        delete promiseHolder;
    }
}

// 纯C函数，用于处理double类型的Promise回调
extern "C" void promiseCallbackDouble(void* promise, double value) {
    // 检查promise是否为空
    if (promise) {
        // 将void*转换为PromiseHolder<double>*指针
        PromiseHolder<double>* promiseHolder = static_cast<PromiseHolder<double>*>(promise);
        // 获取AsyncPromise指针
        facebook::react::AsyncPromise<double>* asyncPromise = promiseHolder->getPromise();
        // 检查AsyncPromise指针是否有效
        if (asyncPromise) {
            // 调用resolve函数传递double值
            asyncPromise->resolve(value);
        }
        // 释放PromiseHolder对象的内存
        delete promiseHolder;
    }
}

// 纯C函数，用于处理不同类型的Promise拒绝
extern "C" void promiseReject(void* promise, const char* errorMessage) {
    // 检查promise是否为空
    if (promise) {
        // 将void*转换为Rejectable*指针
        Rejectable* rejectable = static_cast<Rejectable*>(promise);
        // 调用reject方法传递错误信息
        if (errorMessage) {
            rejectable->reject(std::string(errorMessage));
        } else {
            rejectable->reject("Unknown error");
        }
        // 释放PromiseHolder对象的内存
        delete rejectable;
    }
}

#endif //HARMONY_PROMISEHOLDER_H

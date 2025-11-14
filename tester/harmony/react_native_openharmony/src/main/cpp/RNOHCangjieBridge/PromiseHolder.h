//
// Promise Holder for Cangjie Bridge
//

#ifndef HARMONY_PROMISEHOLDER_H
#define HARMONY_PROMISEHOLDER_H

#include <string>
#include <stdint.h>
#include "react/bridging/Bridging.h"
#include "react/bridging/Base.h"

// Virtual base class for unified reject interface
class Rejectable {
public:
    virtual ~Rejectable() = default;
    virtual void reject(const std::string& errorMessage) = 0;
};

// Template class to hold AsyncPromise shared_ptr and inherit Rejectable interface
template<typename T>
class PromiseHolder : public Rejectable {
private:
    std::shared_ptr<facebook::react::AsyncPromise<T>> m_promise;
    
public:
    explicit PromiseHolder(std::shared_ptr<facebook::react::AsyncPromise<T>> promise) : m_promise(promise) {}
    
    facebook::react::AsyncPromise<T>* getPromise() const {
        return m_promise.get();
    }
    
    void reject(const std::string& errorMessage) override {
        if (m_promise && m_promise.get()) {
            m_promise->reject(errorMessage);
        }
    }
    
    ~PromiseHolder() = default;
};

// C function for bool type Promise resolution
extern "C" void CJ_PromiseResolveBool(void* promise, bool value) {
    if (promise) {
        PromiseHolder<bool>* promiseHolder = static_cast<PromiseHolder<bool>*>(promise);
        facebook::react::AsyncPromise<bool>* asyncPromise = promiseHolder->getPromise();
        if (asyncPromise) {
            asyncPromise->resolve(value);
        }
        delete promiseHolder;
    }
}

// C function for string type Promise resolution
extern "C" void CJ_PromiseResolveString(void* promise, char* value) {
    if (promise) {
        PromiseHolder<std::string>* promiseHolder = static_cast<PromiseHolder<std::string>*>(promise);
        facebook::react::AsyncPromise<std::string>* asyncPromise = promiseHolder->getPromise();
        if (asyncPromise) {
            if (value) {
                asyncPromise->resolve(std::string(value));
            } else {
                asyncPromise->resolve(std::string());
            }
        }
        delete promiseHolder;
    }
}

// C function for int32_t type Promise resolution
extern "C" void CJ_PromiseResolveInt32(void* promise, int32_t value) {
    if (promise) {
        PromiseHolder<int32_t>* promiseHolder = static_cast<PromiseHolder<int32_t>*>(promise);
        facebook::react::AsyncPromise<int>* asyncPromise = promiseHolder->getPromise();
        if (asyncPromise) {
            asyncPromise->resolve(value);
        }
        delete promiseHolder;
    }
}

// C function for double type Promise resolution
extern "C" void CJ_PromiseResolveDouble(void* promise, double value) {
    if (promise) {
        PromiseHolder<double>* promiseHolder = static_cast<PromiseHolder<double>*>(promise);
        facebook::react::AsyncPromise<double>* asyncPromise = promiseHolder->getPromise();
        if (asyncPromise) {
            asyncPromise->resolve(value);
        }
        delete promiseHolder;
    }
}

// C function for Promise rejection
extern "C" void CJ_PromiseReject(void* promise, const char* errorMessage) {
    if (promise) {
        Rejectable* rejectable = static_cast<Rejectable*>(promise);
        if (errorMessage) {
            rejectable->reject(std::string(errorMessage));
        } else {
            rejectable->reject("Unknown error");
        }
        delete rejectable;
    }
}

// C object structure for JSON string handling
struct CJ_Object {
    char * data;
};

// Bridging specialization for CJ_Object
namespace facebook::react {
template <>
struct Bridging<CJ_Object> {
    static jsi::Value toJs(jsi::Runtime &runtime, const CJ_Object &map) {
        auto jsonObj = runtime.global().getPropertyAsObject(runtime, "JSON");
        auto parse = jsonObj.getPropertyAsFunction(runtime, "parse");
        std::string strData(map.data);
        return parse.call(runtime, jsi::String::createFromUtf8(runtime, strData));
    }
};
}

// C function for object type Promise resolution
extern "C" void CJ_PromiseResolveObject(void* promise, char* value) {
    if (promise) {
        PromiseHolder<CJ_Object>* promiseHolder = static_cast<PromiseHolder<CJ_Object>*>(promise);
        facebook::react::AsyncPromise<CJ_Object>* asyncPromise = promiseHolder->getPromise();
        if (asyncPromise) {
            asyncPromise->resolve(CJ_Object{value});
        }
        delete promiseHolder;
    }
}

#endif //HARMONY_PROMISEHOLDER_H

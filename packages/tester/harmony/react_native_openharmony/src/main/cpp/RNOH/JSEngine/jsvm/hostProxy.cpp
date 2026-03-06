/**
 * Copyright (c) 2024 Huawei Technologies Co., Ltd.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include "hostProxy.h"
#include <boost/stacktrace.hpp>
#include <glog/logging.h>
#include "JSVMConverter.h"
#include "JSVMRuntime.h"
#include "RNOH/Assert.h"

namespace jsvm {

std::deque<HostObjectProxy::GetterContext> HostObjectProxy::getterStack;

JSVM_PropertyHandlerConfigurationStruct HostObjectProxy::propertyCfg = {
    .genericNamedPropertyGetterCallback = HostObjectProxy::Getter,
    .genericNamedPropertySetterCallback = HostObjectProxy::Setter,
    .genericNamedPropertyDeleterCallback = nullptr,
    .genericNamedPropertyEnumeratorCallback = HostObjectProxy::Enumerator,
    .genericIndexedPropertyGetterCallback = HostObjectProxy::Getter,
    .genericIndexedPropertySetterCallback = HostObjectProxy::Setter,
    .genericIndexedPropertyDeleterCallback = nullptr,
    .genericIndexedPropertyEnumeratorCallback = nullptr,
    .namedPropertyData = nullptr,
    .indexedPropertyData = nullptr};

HostObjectProxy::HostObjectProxy(
    JSVMRuntime& rt,
    JSVM_Env env,
    std::shared_ptr<HostObject> ho)
    : HostProxy(ProxyType::T_HOST_OBJECT), hostObject(ho), rt(rt) {}

JSVM_Value HostObjectProxy::Getter(
    JSVM_Env env,
    JSVM_Value name,
    JSVM_Value thisArg,
    JSVM_Value namedPropertyData) {
  void* data;

  JSVM_Value currentThis = thisArg;

  while (true) {
    JSVM_Status status = OH_JSVM_Unwrap(env, currentThis, &data);

    if (status == JSVM_OK && data) {
      break;
    }

    JSVM_Value prototype;
    if (OH_JSVM_GetPrototype(env, currentThis, &prototype) != JSVM_OK) {
      OH_JSVM_ThrowError(
          env, nullptr, "HostObjectProxy.Getter: Failed to get prototype");
      return JSVMConverter::JsiToJSVM(env, Value::undefined());
    }

    bool isSameObject;
    if (OH_JSVM_StrictEquals(env, currentThis, prototype, &isSameObject) !=
        JSVM_OK) {
      OH_JSVM_ThrowError(
          env, nullptr, "HostObjectProxy.Getter: StrictEquals check failed");
      return JSVMConverter::JsiToJSVM(env, Value::undefined());
    }
    if (isSameObject) {
      OH_JSVM_ThrowError(
          env,
          nullptr,
          "HostObjectProxy.Getter: Property not found in prototype chain");
      return JSVMConverter::JsiToJSVM(env, Value::undefined());
    }

    currentThis = prototype;
  }

  HostObjectProxy* hostObjectProxy = static_cast<HostObjectProxy*>(data);
  Value ret = Value::undefined();
  if (isGetting(env, thisArg, name)) {
    return JSVMConverter::JsiToJSVM(env, ret);
  }
  try {
    getterStack.push_back({.env = env, .obj = thisArg, .key = name});
    ret = hostObjectProxy->hostObject->get(
        hostObjectProxy->rt, JSVMConverter::make<PropNameID>(env, name));
    getterStack.pop_back();
  } catch (const JSError& error) {
    JSVM_Value errorValue = JSVMConverter::JsiToJSVM(env, error.value());
    OH_JSVM_Throw(env, errorValue);
  } catch (const std::exception& ex) {
    std::string exceptionString("Exception in HostObejctProxy.Getter:");
    exceptionString += ex.what();
    OH_JSVM_ThrowError(env, nullptr, exceptionString.c_str());
  } catch (...) {
    std::string exceptionString(
        "Exception in HostObejctProxy.Getter: <unknown>");
    OH_JSVM_ThrowError(env, nullptr, exceptionString.c_str());
  }

  return JSVMConverter::JsiToJSVM(env, ret);
}

JSVM_Value HostObjectProxy::Setter(
    JSVM_Env env,
    JSVM_Value name,
    JSVM_Value property,
    JSVM_Value thisArg,
    JSVM_Value namedPropertyData) {
  void* data = nullptr;

  auto status = OH_JSVM_Unwrap(env, thisArg, &data);

  if (!data || status != JSVM_OK) {
    // TODO: throw error
    JSVM_Value result = nullptr;
    OH_JSVM_GetUndefined(env, &result);
    return result;
  }

  HostObjectProxy* hostObjectProxy = static_cast<HostObjectProxy*>(data);
  try {
    hostObjectProxy->hostObject->set(
        hostObjectProxy->rt,
        JSVMConverter::make<PropNameID>(env, name),
        JSVMConverter::JSVMToJsi(env, property));
  } catch (const JSError& error) {
    JSVM_Value errorValue = JSVMConverter::JsiToJSVM(env, error.value());
    OH_JSVM_Throw(env, errorValue);
    return JSVMConverter::JsiToJSVM(env, Value::undefined());
  } catch (const std::exception& ex) {
    std::string exceptionString("Exception in HostObejctProxy.Setter:");
    exceptionString += ex.what();
    OH_JSVM_ThrowError(env, nullptr, exceptionString.c_str());
    return JSVMConverter::JsiToJSVM(env, Value::undefined());
  } catch (...) {
    std::string exceptionString(
        "Exception in HostObejctProxy.Setter: <unknown>");
    OH_JSVM_ThrowError(env, nullptr, exceptionString.c_str());
    return JSVMConverter::JsiToJSVM(env, Value::undefined());
  }

  // TODO: return value
  return property;
}

// Invoked when JS enumerates named properties of a HostObject-backed object,
// e.g. Object.keys(nativeModule), Object.getOwnPropertyNames(obj),
// for (const key in obj), Object.entries(obj), or {...obj} spread.
JSVM_Value HostObjectProxy::Enumerator(
    JSVM_Env env,
    JSVM_Value thisArg,
    JSVM_Value namedPropertyData) {
  void* data;
  LOG(INFO) << "xxx HostObjectProxy::Enumerator start";
  JSVM_Value currentThis = thisArg;

  while (true) {
    JSVM_Status status = OH_JSVM_Unwrap(env, currentThis, &data);

    if (status == JSVM_OK && data) {
      break;
    }

    JSVM_Value prototype;
    if (OH_JSVM_GetPrototype(env, currentThis, &prototype) != JSVM_OK) {
      OH_JSVM_ThrowError(
          env, nullptr, "HostObjectProxy.Enumerator: Failed to get prototype");
      return JSVMConverter::JsiToJSVM(env, Value::undefined());
    }

    bool isSameObject;
    if (OH_JSVM_StrictEquals(env, currentThis, prototype, &isSameObject) !=
        JSVM_OK) {
      OH_JSVM_ThrowError(
          env, nullptr,
          "HostObjectProxy.Enumerator: StrictEquals check failed");
      return JSVMConverter::JsiToJSVM(env, Value::undefined());
    }
    if (isSameObject) {
      OH_JSVM_ThrowError(
          env,
          nullptr,
          "HostObjectProxy.Enumerator: Property not found in prototype chain");
      return JSVMConverter::JsiToJSVM(env, Value::undefined());
    }

    currentThis = prototype;
  }

  HostObjectProxy* hostObjectProxy = static_cast<HostObjectProxy*>(data);

  JSVM_Value nameArr = nullptr;
  try {
    const auto& names =
        hostObjectProxy->hostObject->getPropertyNames(hostObjectProxy->rt);
    size_t size = names.size();

    OH_JSVM_CreateArrayWithLength(env, size, &nameArr);

    for (uint32_t idx = 0; idx < size; ++idx) {
      JSVM_Value name =
          JSVMConverter::PointerValueToJSVM<PropNameID>(env, names[idx]);
      OH_JSVM_SetElement(env, nameArr, idx, name);
    }
  } catch (const JSError& error) {
    JSVM_Value errorValue = JSVMConverter::JsiToJSVM(env, error.value());
    OH_JSVM_Throw(env, errorValue);
    return JSVMConverter::JsiToJSVM(env, Value::undefined());
  } catch (const std::exception& ex) {
    std::string exceptionString(
        "Exception in HostObjectProxy.Enumerator: ");
    exceptionString += ex.what();
    OH_JSVM_ThrowError(env, nullptr, exceptionString.c_str());
    return JSVMConverter::JsiToJSVM(env, Value::undefined());
  } catch (...) {
    OH_JSVM_ThrowError(
        env, nullptr,
        "Exception in HostObjectProxy.Enumerator: <unknown>");
    return JSVMConverter::JsiToJSVM(env, Value::undefined());
  }

  return nameArr;
}

void HostObjectProxy::Finalizer(
    JSVM_Env env,
    void* finalizeData,
    void* finalizeHint) {}

bool HostObjectProxy::isGetting(JSVM_Env env, JSVM_Value obj, JSVM_Value key) {
  for (const auto& context : getterStack) {
    if (context.env != env) {
      continue;
    }
    JSVMUtil::HandleScopeWrapper scope(env);

    bool isSameObject;
    if (OH_JSVM_StrictEquals(env, context.obj, obj, &isSameObject) != JSVM_OK) {
      return false;
    }
    if (!isSameObject) {
      continue;
    }

    bool isSameKey;
    if (OH_JSVM_StrictEquals(env, context.key, key, &isSameKey) != JSVM_OK) {
      return false;
    }
    if (!isSameKey) {
      continue;
    }

    return true;
  }
  return false;
}

HostProxy* HostProxy::GetHostProxyFromJSVM(JSVM_Env env, JSVM_Value value) {
  HostProxy* hostProxy = nullptr;

  OH_JSVM_Unwrap(env, value, reinterpret_cast<void**>(&hostProxy));

  return hostProxy;
}

JSVM_Value HostFunctionProxy::FunctionCallback(
    JSVM_Env env,
    JSVM_CallbackInfo info) {
  size_t argc = 0;
  JSVM_Value thisArg = nullptr;
  void* data = nullptr;

  // Get args size info and this pointer
  OH_JSVM_GetCbInfo(env, info, &argc, nullptr, &thisArg, &data);
  RNOH_ASSERT(data && "can not acquire function");

  // Get and construct jsi arguments
  constexpr uint32_t PREALLOC_SIZE = 8;
  JSVM_Value argvStack[PREALLOC_SIZE];
  Value valueStack[PREALLOC_SIZE];
  JSVM_Value* argv = argvStack;
  Value* values = valueStack;

  if (argc > PREALLOC_SIZE) {
    argv = new JSVM_Value[argc];
    values = new Value[argc];
  }

  OH_JSVM_GetCbInfo(env, info, &argc, argv, nullptr, nullptr);

  for (uint32_t idx = 0; idx < argc; idx++) {
    values[idx] = JSVMConverter::JSVMToJsi(env, argv[idx]);
  }

  HostFunctionProxy* proxy = static_cast<HostFunctionProxy*>(data);

  // convert this to jsi value
  Value thisVal = JSVMConverter::JSVMToJsi(env, thisArg);

  // call jsi function
  Value ret = Value::undefined();
  try {
    ret = proxy->hostFunction(proxy->rt, thisVal, values, argc);
  } catch (const JSError& error) {
    JSVM_Value errorValue = JSVMConverter::JsiToJSVM(env, error.value());
    OH_JSVM_Throw(env, errorValue);
  } catch (const std::exception& ex) {
    std::string exceptionString("Exception in HostFunction: ");
    exceptionString += ex.what();
    OH_JSVM_ThrowError(env, nullptr, exceptionString.c_str());
  } catch (...) {
    std::string exceptionString("Exception in HostFunction: <unknown>");
    OH_JSVM_ThrowError(env, nullptr, exceptionString.c_str());
  }

  if (argc > PREALLOC_SIZE) {
    delete[] argv;
    delete[] values;
  }

  return JSVMConverter::JsiToJSVM(env, ret);
}
} // namespace jsvm
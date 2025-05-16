/**
 * Copyright (c) 2024 Huawei Technologies Co., Ltd.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#ifndef native_ArkJS_H
#define native_ArkJS_H

#include <folly/Function.h>
#include <folly/dynamic.h>
#include <js_native_api.h>
#include <js_native_api_types.h>
#include <jsi/jsi.h>
#include <react/renderer/graphics/Color.h>
#include <react/renderer/graphics/Float.h>
#include <react/renderer/graphics/RectangleCorners.h>
#include <array>
#include <functional>
#include <string>
#include <string_view>
#include <variant>
#include <vector>
#include "RNOH/RNOHError.h"
#include "RNOH/Result.h"
#include "ThreadGuard.h"

class RNOHNapiObjectBuilder;
class RNOHNapiObject;
class NapiRef;

/**
 * @api
 * ArkJS provides utility functions for interacting with ArkTS objects
 * and functions in a Node.js environment through NAPI. It supports creating
 * ArkTS values, calling ArkTS functions, and handling exceptions.
 */
class ArkJS {
 public:
  using IntermediaryCallback = std::function<void(std::vector<folly::dynamic>)>;
  using IntermediaryArg = std::variant<folly::dynamic, IntermediaryCallback>;

  /**
   * @brief Constructs an ArkJS instance.
   *
   * Initializes the ArkJS class with the given NAPI environment. This object
   * provides methods to work with ArkTS objects and functions.
   *
   * @param env The NAPI environment used for JS interactions.
   */
  ArkJS(napi_env env);

  /**
   * @brief Calls a ArkTS function with the specified arguments.
   *
   * This template function allows calling a ArkTS function with a fixed
   * number of arguments. The arguments are passed as a `std::array`.
   *
   * @param callback The ArkTS function to call.
   * @param args The arguments to pass to the ArkTS function.
   * @param thisObject Optional, the `this` object for the function call.
   * @return The result from calling the ArkTS function.
   */
  template <size_t args_count>
  napi_value call(
      napi_value callback,
      std::array<napi_value, args_count> args,
      napi_value thisObject = nullptr) {
    return call(callback, args.data(), args.size(), thisObject);
  }

  /**
   * @brief Calls a ArkTS function with a vector of arguments.
   *
   * This overload allows passing arguments as a vector of NAPI values.
   *
   * @param callback The ArkTS function to call.
   * @param args The arguments to pass to the ArkTS function.
   * @param thisObject Optional, the `this` object for the function call.
   * @return The result from calling the ArkTS function.
   */
  napi_value call(
      napi_value callback,
      std::vector<napi_value> args,
      napi_value thisObject = nullptr);

  /**
   * @brief Calls a ArkTS function with an array of arguments.
   *
   * This overload calls a function with arguments provided as a pointer to an
   * array and the number of arguments.
   *
   * @param callback The ArkTS function to call.
   * @param args The arguments to pass to the ArkTS function.
   * @param argsCount The number of arguments to pass.
   * @param thisObject Optional, the `this` object for the function call.
   * @return The result from calling the ArkTS function.
   */
  napi_value call(
      napi_value callback,
      const napi_value* args,
      int argsCount,
      napi_value thisObject);

  napi_value createBoolean(bool value);

  napi_value createInt(int value);

  napi_value createDouble(double value);

  napi_value createString(std::string const& str);
  napi_value createString(std::string_view str);
  napi_value createString(char const* str, size_t length);

  napi_ref createReference(napi_value value);

  /**
   * @brief Deletes a reference to a ArkTS value.
   *
   * This method deletes a previously created reference to a NAPI value.
   *
   * @param reference The reference to delete.
   */
  void deleteReference(napi_ref reference);

  /**
   * @brief Creates a custom reference wrapper for NAPI values.
   *
   * This method wraps a NAPI value into a custom reference for easier
   * management.
   *
   * @param value The NAPI value to wrap.
   * @return The wrapped NAPI reference.
   */
  NapiRef createNapiRef(napi_value value);

  /**
   * @deprecated
   * @brief Creates a single-use callback function.
   *
   * This deprecated method creates a callback that can only be invoked once.
   * Once invoked, the callback is nullified to prevent further calls.
   *
   * @param callback The callback to invoke once.
   * @return The created callback function.
   */
  napi_value createSingleUseCallback(
      std::function<void(std::vector<folly::dynamic>)>&& callback) {
    return createCallback([cb = std::move(callback)](auto args) mutable {
      RNOH_ASSERT_MSG(
          cb != nullptr,
          "Callback returned from `createSingleUseCallback` may only be called once");
      cb(std::move(args));
      cb = nullptr;
    });
  }

  template <typename F>
  napi_value createCallback(F&& callback) {
    auto* allocatedCallback = new F(std::forward<F>(callback));
    try {
      auto function = createFunction(
          "callback",
          [](napi_env env, napi_callback_info info) {
            void* data;
            napi_get_cb_info(env, info, nullptr, nullptr, nullptr, &data);
            auto callback = static_cast<F*>(data);
            ArkJS arkJS(env);
            (*callback)(arkJS.getDynamics(arkJS.getCallbackArgs(info)));
            return arkJS.getUndefined();
          },
          allocatedCallback);

      napi_add_finalizer(
          m_env,
          function,
          allocatedCallback,
          [](napi_env /*env*/, void* data, void* /*hint*/) {
            auto callback = static_cast<F*>(data);
            delete callback;
          },
          nullptr,
          nullptr);
      return function;
    } catch (...) {
      delete allocatedCallback;
      throw;
    }
  }

  napi_value createFunction(
      std::string const& name,
      napi_callback callback,
      void* data = nullptr);

  napi_value createArray();

  napi_value createArray(std::vector<napi_value>);

  std::vector<napi_value> createFromDynamics(
      std::vector<folly::dynamic> const&);

  napi_value createFromDynamic(folly::dynamic const&);

  napi_value createFromException(std::exception const&);

  napi_value createFromJSError(facebook::jsi::JSError const&);

  napi_value createFromRNOHError(rnoh::RNOHError const&);

  napi_value createResult(rnoh::Result<napi_value> const&);

  /**
   * @brief Creates an object builder for constructing ArkTS objects.
   *
   * This method returns an object builder that allows adding properties to a
   * ArkTS object and then building it.
   *
   * @return An object builder.
   */
  RNOHNapiObjectBuilder createObjectBuilder();

  /**
   * @brief Checks if the given value is a ArkTS promise.
   *
   * This method checks whether the given value is a ArkTS promise.
   *
   * @param value The value to check.
   * @return `true` if the value is a promise, otherwise `false`.
   */
  bool isPromise(napi_value);

  /**
   * @brief Retrieves an object builder from a ArkTS object.
   *
   * This method allows building a ArkTS object from an existing object.
   *
   * @param object The ArkTS object.
   * @return The object builder for the given object.
   */
  RNOHNapiObjectBuilder getObjectBuilder(napi_value object);

  napi_value getUndefined();

  napi_value getNull();

  napi_value getReferenceValue(napi_ref ref);

  napi_value getReferenceValue(NapiRef const& ref);

  std::vector<napi_value> getCallbackArgs(napi_callback_info info);

  std::vector<napi_value> getCallbackArgs(
      napi_callback_info info,
      size_t args_count);

  RNOHNapiObject getObject(napi_value object);

  RNOHNapiObject getObject(napi_ref objectRef);

  RNOHNapiObject getObject(NapiRef const& objectRef);

  napi_value getObjectProperty(napi_value object, std::string const& key);

  napi_value getObjectProperty(napi_value object, napi_value key);
  bool hasProperty(napi_value object, std::string const& key);
  bool hasProperty(napi_value object, napi_value key);

  bool getBoolean(napi_value value);

  double getDouble(napi_value value);

  int getInteger(napi_value value);

  napi_value getArrayElement(napi_value array, uint32_t index);

  uint32_t getArrayLength(napi_value array);

  std::vector<uint8_t> getArrayBuffer(napi_value array);

  bool isArrayBuffer(napi_value value);

  std::vector<std::pair<napi_value, napi_value>> getObjectProperties(
      napi_value object);

  std::string getString(napi_value value);

  folly::dynamic getDynamic(napi_value value);

  std::vector<folly::dynamic> getDynamics(std::vector<napi_value> values);

  napi_env getEnv();
  napi_valuetype getType(napi_value value);

  /**
   * @brief Converts intermediary arguments to NAPI values.
   *
   * Converts intermediary arguments, such as `folly::dynamic` or callback
   * functions, to their corresponding NAPI values.
   *
   * @param arg The intermediary argument.
   * @return The corresponding NAPI value.
   */
  napi_value convertIntermediaryValueToNapiValue(IntermediaryArg arg);

  /**
   * @brief Converts multiple intermediary arguments to NAPI values.
   *
   * Converts a collection of intermediary arguments to their corresponding NAPI
   * values.
   *
   * @param args The intermediary arguments.
   * @return The corresponding NAPI values.
   */
  std::vector<napi_value> convertIntermediaryValuesToNapiValues(
      std::vector<IntermediaryArg> args);

 private:
  napi_env m_env;

  /**
   * @brief Throws an exception if the NAPI status indicates an error.
   *
   * This method checks if the status of a NAPI operation indicates an error
   * and throws an appropriate exception if so.
   *
   * @param status The NAPI status to check.
   * @param message The error message to include if the operation failed.
   */
  void maybeThrowFromStatus(napi_status status, const char* message);

  /**
   * @brief Rethrows a NAPI error as a C++ exception.
   *
   * This method rethrows a NAPI error status as a C++ exception, which can be
   * caught and handled by the calling code.
   *
   * @param status The NAPI status to check.
   */
  void maybeRethrowAsCpp(napi_status status);
};

/**
 * @api
 * RNOHNapiObject represents a ArkTS object in a C++ context, allowing
 * access to its properties and methods.
 */
class RNOHNapiObject {
 public:
  /**
   * @brief Constructs a RNOHNapiObject from a ArkTS object.
   *
   * This constructor wraps a ArkTS object and provides methods for calling
   * its methods and accessing its properties.
   *
   * @param arkJS The ArkJS instance for interacting with NAPI.
   * @param object The NAPI value representing the ArkTS object.
   */
  RNOHNapiObject(ArkJS arkJS, napi_value object);

  /**
   * @brief Calls a method on the ArkTS object with the specified
   * arguments.
   *
   * This method allows invoking a method on the object with the given
   * arguments.
   *
   * @param key The name of the method to call.
   * @param args The arguments to pass to the method.
   * @return The result from calling the method.
   */
  template <size_t args_count>
  napi_value call(
      std::string const& key,
      std::array<napi_value, args_count> args) {
    return m_arkJS.call(this->getProperty(key), args, m_object);
  }

  napi_value call(std::string const& key, std::vector<napi_value> args) {
    return m_arkJS.call(this->getProperty(key), args, m_object);
  }

  napi_value
  call(std::string const& key, const napi_value* args, int argsCount) {
    return m_arkJS.call(this->getProperty(key), args, argsCount, m_object);
  }

  napi_value getProperty(std::string const& key);

  napi_value getProperty(napi_value key);

  /**
   * @brief Retrieves all key-value pairs of properties from the ArkTS
   * object.
   *
   * @return A vector of pairs representing the key-value pairs of properties.
   */
  std::vector<std::pair<napi_value, napi_value>> getKeyValuePairs();

 private:
  ArkJS m_arkJS;
  napi_value m_object;

  friend class RNOHNapiObjectBuilder;
};

/**
 * @api
 * RNOHNapiObjectBuilder helps construct a ArkTS object by adding
 * properties to it.
 */
class RNOHNapiObjectBuilder {
 public:
  /**
   * @brief Constructs an RNOHNapiObjectBuilder.
   *
   * This constructor initializes an object builder, optionally with an existing
   * ArkTS object.
   *
   * @param env The NAPI environment.
   * @param arkJS The ArkJS instance for interacting with NAPI.
   * @param object Optional, an existing ArkTS object to use as the base.
   */
  RNOHNapiObjectBuilder(napi_env env, ArkJS arkJS);

  RNOHNapiObjectBuilder(napi_env env, ArkJS arkJS, napi_value object);

  /**
   * @brief Adds a property to the object being constructed.
   *
   * This method allows adding various types of properties to the object,
   * including basic types like integers, booleans, strings, arrays, and more.
   *
   * @param name The name of the property.
   * @param value The value of the property.
   * @return The builder itself for method chaining.
   */
  RNOHNapiObjectBuilder& addProperty(const char* name, napi_value value);

  RNOHNapiObjectBuilder& addProperty(const char* name, bool value);

  RNOHNapiObjectBuilder& addProperty(const char* name, int value);

  RNOHNapiObjectBuilder& addProperty(
      const char* name,
      std::array<facebook::react::Float, 16> matrix);

  RNOHNapiObjectBuilder& addProperty(
      const char* name,
      facebook::react::Float value);

  RNOHNapiObjectBuilder& addProperty(const char* name, char const* value);

  RNOHNapiObjectBuilder& addProperty(
      const char* name,
      facebook::react::SharedColor value);

  RNOHNapiObjectBuilder& addProperty(
      const char* name,
      facebook::react::RectangleCorners<facebook::react::Float> value);

  RNOHNapiObjectBuilder& addProperty(const char* name, std::string value);

  RNOHNapiObjectBuilder& addProperty(const char* name, folly::dynamic value);

  /**
   * @brief Builds the constructed ArkTS object.
   *
   * This method finalizes the object construction and returns the resulting
   * NAPI value.
   *
   * @return The constructed ArkTS object.
   */
  napi_value build();

 private:
  ArkJS m_arkJS;
  napi_env m_env;
  napi_value m_object;
  std::vector<std::pair<std::string, napi_value>> m_properties;
};

/**
 * @api
 * Promise represents a ArkTS Promise object that can be used for async
 * operations.
 */
class Promise {
 public:
  /**
   * @brief Constructs a Promise object.
   *
   * Initializes the Promise class, representing a ArkTS promise.
   *
   * @param env The NAPI environment used for JS interactions.
   * @param value The NAPI value representing the promise.
   */
  Promise(napi_env env, napi_value value);

  /**
   * @brief Adds a success callback to the promise.
   *
   * This method registers a callback to be called when the promise is resolved.
   *
   * @param callback The callback to invoke on resolution.
   * @return The Promise object for chaining.
   */
  Promise& then(std::function<void(std::vector<folly::dynamic>)>&& callback);

  /**
   * @brief Adds a failure callback to the promise.
   *
   * This method registers a callback to be called when the promise is rejected.
   *
   * @param callback The callback to invoke on rejection.
   * @return The Promise object for chaining.
   */
  Promise& catch_(std::function<void(std::vector<folly::dynamic>)>&& callback);

 private:
  ArkJS m_arkJS;
  napi_value m_value;
};

/**
 * @api
 * NapiRef provides a reference to a NAPI object, ensuring it stays alive for
 * the duration of its use.
 */
class NapiRef final {
 public:
  NapiRef() = default;

  // rule of five constructors
  NapiRef(NapiRef const&) = default;
  NapiRef& operator=(NapiRef const&) = default;

  NapiRef(NapiRef&&) = default;
  NapiRef& operator=(NapiRef&&) = default;

  ~NapiRef() = default;

  /**
   * @brief Checks if the reference is valid.
   *
   * This operator allows checking if the NAPI reference is valid (non-null).
   *
   * @return `true` if the reference is valid, otherwise `false`.
   */
  operator bool() const {
    return m_ref != nullptr;
  }

 private:
  class Deleter {
   public:
    void operator()(napi_ref ref) const {
      m_threadGuard.assertThread();
      napi_delete_reference(m_env, ref);
    }

    napi_env m_env;
    rnoh::ThreadGuard m_threadGuard;
  };

  NapiRef(napi_env env, napi_ref ref) : m_env(env), m_ref(ref, Deleter{env}) {}

  napi_env m_env{};
  std::shared_ptr<napi_ref__> m_ref{nullptr};

  friend class ArkJS;
};

#endif // native_ArkJS_H

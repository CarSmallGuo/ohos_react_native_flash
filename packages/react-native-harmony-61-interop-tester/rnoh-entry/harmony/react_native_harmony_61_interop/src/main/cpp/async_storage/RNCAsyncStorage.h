#ifndef RNCASYNCSTORAGE_H
#define RNCASYNCSTORAGE_H
/**
 * NOTICE: This file is copied from @react-native-oh-tpl/async-storage and
 * adapted.
 *
 * AsyncStorage was initially part of React Native, which is why this copyright
 * header is used. It was later extracted and moved to a separate library.
 * @react-native-oh-tpl/async-storage is based on
 * @react-native-async-storage/async-storage and has been slightly adapted for
 * OHOS.
 */

#pragma once

#include "RNOH/ArkTSTurboModule.h"

namespace rnoh {

class JSI_EXPORT RNCAsyncStorage : public ArkTSTurboModule {
 public:
  RNCAsyncStorage(
      const ArkTSTurboModule::Context& ctx,
      const std::string& name);
};

} // namespace rnoh
#endif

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

#include "RNCAsyncStorage.h"

namespace rnoh {
using namespace facebook;

RNCAsyncStorage::RNCAsyncStorage(
    const ArkTSTurboModule::Context& ctx,
    const std::string& name)
    : ArkTSTurboModule(ctx, name) {
  methodMap_ = {
      ARK_METHOD_METADATA(multiGet, 2),
      ARK_METHOD_METADATA(multiSet, 2),
      ARK_METHOD_METADATA(multiRemove, 2),
      ARK_METHOD_METADATA(multiMerge, 2),
      ARK_METHOD_METADATA(getAllKeys, 1),
      ARK_METHOD_METADATA(clear, 1),
  };
}

} // namespace rnoh

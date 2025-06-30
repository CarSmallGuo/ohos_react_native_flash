/**
 * Copyright (c) 2025 Huawei Technologies Co., Ltd.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include "UIContextHandle.h"

#include <string>

#include "RNOH/RNOHError.h"
namespace rnoh {
ArkUI_ContextHandle UIContextHandle::m_contextHandle = nullptr;

void UIContextHandle::SetUIContext(napi_env env, napi_value value) {
    ArkUI_ContextHandle newContext = nullptr;
    auto status = OH_ArkUI_GetContextFromNapiValue(env, value, &newContext);
    if (status != ARKUI_ERROR_CODE_NO_ERROR) {
      throw RNOHError(
          "UIContextHandle operation failed with code: " +
          std::to_string(status));
    }
    std::lock_guard<std::mutex> lock(s_mutex);
    m_contextHandle = newContext;
}

ArkUI_ContextHandle UIContextHandle::GetUIContext() {
    std::lock_guard<std::mutex> lock(s_mutex);
    if (m_contextHandle == nullptr) {
        throw RNOHError("UIContext not initialized.");
    }
    return m_contextHandle;
}

} // namespace rnoh

/**
 * Copyright (c) 2025 Huawei Technologies Co., Ltd.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#pragma once

#include <arkui/native_node_napi.h>
#include <arkui/native_type.h>
#include <js_native_api.h>
#include <js_native_api_types.h>
#include <mutex>

namespace rnoh {

class UIContextHandle final {
public:
    static void SetUIContext(napi_env env, napi_value value);
    static ArkUI_ContextHandle GetUIContext();

private:
    static inline std::mutex s_mutex;
    static ArkUI_ContextHandle m_contextHandle;
};

} // namespace rnoh

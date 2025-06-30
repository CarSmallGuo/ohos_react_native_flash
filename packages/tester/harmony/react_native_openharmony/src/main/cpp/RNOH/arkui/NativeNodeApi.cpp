/**
 * Copyright (c) 2024 Huawei Technologies Co., Ltd.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include "NativeNodeApi.h"
#include <glog/logging.h>

#include "deviceinfo.h"
#include "UIContextHandle.h"

namespace rnoh {
namespace {
constexpr int32_t SDK_API_20 = 20; // The initial version of OH_ArkUI_RunTaskInScope API
constexpr int32_t ARKUI_ERROR_CODE_INTERNAL_ERROR_INNER = 100001;

struct SetAttributeTaskData {
    ArkUI_NodeHandle node;
    ArkUI_NodeAttributeType attribute;
    ArkUI_AttributeItem item;
};

struct ResetAttributeTaskData {
    ArkUI_NodeHandle node;
    ArkUI_NodeAttributeType attribute;
};

// OH_ArkUI_RunTaskInScope is only supported in API Level 20 and above versions
inline bool IsNewAPIVersion() {
    return OH_GetSdkApiVersion() >= SDK_API_20;
}
}

ArkUI_NativeNodeAPI_1* NativeNodeApi::getInstance() {
  static ArkUI_NativeNodeAPI_1* INSTANCE = nullptr;
  if (INSTANCE == nullptr) {
    OH_ArkUI_GetModuleInterface(
        ARKUI_NATIVE_NODE, ArkUI_NativeNodeAPI_1, INSTANCE);
    if (INSTANCE == nullptr) {
      LOG(FATAL) << "Failed to get native node API instance.";
    }
  }
  return INSTANCE;
}

int32_t NativeNodeApi::SetAttribute(
    ArkUI_NodeHandle node, ArkUI_NodeAttributeType attribute, const ArkUI_AttributeItem* item)
{
    if (!IsNewAPIVersion()) {
        return NativeNodeApi::getInstance()->setAttribute(node, attribute, item);
    } else {
        if (!UIContextHandle::GetUIContext()) {
            LOG(ERROR) << "SetAttribute failed: uiContext not found for node";
            return ARKUI_ERROR_CODE_INTERNAL_ERROR_INNER;
        }

        auto* taskData = new SetAttributeTaskData{ node, attribute, *item };
        static void(*callback)(void*) = [](void* userData) {
            SetAttributeTaskData* data = static_cast<SetAttributeTaskData*>(userData);
            if (data == nullptr) {
                LOG(ERROR) << "SetAttribute callback called with null userData";
                return;
            }
            ArkUI_NativeNodeAPI_1* api = nullptr;
            OH_ArkUI_GetModuleInterface(ARKUI_NATIVE_NODE, ArkUI_NativeNodeAPI_1, api);
            if (api != nullptr) {
                api->setAttribute(data->node, data->attribute, &(data->item));
            } else {
                LOG(ERROR) << "SetAttribute failed: OH_ArkUI_GetModuleInterface error";
            }
            delete data;
        };
        int32_t result = OH_ArkUI_RunTaskInScope(UIContextHandle::GetUIContext(), taskData, callback);
        if (result != ARKUI_ERROR_CODE_NO_ERROR) {
            delete taskData;
            LOG(ERROR) << "SetAttribute failed to run task in scope";
        }
        return result;
    }
}

int32_t NativeNodeApi::ResetAttribute(
    ArkUI_NodeHandle node, ArkUI_NodeAttributeType attribute)
{
    if (!IsNewAPIVersion()) {
        return NativeNodeApi::getInstance()->resetAttribute(node, attribute);
    } else {
        if (!UIContextHandle::GetUIContext()) {
            LOG(ERROR) << "ResetAttribute failed: uiContext not found for node";
            return ARKUI_ERROR_CODE_INTERNAL_ERROR_INNER;
        }

        auto* taskData = new ResetAttributeTaskData{ node, attribute };
        static void(*callback)(void*) = [](void* userData) {
            ResetAttributeTaskData* data = static_cast<ResetAttributeTaskData*>(userData);
            if (data == nullptr) {
                LOG(ERROR) << "ResetAttribute callback called with null userData";
                return;
            }
            ArkUI_NativeNodeAPI_1* api = nullptr;
            OH_ArkUI_GetModuleInterface(ARKUI_NATIVE_NODE, ArkUI_NativeNodeAPI_1, api);
            if (api != nullptr) {
                api->resetAttribute(data->node, data->attribute);
            } else {
                LOG(ERROR) << "ResetAttribute failed: OH_ArkUI_GetModuleInterface error";
            }
            delete data;
        };
        int32_t result = OH_ArkUI_RunTaskInScope(UIContextHandle::GetUIContext(), taskData, callback);
        if (result != ARKUI_ERROR_CODE_NO_ERROR) {
            delete taskData;
            LOG(ERROR) << "ResetAttribute failed to run task in scope";
        }
        return result;
    }
}

} // namespace rnoh
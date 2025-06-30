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
static const int32_t SDK_API_20 = 20;
static const int32_t ARKUI_ERROR_CODE_INTERNAL_ERROR_INNER = 100001;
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
    auto sdkApiVersion = OH_GetSdkApiVersion();
    if (sdkApiVersion < SDK_API_20) {
        return NativeNodeApi::getInstance()->setAttribute(node, attribute, item);
    } else {
        auto uiContext = OH_ArkUI_GetContextByNode(node);
        if (!UIContextHandle::GetUIContext()) {
            LOG(ERROR) << "SetAttribute failed: uiContext not found for node";
            return ARKUI_ERROR_CODE_INTERNAL_ERROR_INNER;
        }

        struct TaskData {
            ArkUI_NodeHandle node;
            ArkUI_NodeAttributeType attribute;
            ArkUI_AttributeItem item;
        };
        auto* taskData = new TaskData{ node, attribute, *item };
        static void(*callback)(void*) = [](void* userData) {
            TaskData* data = static_cast<TaskData*>(userData);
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
    auto sdkApiVersion = OH_GetSdkApiVersion();
    if (sdkApiVersion < SDK_API_20) {
        return NativeNodeApi::getInstance()->resetAttribute(node, attribute);
    } else {
        if (!UIContextHandle::GetUIContext()) {
            LOG(ERROR) << "ResetAttribute failed: uiContext not found for node";
            return ARKUI_ERROR_CODE_INTERNAL_ERROR_INNER;
        }

        struct TaskData { ArkUI_NodeHandle node; ArkUI_NodeAttributeType attribute; };
        auto* taskData = new TaskData{ node, attribute };
        static void(*callback)(void*) = [](void* userData) {
            TaskData* data = static_cast<TaskData*>(userData);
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
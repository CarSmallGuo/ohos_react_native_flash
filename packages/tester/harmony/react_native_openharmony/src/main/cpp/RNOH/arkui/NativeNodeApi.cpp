/**
 * Copyright (c) 2024 Huawei Technologies Co., Ltd.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include "NativeNodeApi.h"
#include <glog/logging.h>

#include "deviceinfo.h"

namespace rnoh {
namespace {
static const int32_t SDK_API_20 = 20;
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
        NativeNodeApi::SetAttribute(node, attribute, item);
        return 0;
    } else {
        auto uiContext = OH_ArkUI_GetContextByNode(node);
        if (!uiContext) {
            LOG(ERROR) << "SetAttribute failed: uiContext not found for node";
            return -1;
        }

        struct TaskData {
            ArkUI_NodeHandle node;
            ArkUI_NodeAttributeType attribute;
            ArkUI_AttributeItem item;
        };
        auto* taskData = new TaskData{ node, attribute, *item };
        static void(*callback)(void*) = [](void* userData) {
            std::unique_ptr<TaskData> data(static_cast<TaskData*>(userData));
            if (auto* api = NativeNodeApi::getInstance()) {
                api->setAttribute(data->node, data->attribute, &(data->item));
            }
        };
        return OH_ArkUI_RunTaskInScope(uiContext, taskData, callback);
    }
}

int32_t NativeNodeApi::ResetAttribute(
    ArkUI_NodeHandle node, ArkUI_NodeAttributeType attribute)
{
    auto sdkApiVersion = OH_GetSdkApiVersion();
    if (sdkApiVersion < SDK_API_20) {
        NativeNodeApi::ResetAttribute(node, attribute);
        return 0;
    } else {
        auto uiContext = OH_ArkUI_GetContextByNode(node);
        if (!uiContext) {
            LOG(ERROR) << "ResetAttribute failed: uiContext not found for node";
            return -1;
        }

        struct TaskData { ArkUI_NodeHandle node; ArkUI_NodeAttributeType attribute; };
        auto* taskData = new TaskData{ node, attribute };
        static void(*callback)(void*) = [](void* userData) {
            std::unique_ptr<TaskData> data(static_cast<TaskData*>(userData));
            if (auto* api = NativeNodeApi::getInstance()) {
                api->resetAttribute(data->node, data->attribute);
            }
        };
        return OH_ArkUI_RunTaskInScope(uiContext, taskData, callback);
    }
}

} // namespace rnoh
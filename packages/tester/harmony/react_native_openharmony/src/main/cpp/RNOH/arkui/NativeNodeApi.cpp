/**
 * Copyright (c) 2024 Huawei Technologies Co., Ltd.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include "NativeNodeApi.h"
#include <glog/logging.h>

namespace rnoh {
namespace {
struct SetAttributeTaskData {
  ArkUI_NodeHandle node;
  ArkUI_NodeAttributeType attribute;
  ArkUI_AttributeItem item;
};

struct ResetAttributeTaskData {
  ArkUI_NodeHandle node;
  ArkUI_NodeAttributeType attribute;
};
struct CreateNodeData {
  ArkUI_NodeType type;
  ArkUI_NodeHandle nodeHandle;
};
} // namespace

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

int32_t NativeNodeApi::setAttributeWithUIContext(
    ArkUI_ContextHandle uiContext,
    ArkUI_NodeHandle node,
    ArkUI_NodeAttributeType attribute,
    const ArkUI_AttributeItem* item) {
// The initial version of OH_ArkUI_RunTaskInScope API
#ifdef SDK_VERSION_GREATER_THAN_20
  if (uiContext == nullptr) {
    return NativeNodeApi::getInstance()->setAttribute(node, attribute, item);
  }
  auto* taskData = new SetAttributeTaskData{node, attribute, *item};
  static void (*callback)(void*) = [](void* userData) {
    SetAttributeTaskData* data = static_cast<SetAttributeTaskData*>(userData);
    if (data == nullptr) {
      LOG(ERROR)
          << "setAttributeWithUIContext callback called with null userData";
      return;
    }
    ArkUI_NativeNodeAPI_1* api = nullptr;
    OH_ArkUI_GetModuleInterface(ARKUI_NATIVE_NODE, ArkUI_NativeNodeAPI_1, api);
    if (api != nullptr) {
      api->setAttribute(data->node, data->attribute, &(data->item));
    } else {
      LOG(ERROR)
          << "setAttributeWithUIContext failed: OH_ArkUI_GetModuleInterface error";
    }
    delete data;
  };
  int32_t result = OH_ArkUI_RunTaskInScope(uiContext, taskData, callback);
  if (result != ARKUI_ERROR_CODE_NO_ERROR) {
    delete taskData;
    LOG(ERROR) << "setAttributeWithUIContext failed to run task in scope";
  }
  return result;
#endif
  return NativeNodeApi::getInstance()->setAttribute(node, attribute, item);
}

int32_t NativeNodeApi::resetAttributeWithUIContext(
    ArkUI_ContextHandle uiContext,
    ArkUI_NodeHandle node,
    ArkUI_NodeAttributeType attribute) {
#ifdef SDK_VERSION_GREATER_THAN_20
  if (uiContext == nullptr) {
    return NativeNodeApi::getInstance()->resetAttribute(node, attribute);
  }
  auto* taskData = new ResetAttributeTaskData{node, attribute};
  static void (*callback)(void*) = [](void* userData) {
    ResetAttributeTaskData* data =
        static_cast<ResetAttributeTaskData*>(userData);
    if (data == nullptr) {
      LOG(ERROR)
          << "resetAttributeWithUIContext callback called with null userData";
      return;
    }
    ArkUI_NativeNodeAPI_1* api = nullptr;
    OH_ArkUI_GetModuleInterface(ARKUI_NATIVE_NODE, ArkUI_NativeNodeAPI_1, api);
    if (api != nullptr) {
      api->resetAttribute(data->node, data->attribute);
    } else {
      LOG(ERROR)
          << "resetAttributeWithUIContext failed: OH_ArkUI_GetModuleInterface error";
    }
    delete data;
  };
  int32_t result = OH_ArkUI_RunTaskInScope(uiContext, taskData, callback);
  if (result != ARKUI_ERROR_CODE_NO_ERROR) {
    delete taskData;
    LOG(ERROR) << "resetAttributeWithUIContext failed to run task in scope";
  }
  return result;
#endif
  return NativeNodeApi::getInstance()->resetAttribute(node, attribute);
}

ArkUI_NodeHandle NativeNodeApi::createNodeWithUIContext(
    ArkUI_ContextHandle uiContext,
    ArkUI_NodeType nodeType) {
#ifdef SDK_VERSION_GREATER_THAN_20
  if (uiContext == nullptr) {
    return NativeNodeApi::getInstance()->createNode(nodeType);
  }
  CreateNodeData data{nodeType, nullptr};
  int32_t result =
      OH_ArkUI_RunTaskInScope(uiContext, &data, [](void* userData) {
        ArkUI_NativeNodeAPI_1* api = nullptr;
        OH_ArkUI_GetModuleInterface(
            ARKUI_NATIVE_NODE, ArkUI_NativeNodeAPI_1, api);
        if (api != nullptr) {
          CreateNodeData* ctx = static_cast<CreateNodeData*>(userData);
          ctx->nodeHandle = api->createNode(ctx->type);
        } else {
          LOG(ERROR) << "createNodeWithUIContext failed: "
                     << "ArkUI_NativeNodeAPI_1 nullptr.";
        }
      });

  if (result != ARKUI_ERROR_CODE_NO_ERROR) {
    LOG(ERROR) << "OH_ArkUI_RunTaskInScope error is " << result;
    if (data.nodeHandle != nullptr) {
      NativeNodeApi::getInstance()->disposeNode(data.nodeHandle);
    }
  } else if (data.nodeHandle != nullptr) {
    return data.nodeHandle;
  }
#endif
  return NativeNodeApi::getInstance()->createNode(nodeType);
}

} // namespace rnoh
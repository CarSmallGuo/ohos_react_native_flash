/**
 * Copyright (c) 2024 Huawei Technologies Co., Ltd.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include "NativeNodeApi.h"
#include <deviceinfo.h>
#include <glog/logging.h>
#include "DynamicArkUILoader.h"
#include "RNOH/ArkTSBridge.h"

namespace rnoh {
namespace {
// The initial version of OH_ArkUI_RunTaskInScope API
constexpr int32_t OH_SDK_API_LEVEL_20 = 20;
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

// OH_ArkUI_RunTaskInScope is only supported in API Level 20 and above versions
bool IsNewAPIVersion() {
    auto result = OH_GetSdkApiVersion() >= 20;
    if (result) {
        DynamicArkUILoader::init();
    }
    return result && DynamicArkUILoader::isAvailable();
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

int32_t NativeNodeApi::setAttributeWithUIContext(
    ArkUI_ContextHandle uiContext,
    ArkUI_NodeHandle node,
    ArkUI_NodeAttributeType attribute,
    const ArkUI_AttributeItem* item) {
  if (IsNewAPIVersion()) {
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
      NativeNodeApi::getInstance()->setAttribute(
          data->node, data->attribute, &(data->item));
      delete data;
    };
    int32_t result = DynamicArkUILoader::getRunTaskFunction()(
        uiContext, taskData, callback);
    if (result != ARKUI_ERROR_CODE_NO_ERROR) {
      delete taskData;
      LOG(ERROR) << "setAttributeWithUIContext failed to run task in scope";
    }
    return result;
  } else {
    return NativeNodeApi::getInstance()->setAttribute(node, attribute, item);
  }
}

int32_t NativeNodeApi::resetAttributeWithUIContext(
    ArkUI_ContextHandle uiContext,
    ArkUI_NodeHandle node,
    ArkUI_NodeAttributeType attribute) {
  if (IsNewAPIVersion()) {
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
      NativeNodeApi::getInstance()->resetAttribute(data->node, data->attribute);
      delete data;
    };
    int32_t result = DynamicArkUILoader::getRunTaskFunction()(
        uiContext, taskData, callback);
    if (result != ARKUI_ERROR_CODE_NO_ERROR) {
      delete taskData;
      LOG(ERROR) << "resetAttributeWithUIContext failed to run task in scope";
    }
    return result;
  } else {
    return NativeNodeApi::getInstance()->resetAttribute(node, attribute);
  }
}

ArkUI_NodeHandle NativeNodeApi::createNodeWithUIContext(
    ArkUI_ContextHandle uiContext,
    ArkUI_NodeType nodeType) {
  if (IsNewAPIVersion()) {
    if (uiContext == nullptr) {
      return NativeNodeApi::getInstance()->createNode(nodeType);
    }
    CreateNodeData data{nodeType, nullptr};
    int32_t result = DynamicArkUILoader::getRunTaskFunction()(
        uiContext, &data, [](void* userData) {
          CreateNodeData* data = static_cast<CreateNodeData*>(userData);
          if (data == nullptr) {
            LOG(ERROR)
                << "createNodeWithUIContext callback called with null userData";
            return;
          }
          data->nodeHandle = NativeNodeApi::getInstance()->createNode(data->type);
        });

    if (result == ARKUI_ERROR_CODE_NO_ERROR && data.nodeHandle != nullptr) {
      return data.nodeHandle;
    } else {
      if (data.nodeHandle != nullptr) {
        NativeNodeApi::getInstance()->disposeNode(data.nodeHandle);
      }
      return NativeNodeApi::getInstance()->createNode(nodeType);
    }
  } else {
    return NativeNodeApi::getInstance()->createNode(nodeType);
  }
}

} // namespace rnoh
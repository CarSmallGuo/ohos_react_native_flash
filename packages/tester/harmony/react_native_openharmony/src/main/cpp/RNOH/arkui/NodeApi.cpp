/**
 * Copyright (c) 2024 Huawei Technologies Co., Ltd.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include <deviceinfo.h>
#include <stdexcept>
#include "DynamicArkUILoader.h"
#include "NodeApi.h"
#include "glog/logging.h"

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

// OH_ArkUI_RunTaskInScope is only supported in API Level 20 and above versions
bool IsNewAPIVersion() {
  auto result = OH_GetSdkApiVersion() >= 20;
  if (result) {
    DynamicArkUILoader::init();
  }
  return result && DynamicArkUILoader::isAvailable();
}

} // namespace

NodeApi::NodeApi(ArkUI_ContextHandle uiContext) : m_uiContext(uiContext) {}

ArkUI_NodeHandle NodeApi::createNode(ArkUI_NodeType nodeType) {
  if (IsNewAPIVersion() && m_uiContext != nullptr) {
    return createNodeWithUIContext(nodeType);
  }

  return NativeNodeApi::getInstance()->createNode(nodeType);
}

int32_t NodeApi::setAttribute(
    ArkUI_NodeHandle node,
    ArkUI_NodeAttributeType attribute,
    const ArkUI_AttributeItem* item) {
  if (IsNewAPIVersion() && m_uiContext != nullptr) {
    return setAttributeWithUIContext(node, attribute, item);
  }

  return NativeNodeApi::getInstance()->setAttribute(node, attribute, item);
}

int32_t NodeApi::resetAttribute(
    ArkUI_NodeHandle node,
    ArkUI_NodeAttributeType attribute) {
  if (IsNewAPIVersion() && m_uiContext != nullptr) {
    return resetAttributeWithUIContext(node, attribute);
  }

  return NativeNodeApi::getInstance()->resetAttribute(node, attribute);
}

ArkUI_NodeHandle NodeApi::createNodeWithUIContext(ArkUI_NodeType nodeType) {
  CreateNodeData data{nodeType, nullptr};
  int32_t result = DynamicArkUILoader::getRunTaskFunction()(
      m_uiContext, &data, [](void* userData) {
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
}

int32_t NodeApi::setAttributeWithUIContext(
    ArkUI_NodeHandle node,
    ArkUI_NodeAttributeType attribute,
    const ArkUI_AttributeItem* item) {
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
  int32_t result =
      DynamicArkUILoader::getRunTaskFunction()(m_uiContext, taskData, callback);
  if (result != ARKUI_ERROR_CODE_NO_ERROR) {
    delete taskData;
    LOG(ERROR) << "setAttributeWithUIContext failed to run task in scope";
  }
  return result;
}

int32_t NodeApi::resetAttributeWithUIContext(
    ArkUI_NodeHandle node,
    ArkUI_NodeAttributeType attribute) {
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
  int32_t result =
      DynamicArkUILoader::getRunTaskFunction()(m_uiContext, taskData, callback);
  if (result != ARKUI_ERROR_CODE_NO_ERROR) {
    delete taskData;
    LOG(ERROR) << "resetAttributeWithUIContext failed to run task in scope";
  }
  return result;
}
} // namespace rnoh

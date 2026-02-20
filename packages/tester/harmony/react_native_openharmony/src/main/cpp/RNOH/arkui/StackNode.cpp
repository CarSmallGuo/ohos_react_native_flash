/**
 * Copyright (c) 2024 Huawei Technologies Co., Ltd.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include "StackNode.h"

#include <atomic>
#include <glog/logging.h>
#include <memory>
#include "NativeNodeApi.h"

namespace rnoh {

// Static counter for StackNode instances
static std::atomic<int> s_stackNodeCounter{0};

StackNode::StackNode(const ArkUINode::Context::Shared& context)
    : ArkUINode(context, ArkUI_NodeType::ARKUI_NODE_STACK),
      m_stackNodeDelegate(nullptr) {
  int nodeIndex = s_stackNodeCounter.fetch_add(1);

  // Get Inspector UniqueId (requires API 20+)
  // Try to call the function directly - if not available at link time,
  // the build will fail and you'll know to upgrade SDK
  int32_t uniqueId = -1;
  int32_t result = OH_ArkUI_NodeUtils_GetNodeUniqueId(m_nodeHandle, &uniqueId);
  if (result != 0) {
    LOG(WARNING) << "[StackNode] Failed to get UniqueId, error=" << result;
  }

  DLOG(INFO) << "[StackNode] Constructor called, index=" << nodeIndex
            << ", handle=" << reinterpret_cast<uintptr_t>(m_nodeHandle)
            << ", uniqueId(Inspector)=" << uniqueId
            << ", this=" << reinterpret_cast<uintptr_t>(this);

#ifdef ALL_CONTAINERS_CLICKABLE
  registerNodeEvent(NODE_ON_CLICK);
#endif
  registerNodeEvent(NODE_ON_HOVER);
}

void StackNode::insertChild(ArkUINode& child, std::size_t index) {
  m_nodeApi->insertChildAt(
      m_nodeHandle, child.getArkUINodeHandle(), static_cast<int32_t>(index));
}

void StackNode::addChild(ArkUINode& child) {
  m_nodeApi->addChild(m_nodeHandle, child.getArkUINodeHandle());
}

void StackNode::removeChild(ArkUINode& child) {
  if (child.isFocused()) {
    child.setFocusStatus(0);
  }
  maybeThrow(NativeNodeApi::getInstance()->removeChild(
      m_nodeHandle, child.getArkUINodeHandle()));
}

void StackNode::setStackNodeDelegate(StackNodeDelegate* stackNodeDelegate) {
  m_stackNodeDelegate = stackNodeDelegate;
}

void StackNode::onNodeEvent(
    ArkUI_NodeEventType eventType,
    EventArgs& eventArgs) {
  ArkUINode::onNodeEvent(eventType, eventArgs);
  if (eventType == ArkUI_NodeEventType::NODE_ON_CLICK &&
      eventArgs[3].i32 != UI_INPUT_EVENT_SOURCE_TYPE_TOUCH_SCREEN &&
      eventArgs[3].i32 != UI_INPUT_EVENT_SOURCE_TYPE_MOUSE) {
    onClick();
  }
  if (eventType == ArkUI_NodeEventType::NODE_ON_HOVER) {
    if (m_stackNodeDelegate != nullptr) {
      if (eventArgs[0].i32 != 0) {
        m_stackNodeDelegate->onHoverIn();
      } else {
        m_stackNodeDelegate->onHoverOut();
      }
    }
  }
}

void StackNode::onClick() {
  if (m_stackNodeDelegate != nullptr) {
    m_stackNodeDelegate->onClick();
  }
}

StackNode::~StackNode() {
  unregisterNodeEvent(NODE_ON_CLICK);
  unregisterNodeEvent(NODE_ON_HOVER);
  NativeNodeApi::getInstance()->removeAllChildren(m_nodeHandle);
}

StackNode& StackNode::setAlign(int32_t align) {
  ArkUI_NumberValue value[] = {{.i32 = align}};
  ArkUI_AttributeItem item = {.value = value, .size = 1};
  m_nodeApi->setAttribute(m_nodeHandle, NODE_STACK_ALIGN_CONTENT, &item);
  return *this;
}
} // namespace rnoh

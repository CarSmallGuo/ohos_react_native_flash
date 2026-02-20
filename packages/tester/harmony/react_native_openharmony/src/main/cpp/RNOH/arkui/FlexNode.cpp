/**
 * Copyright (c) 2024 Huawei Technologies Co., Ltd.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include "FlexNode.h"

#include <atomic>
#include <glog/logging.h>
#include "NativeNodeApi.h"

namespace rnoh {

// Static counter for FlexNode instances
static std::atomic<int> s_flexNodeCounter{0};

FlexNode::FlexNode(const ArkUINode::Context::Shared& context)
    : ArkUINode(context, ArkUI_NodeType::ARKUI_NODE_FLEX),
      m_flexNodeDelegate(nullptr),
      m_flexDirection(1),   // ARKUI_FLEX_DIRECTION_COLUMN
      m_flexWrap(0),        // ARKUI_FLEX_WRAP_NO_WRAP
      m_justifyContent(1),  // ARKUI_FLEX_ALIGNMENT_START
      m_alignItems(4) {     // ARKUI_ITEM_ALIGNMENT_STRETCH
  int nodeIndex = s_flexNodeCounter.fetch_add(1);

  // Get Inspector UniqueId (requires API 20+)
  int32_t uniqueId = -1;
  int32_t result = OH_ArkUI_NodeUtils_GetNodeUniqueId(m_nodeHandle, &uniqueId);
  if (result != 0) {
    LOG(WARNING) << "[FlexNode] Failed to get UniqueId, error=" << result;
  }

  DLOG(INFO) << "[FlexNode] Constructor called, index=" << nodeIndex
            << ", handle=" << reinterpret_cast<uintptr_t>(m_nodeHandle)
            << ", uniqueId(Inspector)=" << uniqueId
            << ", this=" << reinterpret_cast<uintptr_t>(this);

  // Apply default flex options to ArkUI node
  // This ensures NODE_FLEX_OPTION is set even before any layout properties are applied
  applyFlexOptions();

#ifdef ALL_CONTAINERS_CLICKABLE
  registerNodeEvent(NODE_ON_CLICK);
#endif
  registerNodeEvent(NODE_ON_HOVER);

  /**
   * This is for 2in1 FlexNode focusing problem, focusing would
   * raise the component and setting ZIndex as 2^31-1, which would
   * setting it at the top to display.
   * Setting z-index ahead would prevent focusing drawing to
   * set the z-index again.
   */
  ArkUI_NumberValue zIndexValue[] = {{.i32 = 0}};
  ArkUI_AttributeItem zIndexItem = {.value = zIndexValue, .size = 1};
  m_nodeApi->setAttribute(m_nodeHandle, NODE_Z_INDEX, &zIndexItem);
}

FlexNode::~FlexNode() {
  unregisterNodeEvent(NODE_ON_CLICK);
  unregisterNodeEvent(NODE_ON_HOVER);
  NativeNodeApi::getInstance()->removeAllChildren(m_nodeHandle);
}

void FlexNode::insertChild(ArkUINode& child, std::size_t index) {
  m_nodeApi->insertChildAt(
      m_nodeHandle, child.getArkUINodeHandle(), static_cast<int32_t>(index));
}

void FlexNode::addChild(ArkUINode& child) {
  m_nodeApi->addChild(m_nodeHandle, child.getArkUINodeHandle());
}

void FlexNode::removeChild(ArkUINode& child) {
  if (child.isFocused()) {
    child.setFocusStatus(0);
  }
  maybeThrow(NativeNodeApi::getInstance()->removeChild(
      m_nodeHandle, child.getArkUINodeHandle()));
}

void FlexNode::setFlexNodeDelegate(FlexNodeDelegate* delegate) {
  m_flexNodeDelegate = delegate;
}

void FlexNode::onNodeEvent(
    ArkUI_NodeEventType eventType,
    EventArgs& eventArgs) {
  ArkUINode::onNodeEvent(eventType, eventArgs);

  if (eventType == ArkUI_NodeEventType::NODE_ON_CLICK &&
      eventArgs[3].i32 != UI_INPUT_EVENT_SOURCE_TYPE_TOUCH_SCREEN &&
      eventArgs[3].i32 != UI_INPUT_EVENT_SOURCE_TYPE_MOUSE) {
    onClick();
  }

  if (eventType == ArkUI_NodeEventType::NODE_ON_HOVER) {
    if (m_flexNodeDelegate != nullptr) {
      if (eventArgs[0].i32 != 0) {
        m_flexNodeDelegate->onHoverIn();
      } else {
        m_flexNodeDelegate->onHoverOut();
      }
    }
  }
}

void FlexNode::onClick() {
  if (m_flexNodeDelegate != nullptr) {
    m_flexNodeDelegate->onClick();
  }
}

FlexNode& FlexNode::setFocusable(bool focusable) {
#ifndef ALL_CONTAINERS_CLICKABLE
  if (focusable) {
    registerNodeEvent(NODE_ON_CLICK);
  } else {
    unregisterNodeEvent(NODE_ON_CLICK);
  }
#endif
  int32_t focusableValue = focusable;
  ArkUI_NumberValue preparedFocusable[] = {{.i32 = focusableValue}};
  ArkUI_AttributeItem focusItem = {
      preparedFocusable, sizeof(preparedFocusable) / sizeof(ArkUI_NumberValue)};
  m_nodeApi->setAttribute(m_nodeHandle, NODE_FOCUSABLE, &focusItem);
  return *this;
}

void FlexNode::applyFlexOptions() {
  DLOG(INFO) << "[FlexNode] applyFlexOptions: direction=" << m_flexDirection
            << ", wrap=" << m_flexWrap
            << ", justify=" << m_justifyContent
            << ", align=" << m_alignItems;

  // NODE_FLEX_OPTION takes 4 values:
  // [0] = flexDirection (ARKUI_FLEX_DIRECTION_*)
  // [1] = flexWrap (ARKUI_FLEX_WRAP_*)
  // [2] = justifyContent (ARKUI_FLEX_ALIGNMENT_*)
  // [3] = alignItems (ARKUI_ITEM_ALIGNMENT_*)
  ArkUI_NumberValue value[] = {
      {.i32 = m_flexDirection},
      {.i32 = m_flexWrap},
      {.i32 = m_justifyContent},
      {.i32 = m_alignItems}};
  ArkUI_AttributeItem item = {.value = value, .size = 4};
  m_nodeApi->setAttribute(m_nodeHandle, NODE_FLEX_OPTION, &item);
}

ArkUINode& FlexNode::setJustifyContent(int32_t justifyContent) {
  // Input is already an ArkUI ARKUI_FLEX_ALIGNMENT_* value
  // (converted by DirectNodeLayoutHelper::convertJustifyContent)
  DLOG(INFO) << "[FlexNode] setJustifyContent: " << justifyContent;
  m_justifyContent = justifyContent;
  applyFlexOptions();
  return *this;
}

ArkUINode& FlexNode::setAlignItems(int32_t alignItems) {
  // Input is already an ArkUI ARKUI_ITEM_ALIGNMENT_* value
  // (converted by DirectNodeLayoutHelper::convertAlignItems)
  DLOG(INFO) << "[FlexNode] setAlignItems: " << alignItems;
  m_alignItems = alignItems;
  applyFlexOptions();
  return *this;
}

ArkUINode& FlexNode::setFlexDirection(int32_t flexDirection) {
  // Input is already an ArkUI ARKUI_FLEX_DIRECTION_* value
  // (converted by DirectNodeLayoutHelper::convertFlexDirection)
  DLOG(INFO) << "[FlexNode] setFlexDirection: " << flexDirection;
  m_flexDirection = flexDirection;
  applyFlexOptions();
  return *this;
}

ArkUINode& FlexNode::setFlexWrap(int32_t flexWrap) {
  // Input is already an ArkUI ARKUI_FLEX_WRAP_* value
  // (converted by DirectNodeLayoutHelper::convertFlexWrap)
  DLOG(INFO) << "[FlexNode] setFlexWrap: " << flexWrap;
  m_flexWrap = flexWrap;
  applyFlexOptions();
  return *this;
}

} // namespace rnoh

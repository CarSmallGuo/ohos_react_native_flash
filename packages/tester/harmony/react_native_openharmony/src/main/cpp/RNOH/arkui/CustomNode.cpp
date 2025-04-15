/**
 * Copyright (c) 2024 Huawei Technologies Co., Ltd.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include "CustomNode.h"

#include <glog/logging.h>
#include <memory>
#include "NativeNodeApi.h"

namespace rnoh {
static const int32_t ON_MEASURE_TARGET_ID = 89;
static const int32_t ON_LAYOUT_TARGET_ID = 90;

void CustomNode::receiveCustomEvent(ArkUI_NodeCustomEvent* event) {
  auto* node = reinterpret_cast<CustomNode*>(
      OH_ArkUI_NodeCustomEvent_GetUserData(event));

  auto type = OH_ArkUI_NodeCustomEvent_GetEventType(event);
  switch (type) {
    case ARKUI_NODE_CUSTOM_EVENT_ON_MEASURE:
      node->onMeasure();
      node->onMeasure(type);
      break;
    case ARKUI_NODE_CUSTOM_EVENT_ON_LAYOUT:
      node->onLayout();
    default:
      break;
  }
}

CustomNode::CustomNode()
    : ArkUINode(NativeNodeApi::getInstance()->createNode(
          ArkUI_NodeType::ARKUI_NODE_CUSTOM)),
      m_customNodeDelegate(nullptr) {
  registerNodeEvent(NODE_ON_CLICK);
  registerNodeEvent(NODE_ON_HOVER);
  registerNodeEvent(NODE_EVENT_ON_AREA_CHANGE);
  maybeThrow(NativeNodeApi::getInstance()->addNodeCustomEventReceiver(
      m_nodeHandle, receiveCustomEvent));
  maybeThrow(NativeNodeApi::getInstance()->registerNodeCustomEvent(
      m_nodeHandle,
      ARKUI_NODE_CUSTOM_EVENT_ON_MEASURE,
      ON_MEASURE_TARGET_ID,
      this));
  maybeThrow(NativeNodeApi::getInstance()->registerNodeCustomEvent(
      m_nodeHandle,
      ARKUI_NODE_CUSTOM_EVENT_ON_LAYOUT,
      ON_LAYOUT_TARGET_ID,
      this));
  /**
   * This is for 2in1 CustomNode focusing problem, we want to mark
   * custom node focusable, so that when using keyboard tab to switch
   * focus between element, we want CustomNode to be focusable.
   */
  ArkUI_NumberValue focusValue[] = {{.i32 = 1}};
  ArkUI_AttributeItem focusItem = {.value = focusValue, .size = 1};
  maybeThrow(NativeNodeApi::getInstance()->setAttribute(
      m_nodeHandle, NODE_FOCUSABLE, &focusItem));
  /**
   * This is for 2in1 CustomNode focusing problem, focusing would
   * raise the component and setting ZIndex as 2^31-1, which would
   * setting it at the top to display.
   * Setting z-index ahead would prevent focusing drawing to
   * set the z-index again.
   */
  ArkUI_NumberValue zIndexValue[] = {{.i32 = 0}};
  ArkUI_AttributeItem zIndexItem = {.value = zIndexValue, .size = 1};
  maybeThrow(NativeNodeApi::getInstance()->setAttribute(
      m_nodeHandle, NODE_Z_INDEX, &zIndexItem));
}

void CustomNode::insertChild(ArkUINode& child, std::size_t index) {
  maybeThrow(NativeNodeApi::getInstance()->insertChildAt(
      m_nodeHandle, child.getArkUINodeHandle(), static_cast<int32_t>(index)));
}
void CustomNode::addChild(ArkUINode& child) {
  maybeThrow(NativeNodeApi::getInstance()->addChild(
      m_nodeHandle, child.getArkUINodeHandle()));
}
void CustomNode::removeChild(ArkUINode& child) {
  maybeThrow(NativeNodeApi::getInstance()->removeChild(
      m_nodeHandle, child.getArkUINodeHandle()));
}

void CustomNode::setCustomNodeDelegate(CustomNodeDelegate* customNodeDelegate) {
  m_customNodeDelegate = customNodeDelegate;
}

void CustomNode::onNodeEvent(
    ArkUI_NodeEventType eventType,
    EventArgs& eventArgs) {
  ArkUINode::onNodeEvent(eventType, eventArgs);
  if (eventType == ArkUI_NodeEventType::NODE_ON_CLICK &&
      eventArgs[3].i32 != UI_INPUT_EVENT_SOURCE_TYPE_TOUCH_SCREEN &&
      eventArgs[3].i32 != UI_INPUT_EVENT_SOURCE_TYPE_MOUSE) {
    onClick();
  }
  if (eventType == ArkUI_NodeEventType::NODE_ON_HOVER) {
    if (m_customNodeDelegate != nullptr) {
      if (eventArgs[0].i32 != 0) {
        m_customNodeDelegate->onHoverIn();
      } else {
        m_customNodeDelegate->onHoverOut();
      }
    }
  }
  if (eventType == ArkUI_NodeEventType::NODE_EVENT_ON_AREA_CHANGE) {
    if (m_customNodeDelegate != nullptr) {
      ArkUIArea newArea;
      newArea.width = eventArgs[6].f32;
      newArea.height = eventArgs[7].f32;
      newArea.position = {eventArgs[8].f32, eventArgs[9].f32};
      newArea.globalPosition = {eventArgs[10].f32, eventArgs[11].f32};
      m_customNodeDelegate->onAreaChange(newArea);
    }
  }
}

void CustomNode::onClick() {
  if (m_customNodeDelegate != nullptr) {
    m_customNodeDelegate->onClick();
  }
}

void CustomNode::onMeasure() {
  int32_t width = getMeasuredWidth();
  int32_t height = getMeasuredHeight();
  maybeThrow(NativeNodeApi::getInstance()->setMeasuredSize(
      m_nodeHandle, width, height));
}
void CustomNode::onMeasure(ArkUI_NodeCustomEventType eventType) {}

void CustomNode::onLayout() {}

CustomNode::~CustomNode() {
  unregisterNodeEvent(NODE_ON_CLICK);
  unregisterNodeEvent(NODE_ON_HOVER);
  unregisterNodeEvent(NODE_EVENT_ON_AREA_CHANGE);
  NativeNodeApi::getInstance()->unregisterNodeCustomEvent(
      m_nodeHandle, ARKUI_NODE_CUSTOM_EVENT_ON_MEASURE);
  NativeNodeApi::getInstance()->unregisterNodeCustomEvent(
      m_nodeHandle, ARKUI_NODE_CUSTOM_EVENT_ON_LAYOUT);
  NativeNodeApi::getInstance()->removeNodeCustomEventReceiver(
      m_nodeHandle, receiveCustomEvent);
  NativeNodeApi::getInstance()->removeAllChildren(
      m_nodeHandle); // memory leaks if not called, can't be called in ArkUINode
                     // because ArkUI crashes
}

CustomNode& CustomNode::setAlign(int32_t align) {
  ArkUI_NumberValue value[] = {{.i32 = align}};
  ArkUI_AttributeItem item = {.value = value, .size = 1};
  maybeThrow(NativeNodeApi::getInstance()->setAttribute(
      m_nodeHandle, NODE_STACK_ALIGN_CONTENT, &item));
  return *this;
}

CustomNode& CustomNode::setLayoutRect(
    facebook::react::Point const& position,
    facebook::react::Size const& size,
    facebook::react::Float pointScaleFactor) {
  auto width = static_cast<int32_t>(size.width * pointScaleFactor + 0.5);
  auto height = static_cast<int32_t>(size.height * pointScaleFactor + 0.5);
  updateMeasuredSize(width, height);
  ArkUINode::setLayoutRect(position, size, pointScaleFactor);
  return *this;
}

CustomNode& CustomNode::setFocusable(bool focusable) {
  int32_t focusableValue = focusable;
  ArkUI_NumberValue preparedFocusable[] = {{.i32 = focusableValue}};
  ArkUI_AttributeItem focusItem = {
      preparedFocusable, sizeof(preparedFocusable) / sizeof(ArkUI_NumberValue)};
  maybeThrow(NativeNodeApi::getInstance()->setAttribute(
      m_nodeHandle, NODE_FOCUSABLE, &focusItem));
  return *this;
}

void CustomNode::updateMeasuredSize(int32_t width, int32_t height) {
  m_measuredWidth = width;
  m_measuredHeight = height;
}

int32_t CustomNode::getMeasuredWidth() {
  return m_measuredWidth;
}

int32_t CustomNode::getMeasuredHeight() {
  return m_measuredHeight;
}
} // namespace rnoh

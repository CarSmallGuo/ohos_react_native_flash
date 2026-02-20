/**
 * Copyright (c) 2024 Huawei Technologies Co., Ltd.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include "CustomNode.h"

#include <atomic>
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
      // When custom measure is enabled, delegate to onCustomMeasure
      // for self-implemented Flex layout. Otherwise use default behavior.
      if (node->m_customMeasureEnabled && node->m_customNodeDelegate) {
        node->m_customNodeDelegate->onCustomMeasure(event);
      } else {
        node->onMeasure();  // Default: setMeasuredSize with cached values
      }
      node->onMeasure(type);  // Deprecated overload, kept for compatibility
      break;
    case ARKUI_NODE_CUSTOM_EVENT_ON_LAYOUT:
      if (node->m_customMeasureEnabled && node->m_customNodeDelegate) {
        node->m_customNodeDelegate->onCustomLayout(event);
      } else {
        node->onLayout();  // Default: no-op
      }
      break;
    default:
      break;
  }
}

// Static counter for CustomNode instances
static std::atomic<int> s_customNodeCounter{0};

CustomNode::CustomNode(const ArkUINode::Context::Shared& context)
    : ArkUINode(context, ArkUI_NodeType::ARKUI_NODE_CUSTOM),
      m_customNodeDelegate(nullptr),
      m_customMeasureEnabled(false),  // Default to false: let ArkUI handle layout
      m_measureEventsRegistered(false) {
  int nodeIndex = s_customNodeCounter.fetch_add(1);

  // Get Inspector UniqueId (requires API 20+)
  // Try to call the function directly - if not available at link time,
  // the build will fail and you'll know to upgrade SDK
  int32_t uniqueId = -1;
  int32_t result = OH_ArkUI_NodeUtils_GetNodeUniqueId(m_nodeHandle, &uniqueId);
  if (result != 0) {
    DLOG(WARNING) << "[CustomNode] Failed to get UniqueId, error=" << result;
  }

  DLOG(INFO) << "[CustomNode] Constructor called, index=" << nodeIndex
            << ", handle=" << reinterpret_cast<uintptr_t>(m_nodeHandle)
            << ", uniqueId(Inspector)=" << uniqueId
            << ", this=" << reinterpret_cast<uintptr_t>(this);

#ifdef ALL_CONTAINERS_CLICKABLE
  registerNodeEvent(NODE_ON_CLICK);
#endif
  registerNodeEvent(NODE_ON_HOVER);
  maybeThrow(NativeNodeApi::getInstance()->addNodeCustomEventReceiver(
      m_nodeHandle, receiveCustomEvent));

  // Do NOT register measure/layout events by default
  // Let ArkUI handle layout internally for better coordination
  // registerMeasureEvents();

  /**
   * This is for 2in1 CustomNode focusing problem, focusing would
   * raise the component and setting ZIndex as 2^31-1, which would
   * setting it at the top to display.
   * Setting z-index ahead would prevent focusing drawing to
   * set the z-index again.
   */
  ArkUI_NumberValue zIndexValue[] = {{.i32 = 0}};
  ArkUI_AttributeItem zIndexItem = {.value = zIndexValue, .size = 1};
  m_nodeApi->setAttribute(m_nodeHandle, NODE_Z_INDEX, &zIndexItem);
}

void CustomNode::insertChild(ArkUINode& child, std::size_t index) {
  m_nodeApi->insertChildAt(
      m_nodeHandle, child.getArkUINodeHandle(), static_cast<int32_t>(index));
}

void CustomNode::addChild(ArkUINode& child) {
  m_nodeApi->addChild(m_nodeHandle, child.getArkUINodeHandle());
}

void CustomNode::removeChild(ArkUINode& child) {
  if (child.isFocused()) {
    child.setFocusStatus(0);
  }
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
}

void CustomNode::onClick() {
  if (m_customNodeDelegate != nullptr) {
    m_customNodeDelegate->onClick();
  }
}

void CustomNode::onMeasure() {
  int32_t width = getMeasuredWidth();
  int32_t height = getMeasuredHeight();
  m_nodeApi->setMeasuredSize(m_nodeHandle, width, height);
}
void CustomNode::onMeasure(ArkUI_NodeCustomEventType eventType) {}

void CustomNode::onLayout() {}

CustomNode::~CustomNode() {
  unregisterNodeEvent(NODE_ON_CLICK);
  unregisterNodeEvent(NODE_ON_HOVER);
  // Only unregister measure events if they were registered
  if (m_measureEventsRegistered) {
    NativeNodeApi::getInstance()->unregisterNodeCustomEvent(
        m_nodeHandle, ARKUI_NODE_CUSTOM_EVENT_ON_MEASURE);
    NativeNodeApi::getInstance()->unregisterNodeCustomEvent(
        m_nodeHandle, ARKUI_NODE_CUSTOM_EVENT_ON_LAYOUT);
  }
  NativeNodeApi::getInstance()->removeNodeCustomEventReceiver(
      m_nodeHandle, receiveCustomEvent);
  NativeNodeApi::getInstance()->removeAllChildren(
      m_nodeHandle); // memory leaks if not called, can't be called in ArkUINode
                     // because ArkUI crashes
}

CustomNode& CustomNode::setAlign(int32_t align) {
  ArkUI_NumberValue value[] = {{.i32 = align}};
  ArkUI_AttributeItem item = {.value = value, .size = 1};
  m_nodeApi->setAttribute(m_nodeHandle, NODE_STACK_ALIGN_CONTENT, &item);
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

void CustomNode::setCustomMeasureEnabled(bool enable) {
  if (m_customMeasureEnabled == enable) {
    return;
  }

  m_customMeasureEnabled = enable;
  DLOG(INFO) << "[CustomNode] setCustomMeasureEnabled: " << (enable ? "true" : "false")
            << ", handle=" << reinterpret_cast<uintptr_t>(m_nodeHandle);

  if (enable) {
    // Enable custom measure: register measure events
    registerMeasureEvents();
  } else {
    // Disable custom measure: unregister measure events, let ArkUI calculate
    unregisterMeasureEvents();
  }
}

bool CustomNode::isCustomMeasureEnabled() const {
  return m_customMeasureEnabled;
}

void CustomNode::registerMeasureEvents() {
  if (m_measureEventsRegistered) {
    return;
  }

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

  m_measureEventsRegistered = true;
  DLOG(INFO) << "[CustomNode] Measure events registered";
}

void CustomNode::unregisterMeasureEvents() {
  if (!m_measureEventsRegistered) {
    return;
  }

  NativeNodeApi::getInstance()->unregisterNodeCustomEvent(
      m_nodeHandle, ARKUI_NODE_CUSTOM_EVENT_ON_MEASURE);
  NativeNodeApi::getInstance()->unregisterNodeCustomEvent(
      m_nodeHandle, ARKUI_NODE_CUSTOM_EVENT_ON_LAYOUT);

  m_measureEventsRegistered = false;
  DLOG(INFO) << "[CustomNode] Measure events unregistered, ArkUI will calculate size";
}

} // namespace rnoh

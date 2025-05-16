/**
 * Copyright (c) 2024 Huawei Technologies Co., Ltd.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

/**
 * Used only in C-API based Architecture.
 */
#pragma once
#include <arkui/native_node.h>
#include <arkui/native_type.h>
#include <folly/dynamic.h>
#include <react/renderer/components/rncore/Props.h>
#include <react/renderer/components/view/AccessibilityPrimitives.h>
#include <react/renderer/core/ReactPrimitives.h>
#include <react/renderer/graphics/Color.h>
#include <react/renderer/graphics/Float.h>
#include <react/renderer/graphics/Rect.h>
#include <react/renderer/graphics/Transform.h>
#include <initializer_list>
#include <stdexcept>
#include "glog/logging.h"
#include "react/renderer/components/view/primitives.h"

namespace rnoh {

class ArkUINode;

/**
 * @api
 */
class ArkUINodeDelegate {
 public:
  virtual ~ArkUINodeDelegate() = default;
  virtual void onArkUINodeDestroy(ArkUINode* /*node*/){};
  virtual void onArkUINodeAccessibilityAction(
      ArkUINode* /*node*/,
      const std::string& /*actionName*/){};
  virtual void onArkUINodeTouchIntercept(const ArkUI_UIInputEvent* event){};
};

/**
 * @api
 *
 * rnoh::ArkUINode is the adaption layer between rnoh::ComponentInstance and
 * the ArkUI_Node that ArkUI system component provides. This class exposes
 * basic settings an ArkUI_Node supports, eg. setting orientation, alignment,
 * opacity etc.
 */
class ArkUINode {
  ArkUINodeDelegate* m_arkUINodeDelegate = nullptr;

 protected:
  ArkUINode(const ArkUINode& other) = delete;
  ArkUINode& operator=(const ArkUINode& other) = delete;

  ArkUINode& operator=(ArkUINode&& other) = delete;
  ArkUINode(ArkUINode&& other) = delete;

  using EventArgs = ArkUI_NumberValue[MAX_COMPONENT_EVENT_ARG_NUM];

 public:
  enum {
    UI_INPUT_EVENT_SOURCE_TYPE_UNKNOWN = 0,
    UI_INPUT_EVENT_SOURCE_TYPE_MOUSE = 1,
    UI_INPUT_EVENT_SOURCE_TYPE_TOUCH_SCREEN = 2,
    UI_INPUT_EVENT_SOURCE_TYPE_KEY = 4
  };
  using Alignment = ArkUI_Alignment;

  /**
   * @brief Gets a pointer to the underlying ArkUI_Node that this
   * rnoh::ArkUINode holds.
   *
   * @return ArkUI_NodeHandle
   */
  ArkUI_NodeHandle getArkUINodeHandle();
  ArkUINode(ArkUI_NodeHandle nodeHandle);

  void setArkUINodeDelegate(ArkUINodeDelegate* arkUiNodeDelegate);

  /**
   * @brief Marks this ArkUINode dirty so it would go thru Layout, Measure and
   * Render during the next ArkUi vsync
   */
  void markDirty();

  /**
   * @brief Sets the role an ArkUINode takes in accessibility mode, like button,
   * searchbox etc. See keys in NODE_TYPE_BY_ROLE_NAME for supported role names
   *
   * @param The accessibility role an ArkUINode should take
   * @return ArkUINode&
   */
  virtual ArkUINode& setAccessibilityRole(std::string const& role);

  /**
   * @brief Sets the role an ArkUINode takes in accessibility mode
   *
   * @param The accessibility role an ArkUINode should take
   * @return ArkUINode&
   */
  virtual ArkUINode& setAccessibilityRole(facebook::react::Role role);

  /**
   * @brief Set the AkrUINode's upperleft corner position relative to the parent
   * node
   *
   * @param position This node's upperleft corner position relative to it's
   * parent node
   * @return ArkUINode&
   */
  virtual ArkUINode& setPosition(facebook::react::Point const& position);

  /**
   * @brief Sets the width and height of this ArkUINode
   *
   * @param size width and height
   * @return ArkUINode&
   */
  virtual ArkUINode& setSize(facebook::react::Size const& size);

  /**
   * @deprecated Do not use it. This is a method specific to CustomNode and
   * CustomNode already has an equivalent method called updateMeasuredSize.
   * Deprecated when preparing RNOH 0.77 for release.
   */
  void saveSize(int32_t width, int32_t height);

  /**
   * @deprecated Do not use it. This is a method specific to CustomNode and
   * CustomNode already has an equivalent method called getMeasuredWidth.
   * This method shouldn't be public. Deprecated when preparing RNOH 0.77 for
   * release.
   */
  int32_t getSavedWidth();

  /**
   * @deprecated Do not use it. This is a method specific to CustomNode and
   * CustomNode already has an equivalent method called getMeasuredHeight.
   * This method shouldn't be public. Deprecated when preparing RNOH 0.77 for
   * release.
   */
  int32_t getSavedHeight();

  /**
   * @brief Set the layout rectangle of a an ArkUINode
   *
   * @param position relative to the outer border of its parent
   * @param size includes border, padding and content
   * @param pointScaleFactor Pixel density. Number of device pixels per
   * density-independent pixel
   * @return ArkUINode&
   */
  virtual ArkUINode& setLayoutRect(
      facebook::react::Point const& position,
      facebook::react::Size const& size,
      facebook::react::Float pointScaleFactor);

  /**
   * @brief Set the layout rectangle of a an ArkUINode
   *
   * @param layoutMetrics
   * @return ArkUINode&
   */
  virtual ArkUINode& setLayoutRect(
      facebook::react::LayoutMetrics const& layoutMetrics);

  /**
   * @deprecated This is internal method. Do not use it, it will be removed in
   * the future (latestRNOHVersion: 0.75.2)
   */
  virtual ArkUINode& setHitTestMode(ArkUI_HitTestMode hitTestMode);

  /**
   * @deprecated The matching of pointerEvents and hitTestBehavior has been
   * moved to CppComponentInstance::onArkUINodeTouchIntercept
   * (latestRNOHVersion: 0.75.2)
   */
  virtual ArkUINode& setHitTestMode(
      facebook::react::PointerEventsMode const& pointerEvents);

  /**
   * @brief Set the height of this node. The unit is vp
   *
   * @param height in vp
   * @return * ArkUINode&
   */
  virtual ArkUINode& setHeight(float height);

  /**
   * @brief Set the width of this node. The unit is vp
   *
   * @param width in vp
   * @return * ArkUINode&
   */
  virtual ArkUINode& setWidth(float width);

  /**
   * @brief Set the width of four borders of this node
   *
   * @param borderWidths
   * @return ArkUINode&
   */
  virtual ArkUINode& setBorderWidth(
      facebook::react::BorderWidths const& borderWidths);

  /**
   * @brief Set the color of four borders of this node
   *
   * @param borderColors
   * @return ArkUINode&
   */
  virtual ArkUINode& setBorderColor(
      facebook::react::BorderColors const& borderColors);

  /**
   * @brief Set the radius of four corners of this node
   *
   * @param borderRadius
   * @return * ArkUINode&
   */
  virtual ArkUINode& setBorderRadius(
      facebook::react::BorderRadii const& borderRadius);

  /**
   * @brief Set the style of four borders of this node
   *
   * @param borderStyles
   * @return * ArkUINode&
   */
  virtual ArkUINode& setBorderStyle(
      facebook::react::BorderStyles const& borderStyles);

  /**
   * @brief Set the background color of this node
   *
   * @param color
   * @return ArkUINode&
   */
  virtual ArkUINode& setBackgroundColor(
      facebook::react::SharedColor const& color);

  /**
   * @brief Set the background color of this node
   *
   * @param color The value is in 0xARGB format. For example, 0xFFFF0000
   * indicates red
   * @return * ArkUINode&
   */
  virtual ArkUINode& setBackgroundColor(uint32_t color);

  /**
   * @brief Set the transform of this node. Unit is vp
   *
   * @param transform
   * @param pointScaleFactor
   * @return ArkUINode&
   */
  virtual ArkUINode& setTransform(
      facebook::react::Transform const& transform,
      facebook::react::Float pointScaleFactor);
  virtual ArkUINode& setTranslate(float x, float y, float z = 0.0f);
  virtual ArkUINode& setShadow(
      facebook::react::SharedColor const& shadowColor,
      facebook::react::Size const& shadowOffset,
      float const shadowOpacity,
      float const shadowRadius,
      facebook::react::Float pointScaleFactor);
  virtual ArkUINode& setAccessibilityActions(
      const std::vector<facebook::react::AccessibilityAction>& rnActions);
  virtual ArkUINode& setAccessibilityDescription(
      std::string const& accessibilityDescription);
  /**
   * @deprecated: Use setAccessibilityState(const
   * std::optional<facebook::react::AccessibilityState>& state) instead.
   * (latestRNOHVersion 0.72.40)
   */
  virtual ArkUINode& setAccessibilityState(
      const facebook::react::AccessibilityState& state);

  virtual ArkUINode& setAccessibilityState(
      const std::optional<facebook::react::AccessibilityState>& state);

  /**
   * @deprecated Use setAccessibilityMode instead (latestRNOHVersion: 0.75.1)
   */
  virtual ArkUINode& setAccessibilityLevel(
      facebook::react::ImportantForAccessibility importance);
  virtual ArkUINode& setAccessibilityMode(
      facebook::react::ImportantForAccessibility importance);
  virtual ArkUINode& setAccessibilityMode(ArkUI_AccessibilityMode mode);

  /**
   * @brief nodes that doesn't contain any text would be skipped by the screen
   * reader. In this case the accessibility text would be read, helping
   * inform the user what's being selected on the screen. For node that
   * contains text, this property takes precedence.
   *
   * @param accessibilityLabel The text that would be read when this node is
   * selected under accessibility mode.
   * @return ArkUINode&
   */
  virtual ArkUINode& setAccessibilityText(
      std::string const& accessibilityLabel);

  /**
   * @brief clear the accessibility text of this node
   *
   * @return * ArkUINode&
   */
  virtual ArkUINode& resetAccessibilityText();

  virtual ArkUINode& setAccessibilityGroup(bool accessible);
  virtual ArkUINode& setId(std::string const& id);
  virtual std::string getId() const;

  /**
   * @brief Set the opacity of a node, 0 means fully transparent, 1 means fully
   * opaque
   *
   * @param opacity
   * @return ArkUINode&
   */
  virtual ArkUINode& setOpacity(facebook::react::Float opacity);

  /**
   * @brief Whether the node should be clipped based on parent componenet bounds
   *
   * @param clip
   * @return ArkUINode&
   */
  virtual ArkUINode& setClip(bool clip);

  /**
   * @brief Sets the alignment mode of this node. See ArkUI_Alignment for all
   * supported alignment modes
   *
   * @param alignment
   * @return ArkUINode&
   */
  virtual ArkUINode& setAlignment(Alignment alignment);
  virtual ArkUINode& setTranslateTransition(
      float translateX,
      float translateY,
      int32_t animationDurationMillis);
  virtual ArkUINode& resetTranslateTransition();
  virtual ArkUINode& setOpacityTransition(int32_t animationDurationMillis);
  virtual ArkUINode& resetOpacityTransition();
  virtual ArkUINode& setOffset(float x, float y);

  /**
   * @brief Sets if the node can be interacted with by the user
   *
   * @param enabled
   * @return ArkUINode&
   */
  virtual ArkUINode& setEnabled(bool enabled);
  virtual ArkUINode& setFocusStatus(int32_t focus);
  virtual ArkUINode&
  setMargin(float left, float top, float right, float bottom);
  virtual ArkUINode&
  setPadding(float left, float top, float right, float bottom);

  /**
   * @brief Sets if the node should be visible or if the node should be skipped
   * in the layout process
   *
   * @param visibility
   * @return ArkUINode&
   */
  virtual ArkUINode& setVisibility(ArkUI_Visibility visibility);

  /**
   * @brief Set the stacking order of a node, larger zIndex puts the node to the
   * front
   *
   * @param index largest is at the front
   * @return ArkUINode&
   */
  virtual ArkUINode& setZIndex(float index);
  virtual ArkUINode& setRenderGroup(bool renderOffscreen);

  /**
   * @brief Sets if the node should use left to right, right to left or use the
   * default direction on the main axis
   *
   * @param direction ArkUI_Direction
   * @return ArkUINode&
   */
  virtual ArkUINode& setDirection(ArkUI_Direction direction);

  virtual ArkUI_IntOffset getLayoutPosition();

  /**
   * @brief Method for processing node events with ArkUI_NodeComponentEvent
   * type
   *
   * @param eventType Type of the event, all events that are marked
   * ArkUI_NodeComponentEvent in ArkUI_NodeEventType will be processed by this
   * method
   * @param eventArgs
   */
  virtual void onNodeEvent(ArkUI_NodeEventType eventType, EventArgs& eventArgs);

  /**
   * @brief Method for processing node events with ArkUI_StringAsyncEvent type
   *
   * @param eventType Type of the event, all events that are marked
   * ArkUI_StringAsyncEvent in ArkUI_NodeEventType will be processed by this
   * method
   * @param eventString
   */
  virtual void onNodeEvent(
      ArkUI_NodeEventType eventType,
      std::string_view eventString);

  /**
   * @brief Sends touch event conditionally to the underlying ArkUI_Node based
   * on whether this node or it's subtree can handle touch event
   *
   * @param event
   */
  virtual void onTouchIntercept(const ArkUI_UIInputEvent* event);

  virtual ~ArkUINode() noexcept;

 protected:
  void maybeThrow(int32_t status) const {
    // TODO: map status to error message, maybe add a new error type
    static const auto ARKUI_ERROR_CODE_NOT_SUPPORTED_FOR_ARKTS_NODE = 106103;
    if (status == ARKUI_ERROR_CODE_NOT_SUPPORTED_FOR_ARKTS_NODE) {
      // This is a quick fix for a problem that has arisen after updating the
      // ROM and SDK.
      LOG(WARNING) << "Couldn't set a property on ArkTS node";
      return;
    }
    if (status != 0) {
      auto message = std::string("ArkUINode operation failed with status: ") +
          std::to_string(status);
      LOG(ERROR) << message;
      throw std::runtime_error(std::move(message));
    }
  }

  void registerNodeEvent(ArkUI_NodeEventType eventType);
  void unregisterNodeEvent(ArkUI_NodeEventType eventType);

  const ArkUI_AttributeItem& getAttribute(
      ArkUI_NodeAttributeType attribute) const;

  void setAttribute(
      ArkUI_NodeAttributeType attribute,
      ArkUI_AttributeItem const& item);

  void setAttribute(
      ArkUI_NodeAttributeType attribute,
      std::initializer_list<ArkUI_NumberValue> values);

  template <size_t N>
  void setAttribute(
      ArkUI_NodeAttributeType attribute,
      std::array<ArkUI_NumberValue, N> const& values) {
    ArkUI_AttributeItem item{.value = values.data(), .size = N};
    setAttribute(attribute, item);
  }

  ArkUI_NodeHandle m_nodeHandle;

 private:
  int32_t m_measuredWidth = 0;
  int32_t m_measuredHeight = 0;
};
} // namespace rnoh

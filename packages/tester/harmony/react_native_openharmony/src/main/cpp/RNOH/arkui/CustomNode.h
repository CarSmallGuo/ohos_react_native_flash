/**
 * Copyright (c) 2024 Huawei Technologies Co., Ltd.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#pragma once

#include "ArkUINode.h"

namespace rnoh {
/**
 * @actor RNOH_LIBRARY
 *
 * @brief Used to react on CustomNode events. Usually implemented by concrete
 * ComponentInstance classes and activated by calling
 * CustomNode::setCustomNodeDelegate method.
 */
class CustomNodeDelegate {
 public:
  virtual ~CustomNodeDelegate() = default;

  /**
   * @brief Triggered when a node is clicked.
   */
  virtual void onClick(){};

  /**
   * @brief Triggered when the mouse or gesture enters the node area.
   */
  virtual void onHoverIn(){};

  /**
   * @brief Triggered when the mouse or gesture leaves the node area
   */
  virtual void onHoverOut(){};

  /**
   * @brief Called when ArkUI triggers ARKUI_NODE_CUSTOM_EVENT_ON_MEASURE
   *        and custom measure is enabled.
   *
   * Override this to implement custom Flex layout measurement.
   * The event provides layout constraints via
   * OH_ArkUI_NodeCustomEvent_GetLayoutConstraintInMeasure.
   *
   * @param event The ArkUI custom node event.
   */
  virtual void onCustomMeasure(ArkUI_NodeCustomEvent* event) {
    (void)event;
  }

  /**
   * @brief Called when ArkUI triggers ARKUI_NODE_CUSTOM_EVENT_ON_LAYOUT
   *        and custom measure is enabled.
   *
   * Override this to implement custom child placement.
   *
   * @param event The ArkUI custom node event.
   */
  virtual void onCustomLayout(ArkUI_NodeCustomEvent* event) {
    (void)event;
  }
};

/**
 * @actor RNOH_LIBRARY
 *
 * @brief Custom ArkUI node component class, used to create components that
 * support layout measurement, custom event response, and child node management.
 * As a library developer, Containers with non root node use CustomNode, while
 * root node use StackNode.
 */
class CustomNode : public ArkUINode {
 protected:
  CustomNodeDelegate* m_customNodeDelegate;

  /**
   * @brief Default onMeasure: uses cached measured size.
   * When m_customMeasureEnabled is true, delegate->onCustomMeasure is called
   * instead of this method.
   */
  void onMeasure();

  /**
   * @brief Default onLayout: no-op.
   * When m_customMeasureEnabled is true, delegate->onCustomLayout is called
   * instead of this method.
   */
  void onLayout();

  /**
   * @brief Get the measured width of the current component (unit: vp)
   *
   * @return int32_t
   */
  int32_t getMeasuredWidth();

  /**
   * @brief Get the measured height of the current component (unit: vp)
   *
   * @return int32_t
   */
  int32_t getMeasuredHeight();

 public:
  explicit CustomNode(const ArkUINode::Context::Shared& context = nullptr);

  ~CustomNode() override;

  CustomNode(const CustomNode& other) = delete;
  CustomNode& operator=(const CustomNode& other) = delete;

  CustomNode(CustomNode&& other) = delete;
  CustomNode& operator=(CustomNode&& other) = delete;

  /**
   * @brief Insert a child node at the specified location.
   *
   * @param child
   * @param index Insert position index
   */
  void insertChild(ArkUINode& child, std::size_t index);

  /**
   * @brief Add child nodes.
   *
   * @param child
   */
  void addChild(ArkUINode& child);

  /**
   * @brief Remove the specified child node.
   *
   * @param child
   */
  void removeChild(ArkUINode& child);

  /**
   * @brief ArkUI event callback distribution interface, supports click and
   * hover events, and triggers onClick/onHoverIn/onHoverOut internally
   * through delegate.
   *
   * @param eventType Event type
   * @param eventArgs Event arguments
   */
  void onNodeEvent(ArkUI_NodeEventType eventType, EventArgs& eventArgs)
      override;

  /**
   * @brief Call when actively triggering a click event.
   */
  void onClick();

  /**
   * @brief Set the Custom Node Delegate object.
   *
   * @param customNodeDelegate
   */
  void setCustomNodeDelegate(CustomNodeDelegate* customNodeDelegate);

  /**
   * @brief Set the alignment method of sub components within the container,
   * which controls the orientation and alignment behavior of sub components
   * in the container by setting the ArkUI property NODE_STACK_ALIGN_CONTENT.
   *
   * @param align For specific alignment methods, please refer to the
   * official documentation
   * @return CustomNode&
   */
  CustomNode& setAlign(int32_t align);

  /**
   * @brief Set whether the component can be focused.
   *
   * @param focusable The parameter type is 1 or 0.
   * @return CustomNode&
   */
  CustomNode& setFocusable(bool focusable);

  /**
   * @brief Sets the layout rectangle properties.
   * @param position Position relative to parent.
   * @param size Size including border and padding.
   * @param pointScaleFactor Device pixel density scale factor.
   * @return Reference to this node for method chaining.
   */
  CustomNode& setLayoutRect(
      facebook::react::Point const& position,
      facebook::react::Size const& size,
      facebook::react::Float pointScaleFactor) override;

  /**
   * @brief Manually update measurement dimensions Usually called by layout
   * or measurement processes, it is not recommended to frequently call
   * externally.
   *
   * @param width Unit: VP
   * @param height Unit: VP
   */
  void updateMeasuredSize(int32_t width, int32_t height);

  /**
   * @Deprecated: Use onMeasure(). Deprecated when preparing 0.77 branch for
   * release.
   *
   * @param eventType ARKUI_NODE_CUSTOM_EVENT_ON_MEASURE
   */
  void onMeasure(ArkUI_NodeCustomEventType eventType);

  /**
   * @brief Enable custom measure/layout event handling.
   *
   * When enabled, the CustomNode will register for ARKUI_NODE_CUSTOM_EVENT_ON_MEASURE
   * and ARKUI_NODE_CUSTOM_EVENT_ON_LAYOUT events, and use the explicitly set
   * measured size. When disabled, ArkUI will calculate the size internally.
   *
   * @param enable true to enable custom measure/layout, false to let ArkUI handle it
   */
  void setCustomMeasureEnabled(bool enable);

  /**
   * @brief Check if custom measure/layout is enabled.
   * @return true if custom measure/layout is enabled
   */
  bool isCustomMeasureEnabled() const;

 private:
  static void receiveCustomEvent(ArkUI_NodeCustomEvent* event);

  void registerMeasureEvents();
  void unregisterMeasureEvents();

  int32_t m_measuredWidth = 0;
  int32_t m_measuredHeight = 0;
  bool m_customMeasureEnabled = false;  // Default to false: let ArkUI handle layout
  bool m_measureEventsRegistered = false;
};

} // namespace rnoh
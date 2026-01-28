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
 * @brief Delegate interface for handling FlexNode events.
 */
class FlexNodeDelegate {
 public:
  virtual ~FlexNodeDelegate() = default;

  /**
   * @brief Triggered when a node is clicked.
   */
  virtual void onClick(){};

  /**
   * @brief Triggered when the mouse or gesture enters the node area.
   */
  virtual void onHoverIn(){};

  /**
   * @brief Triggered when the mouse or gesture leaves the node area.
   */
  virtual void onHoverOut(){};
};

/**
 * @actor RNOH_LIBRARY
 *
 * @brief Flex container node that supports flexDirection, flexWrap, etc.
 *
 * Unlike CustomNode (which behaves like Stack), FlexNode uses ARKUI_NODE_FLEX
 * and properly supports all Flex layout properties including:
 * - flexDirection (row/column/row-reverse/column-reverse)
 * - flexWrap (wrap/wrap-reverse/nowrap)
 * - justifyContent (including space-between, space-around, space-evenly)
 * - alignItems
 * - alignContent
 *
 * Child flex item properties (flexGrow, flexShrink, flexBasis, alignSelf)
 * will also work correctly when the parent is a FlexNode.
 */
class FlexNode : public ArkUINode {
 protected:
  FlexNodeDelegate* m_flexNodeDelegate;

 public:
  explicit FlexNode(const ArkUINode::Context::Shared& context = nullptr);

  ~FlexNode() override;

  // Disable copy/move
  FlexNode(const FlexNode& other) = delete;
  FlexNode& operator=(const FlexNode& other) = delete;
  FlexNode(FlexNode&& other) = delete;
  FlexNode& operator=(FlexNode&& other) = delete;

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
   * hover events.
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
   * @brief Set the Flex Node Delegate object.
   *
   * @param delegate
   */
  void setFlexNodeDelegate(FlexNodeDelegate* delegate);

  /**
   * @brief Set whether the component can be focused.
   *
   * @param focusable The parameter type is 1 or 0.
   * @return FlexNode&
   */
  FlexNode& setFocusable(bool focusable);

  /**
   * @brief Override flex container properties to use NODE_FLEX_OPTION.
   *
   * Unlike the base class which sets NODE_COLUMN_* attributes (only works for
   * Column/Row), FlexNode uses NODE_FLEX_OPTION which works for ARKUI_NODE_FLEX.
   */
  ArkUINode& setJustifyContent(int32_t justifyContent) override;
  ArkUINode& setAlignItems(int32_t alignItems) override;
  ArkUINode& setFlexDirection(int32_t flexDirection) override;
  ArkUINode& setFlexWrap(int32_t flexWrap) override;

 private:
  /**
   * @brief Apply cached flex options to the node using NODE_FLEX_OPTION.
   */
  void applyFlexOptions();

  // Cache current flex options (ArkUI enum values, already converted)
  int32_t m_flexDirection = 1;  // ARKUI_FLEX_DIRECTION_COLUMN
  int32_t m_flexWrap = 0;       // ARKUI_FLEX_WRAP_NO_WRAP
  int32_t m_justifyContent = 1; // ARKUI_FLEX_ALIGNMENT_START
  int32_t m_alignItems = 4;     // ARKUI_ITEM_ALIGNMENT_STRETCH
};

} // namespace rnoh

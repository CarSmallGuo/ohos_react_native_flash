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
 * @api
 */
class StackNodeDelegate {
 public:
  /**
   * @brief Destroy the StackNodeDelegate object
   *
   */
  virtual ~StackNodeDelegate() = default;

  /**
   * @brief Virtual method for implementing the Click event
   *
   */
  virtual void onClick() {};

  /**
   * @brief Virtual method for implementing the HoverIn event
   *
   */
  virtual void onHoverIn() {};

  /**
   * @brief Virtual method for implementing the HoverOut event
   *
   */
  virtual void onHoverOut() {};
};

/**
 * @api
 */
class StackNode : public ArkUINode {
 protected:
  StackNodeDelegate* m_stackNodeDelegate;

 public:
  /**
   * @brief Construct a new StackNode object
   *
   */
  StackNode();

  /**
   * @brief Destroy the StackNode object
   *
   */
  ~StackNode() override;

  /**
   * @brief Mount the component under a parent node. 
   * The mounting position is specified by Index.
   *
   * @param child References to child nodes.
   * @param index Insertion position. If the insertion 
   * position is a negative number or does not exist, 
   * the default insertion position is at the end.
   */
  void insertChild(ArkUINode& child, std::size_t index);
  /**
   * @brief Mount the component under a parent node.
   *
   * @param child References to child nodes.
   */
  void addChild(ArkUINode& child);

  /**
   * @brief Removes a component from its parent node.
   *
   * @param child References to child nodes.
   */
  void removeChild(ArkUINode& child);

  /**
   * @brief
   *
   * @param eventType
   * @param eventArgs
   */
  void onNodeEvent(ArkUI_NodeEventType eventType, EventArgs& eventArgs)
      override;

  /**
   * @brief Click event implementation
   *
   * @return * void
   */
  void onClick();

  /**
   * @brief Set the Stack Node Delegate object, 
   * Implementing specific events through delagate.
   *
   * @param stackNodeDelegate Pointer to stackNodeDelegate.
   */
  void setStackNodeDelegate(StackNodeDelegate* stackNodeDelegate);

  /**
   * @brief Sets the alignment of all subcomponents in the container. 
   * When this property and the general property align are set at the 
   * same time, the property set later takes effect.
   *
   * @param align The alignment of all child components within the container.
   * @return StackNode& Returns a reference to the current object.
   */
  StackNode& setAlign(int32_t align);
};

} // namespace rnoh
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
 * A delegate interface for handling column node events, such as click events.
 * This interface can be implemented by other classes to handle column-specific
 * actions like responding to user interactions.
 */
class ColumnNodeDelegate {
 public:
  virtual ~ColumnNodeDelegate() = default;

  /**
   * @brief Called when the column node is clicked.
   * This method can be overridden by the implementing class to define custom
   * behavior when the column node is clicked.
   *
   * @note The default implementation does nothing.
   */
  virtual void onClick() {}
};

/**
 * @api
 * Represents a column node in the UI hierarchy, inheriting from ArkUINode.
 * This class can manage child nodes and respond to events like click actions.
 * The ColumnNode allows for dynamic interaction with a stack of child
 * components.
 */
class ColumnNode : public ArkUINode {
 protected:
  ColumnNodeDelegate*
      m_columnNodeDelegate; // Delegate for handling column-specific events
                            // (click, etc.).

 public:
  /**
   * @brief Constructor that initializes the column node.
   * This sets up the node and any necessary internal state for managing child
   * nodes.
   */
  ColumnNode();

  /**
   * @brief Destructor that cleans up resources when the column node is
   * destroyed. This ensures proper memory management and cleanup of child
   * nodes, if necessary.
   */
  ~ColumnNode() override;

  /**
   * @brief Retrieves the child node at the specified index.
   * This allows you to access a child node based on its position in the parent
   * node's hierarchy.
   *
   * @param index The index of the child node to retrieve.
   * @return ArkUI_NodeHandle A handle to the child node at the specified index.
   */
  ArkUI_NodeHandle getChildAt(std::size_t index);

  /**
   * @brief Inserts a child node at the specified index in the column.
   * The child node will be inserted at the provided index. If the index is out
   * of bounds, the node may be inserted at the default position (end of the
   * column).
   *
   * @param child The child node to insert.
   * @param index The position where the child node should be inserted.
   */
  void insertChild(ArkUINode& child, std::size_t index);

  /**
   * @brief Removes the specified child node from the column.
   * This removes the child node from the column's internal structure.
   *
   * @param child The child node to remove.
   */
  void removeChild(ArkUINode& child);

  /**
   * @brief Handles events related to the column node, such as clicks or other
   * UI events. This method processes different types of events and forwards
   * them to the appropriate handler.
   *
   * @param eventType The type of event that triggered the handler (e.g., click,
   * hover, etc.).
   * @param eventArgs Arguments related to the event (e.g., mouse position,
   * event data).
   */
  void onNodeEvent(ArkUI_NodeEventType eventType, EventArgs& eventArgs)
      override;

  /**
   * @brief Handles the click event for the column node.
   * This method will trigger the `onClick` method of the delegate, if one is
   * set. The delegate can implement custom behavior when the node is clicked.
   */
  void onClick();

  /**
   * @brief Sets the delegate to handle column node events such as click
   * actions. The delegate can be customized to implement specific behaviors
   * when the column node is interacted with by the user.
   *
   * @param columnNodeDelegate A pointer to the delegate that will handle
   * column-specific events.
   * @note This delegate is expected to implement the `onClick()` method.
   */
  void setColumnNodeDelegate(ColumnNodeDelegate* columnNodeDelegate);
};

} // namespace rnoh
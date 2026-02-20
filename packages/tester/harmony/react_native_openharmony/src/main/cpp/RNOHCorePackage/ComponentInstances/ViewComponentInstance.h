/**
 * Copyright (c) 2024 Huawei Technologies Co., Ltd.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#pragma once
#include <react/renderer/components/view/ViewShadowNode.h>
#include "RNOH/CppComponentInstance.h"
#include "RNOH/arkui/CustomNode.h"
#include "RNOH/arkui/FlexNode.h"
#include "RNOH/arkui/CustomFlexLayout.h"

namespace rnoh {

/**
 * @brief Unified delegate interface that supports both CustomNode and FlexNode.
 */
class ViewNodeDelegate : public CustomNodeDelegate, public FlexNodeDelegate {
 public:
  virtual ~ViewNodeDelegate() = default;
};

class ViewComponentInstance
    : public CppComponentInstance<facebook::react::ViewShadowNode>,
      public ViewNodeDelegate {
 private:
  facebook::react::Size m_contentSize;

  // Node type management: use either CustomNode or FlexNode
  bool m_useFlexNode = false;
  std::unique_ptr<CustomNode> m_customNode;
  std::unique_ptr<FlexNode> m_flexNode;

  std::unordered_map<facebook::react::Tag, bool> m_childrenClippedState;
  facebook::react::Point m_previousOffset;
  bool m_isJSResponder = false;
  bool m_nodeInitialized = false;

  // Self-implemented Flex layout context (used when m_customMeasureEnabled)
  FlexContainerContext m_flexCtx;

  bool isViewClipped(
      const ComponentInstance::Shared& child,
      facebook::react::Point currentOffset,
      facebook::react::Rect parentBoundingBox);
  void setIsJSResponder(bool isJSResponder) override;

  /**
   * @brief Determine if FlexNode should be used based on props.
   *
   * FlexNode is needed when any of the following conditions are met:
   * - flexWrap is not 'nowrap'
   * - flexDirection is not 'column'
   * - justifyContent is 'space-between', 'space-around', or 'space-evenly'
   *
   * CustomNode (Stack) can only handle simple stacking with 9-grid alignment.
   */
  static bool shouldUseFlexNode(const facebook::react::ViewProps& props);

  /**
   * @brief Initialize or switch the underlying node based on props.
   */
  void initializeNode(const facebook::react::ViewProps* props);

  /**
   * @brief Helper to get the current active node.
   */
  ArkUINode& getCurrentNode();

  /**
   * @brief Insert child into the current node.
   */
  void insertChildToCurrentNode(ArkUINode& child, std::size_t index);

  /**
   * @brief Remove child from the current node.
   */
  void removeChildFromCurrentNode(ArkUINode& child);

  /**
   * @brief Check if a child node requires FlexNode support.
   *
   * Checks the child's flex item properties (like alignSelf) to determine
   * if the parent container needs to be upgraded to FlexNode.
   *
   * @param child The child component instance
   * @return true if the child has properties that require FlexNode support
   */
  bool childNeedsFlexNode(const ComponentInstance::Shared& child);

  /**
   * @brief Dynamically upgrade from CustomNode to FlexNode.
   *
   * Upgrade process:
   * 1. Collect all current child nodes from CustomNode
   * 2. Remove all children from CustomNode
   * 3. Create new FlexNode
   * 4. Migrate children to FlexNode
   * 5. Release CustomNode
   * 6. Update state flags
   *
   * Note: This should be called in onChildInserted before actually inserting
   * the child.
   */
  void upgradeToFlexNode();

  /**
   * @brief Re-apply layout properties to the current ArkUI node.
   *
   * Called after upgradeToFlexNode to migrate layout properties
   * (size, percent, flex, margin, padding, etc.) from the destroyed
   * CustomNode to the new FlexNode.
   */
  void reapplyLayoutToCurrentNode();

 public:
  ViewComponentInstance(Context context);

  void onChildInserted(
      ComponentInstance::Shared const& childComponentInstance,
      std::size_t index) override;
  void onChildRemoved(
      ComponentInstance::Shared const& childComponentInstance) override;

  void onPropsChanged(SharedConcreteProps const& props) override;
  void onLayoutChanged(facebook::react::LayoutMetrics const& layoutMetrics) override;

  void updateClippedSubviews(bool childrenChange = false);
  void restoreClippedSubviews();

  void onFinalizeUpdates() override;

  void onClick() override;
  void onHoverIn() override;
  void onHoverOut() override;
  bool isJSResponder() const override;
  ArkUINode& getLocalRootArkUINode() override;

  /**
   * @brief Returns false when using FlexNode for relatively-positioned nodes.
   *
   * In FlexNode (ARKUI_NODE_FLEX), the Flex engine handles child positioning.
   * Calling setLayoutRect (NODE_LAYOUT_RECT) conflicts with the Flex engine,
   * causing all children to stack at (0,0). Only absolute-positioned nodes
   * need setLayoutRect for explicit positioning.
   */
  bool shouldApplyLayoutRect() const;

  // CustomNodeDelegate overrides for self-implemented Flex layout
  void onCustomMeasure(ArkUI_NodeCustomEvent* event) override;
  void onCustomLayout(ArkUI_NodeCustomEvent* event) override;

 private:
  /**
   * @brief Resolve the dp→px scale factor.
   *
   * Walks the parent chain to find a valid pointScaleFactor (>1.0)
   * since m_layoutMetrics.pointScaleFactor may still be the default 1.0
   * if onCustomMeasure fires before onLayoutChanged.
   */
  float resolveScaleFactor() const;
};
} // namespace rnoh

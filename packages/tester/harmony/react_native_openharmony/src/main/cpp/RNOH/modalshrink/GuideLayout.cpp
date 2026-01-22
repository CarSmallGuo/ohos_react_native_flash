/*
 * Copyright (c) 2026 Huawei Technologies Co., Ltd.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE-MIT file in the root directory of this source tree.
 */

#include "GuideLayout.h"
#include <react/renderer/core/ShadowNode.h>
#include <yoga/Yoga.h>
#include <yoga/node/Node.h>
#include <yoga/style/Style.h>
#include <cstring>

namespace facebook {
namespace react {

// Helper function to convert YGNodeRef to yoga::Node*
static inline yoga::Node* toYogaNode(YGNodeRef node) {
  return static_cast<yoga::Node*>(node);
}

bool GuideLayout::scanAndScaleModalSubtrees(YGNodeRef rootYogaNode) {
  if (!rootYogaNode || !enableModalContentShrink_) {
    return false;
  }

  bool foundModal = false;
  auto* yogaNode = toYogaNode(rootYogaNode);

  // Safety check: ensure context is valid
  void* context = yogaNode->getContext();
  if (!context) {
    // No context, recursively check child nodes
    size_t childCount = yogaNode->getChildCount();
    for (size_t i = 0; i < childCount; ++i) {
      YGNodeRef child = yogaNode->getChild(i);
      if (child && scanAndScaleModalSubtrees(child)) {
        foundModal = true;
      }
    }
    return foundModal;
  }

  auto* shadowNode = static_cast<ShadowNode*>(context);
  if (!shadowNode) {
    return false;
  }

  const char* componentName = shadowNode->getComponentName();
  if (!componentName) {
    return false;
  }

  if (std::strcmp(componentName, "ModalHostView") == 0) {
    // Get Modal's tag
    int32_t modalTag = shadowNode->getTag();

    // Check if this Modal has already been scaled
    if (scaledModalTags_.find(modalTag) != scaledModalTags_.end()) {
      return true; // Already processed, don't scale again
    }

    // Found Modal node, scale all its children
    // Use scaling function with percentage handling
    bool hasScaledPercent = false;
    size_t childCount = yogaNode->getChildCount();
    for (size_t i = 0; i < childCount; ++i) {
      YGNodeRef child = yogaNode->getChild(i);
      scaleYogaNodeStyleWithPercentHandling(child, hasScaledPercent);
      // Collect all node Tags in subtree for font scaling judgment
      collectModalSubtreeTags(child);
    }

    // Mark this Modal as already scaled
    scaledModalTags_.insert(modalTag);

    foundModal = true;
    // No need to continue recursion, Modal's subtree has been processed
    return true;
  }

  // Recursively scan child nodes
  size_t childCount = yogaNode->getChildCount();
  for (size_t i = 0; i < childCount; ++i) {
    YGNodeRef child = yogaNode->getChild(i);
    if (child && scanAndScaleModalSubtrees(child)) {
      foundModal = true;
    }
  }

  return foundModal;
}

void GuideLayout::scaleYogaNodeStyleWithPercentHandling(
    YGNodeRef yogaNode,
    bool& hasScaledPercent) {
  if (!yogaNode) {
    return;
  }

  auto* node = toYogaNode(yogaNode);
  auto& style = node->style();
  bool modified = false;

  // Scale width - supports percentage
  auto width = style.dimension(yoga::Dimension::Width);
  if (width.unit() == yoga::Unit::Point && width.value().isDefined() &&
      width.value().unwrap() > 0) {
    style.setDimension(
        yoga::Dimension::Width,
        yoga::Style::Length::points(width.value().unwrap() * scaleFactor_));
    modified = true;
  } else if (
      width.unit() == yoga::Unit::Percent && width.value().isDefined() &&
      width.value().unwrap() > 0 && !hasScaledPercent) {
    // Only scale the first node with percentage width encountered
    style.setDimension(
        yoga::Dimension::Width,
        yoga::Style::Length::percent(width.value().unwrap() * scaleFactor_));
    hasScaledPercent = true;
    modified = true;
  }

  // Scale height - supports percentage
  auto height = style.dimension(yoga::Dimension::Height);
  if (height.unit() == yoga::Unit::Point && height.value().isDefined() &&
      height.value().unwrap() > 0) {
    style.setDimension(
        yoga::Dimension::Height,
        yoga::Style::Length::points(height.value().unwrap() * scaleFactor_));
    modified = true;
  } else if (
      height.unit() == yoga::Unit::Percent && height.value().isDefined() &&
      height.value().unwrap() > 0 && !hasScaledPercent) {
    // Only scale the first node with percentage height encountered
    style.setDimension(
        yoga::Dimension::Height,
        yoga::Style::Length::percent(height.value().unwrap() * scaleFactor_));
    hasScaledPercent = true;
    modified = true;
  }

  // Scale minimum dimensions (only process absolute values)
  auto minWidth = style.minDimension(yoga::Dimension::Width);
  if (minWidth.unit() == yoga::Unit::Point && minWidth.value().isDefined() &&
      minWidth.value().unwrap() > 0) {
    style.setMinDimension(
        yoga::Dimension::Width,
        yoga::Style::Length::points(minWidth.value().unwrap() * scaleFactor_));
    modified = true;
  }

  auto minHeight = style.minDimension(yoga::Dimension::Height);
  if (minHeight.unit() == yoga::Unit::Point && minHeight.value().isDefined() &&
      minHeight.value().unwrap() > 0) {
    style.setMinDimension(
        yoga::Dimension::Height,
        yoga::Style::Length::points(minHeight.value().unwrap() * scaleFactor_));
    modified = true;
  }

  // Scale maximum dimensions (only process absolute values)
  auto maxWidth = style.maxDimension(yoga::Dimension::Width);
  if (maxWidth.unit() == yoga::Unit::Point && maxWidth.value().isDefined() &&
      maxWidth.value().unwrap() > 0) {
    style.setMaxDimension(
        yoga::Dimension::Width,
        yoga::Style::Length::points(maxWidth.value().unwrap() * scaleFactor_));
    modified = true;
  }

  auto maxHeight = style.maxDimension(yoga::Dimension::Height);
  if (maxHeight.unit() == yoga::Unit::Point && maxHeight.value().isDefined() &&
      maxHeight.value().unwrap() > 0) {
    style.setMaxDimension(
        yoga::Dimension::Height,
        yoga::Style::Length::points(maxHeight.value().unwrap() * scaleFactor_));
    modified = true;
  }

  // Scale margin (only process absolute values)
  for (int edge = static_cast<int>(yoga::Edge::Left);
       edge <= static_cast<int>(yoga::Edge::All);
       ++edge) {
    auto margin = style.margin(static_cast<yoga::Edge>(edge));
    if (margin.unit() == yoga::Unit::Point && margin.value().isDefined() &&
        margin.value().unwrap() > 0) {
      style.setMargin(
          static_cast<yoga::Edge>(edge),
          yoga::Style::Length::points(margin.value().unwrap() * scaleFactor_));
      modified = true;
    }
  }

  // Scale padding (only process absolute values)
  for (int edge = static_cast<int>(yoga::Edge::Left);
       edge <= static_cast<int>(yoga::Edge::All);
       ++edge) {
    auto padding = style.padding(static_cast<yoga::Edge>(edge));
    if (padding.unit() == yoga::Unit::Point && padding.value().isDefined() &&
        padding.value().unwrap() > 0) {
      style.setPadding(
          static_cast<yoga::Edge>(edge),
          yoga::Style::Length::points(padding.value().unwrap() * scaleFactor_));
      modified = true;
    }
  }

  // Scale position (only process absolute values)
  for (int edge = static_cast<int>(yoga::Edge::Left);
       edge <= static_cast<int>(yoga::Edge::All);
       ++edge) {
    auto position = style.position(static_cast<yoga::Edge>(edge));
    if (position.unit() == yoga::Unit::Point && position.value().isDefined() &&
        position.value().unwrap() != 0) {
      style.setPosition(
          static_cast<yoga::Edge>(edge),
          yoga::Style::Length::points(
              position.value().unwrap() * scaleFactor_));
      modified = true;
    }
  }

  // Scale gap (only process absolute values)
  for (int gutter = static_cast<int>(yoga::Gutter::Column);
       gutter <= static_cast<int>(yoga::Gutter::All);
       ++gutter) {
    auto gap = style.gap(static_cast<yoga::Gutter>(gutter));
    if (gap.unit() == yoga::Unit::Point && gap.value().isDefined() &&
        gap.value().unwrap() > 0) {
      style.setGap(
          static_cast<yoga::Gutter>(gutter),
          yoga::Style::Length::points(gap.value().unwrap() * scaleFactor_));
      modified = true;
    }
  }

  // Scale flexBasis (only process absolute values)
  auto flexBasis = style.flexBasis();
  if (flexBasis.unit() == yoga::Unit::Point && flexBasis.value().isDefined() &&
      flexBasis.value().unwrap() > 0) {
    style.setFlexBasis(
        yoga::Style::Length::points(flexBasis.value().unwrap() * scaleFactor_));
    modified = true;
  }

  if (modified) {
    node->setDirty(true);
  }

  // Recursively process child nodes, pass the same percentage flag
  size_t childCount = node->getChildCount();
  for (size_t i = 0; i < childCount; ++i) {
    YGNodeRef child = node->getChild(i);
    scaleYogaNodeStyleWithPercentHandling(child, hasScaledPercent);
  }
}

void GuideLayout::collectModalSubtreeTags(YGNodeRef yogaNode) {
  if (!yogaNode) {
    return;
  }

  auto* node = toYogaNode(yogaNode);

  // Safety check: ensure context is valid
  void* context = node->getContext();
  if (context) {
    auto* shadowNode = static_cast<ShadowNode*>(context);
    if (shadowNode) {
      int32_t tag = shadowNode->getTag();
      modalSubtreeTags_.insert(tag);

      // If it's a Paragraph node, mark it as needing content cache refresh
      const char* componentName = shadowNode->getComponentName();
      if (componentName && std::strcmp(componentName, "Paragraph") == 0) {
        needsContentRefreshTags_.insert(tag);
      }
    }
  }

  // Recursively collect child nodes
  size_t childCount = node->getChildCount();
  for (size_t i = 0; i < childCount; ++i) {
    YGNodeRef child = node->getChild(i);
    if (child) {
      collectModalSubtreeTags(child);
    }
  }
}

float GuideLayout::findMaxContentHeight(YGNodeRef nodeRef, float screenHeight) {
  if (!nodeRef) {
    return 0;
  }

  auto* node = toYogaNode(nodeRef);
  float nodeHeight = YGNodeLayoutGetHeight(nodeRef);
  float maxHeight = 0;

  // Check if current node's style height is fixed (not flex-stretched)
  const auto& style = node->style();
  auto styleHeight = style.dimension(yoga::Dimension::Height);

  // If node has fixed height style (Point or Percent), and layout height
  // exceeds screen This indicates it's an actual content container
  bool hasFixedHeight =
      (styleHeight.unit() == yoga::Unit::Point &&
       styleHeight.value().isDefined() && styleHeight.value().unwrap() > 0) ||
      (styleHeight.unit() == yoga::Unit::Percent &&
       styleHeight.value().isDefined() && styleHeight.value().unwrap() > 0);

  if (hasFixedHeight && nodeHeight > 0) {
    // This is a node with fixed height content
    maxHeight = nodeHeight;
  }

  // Recursively check child nodes
  size_t childCount = node->getChildCount();
  for (size_t i = 0; i < childCount; ++i) {
    YGNodeRef child = node->getChild(i);
    float childMaxHeight = findMaxContentHeight(child, screenHeight);
    if (childMaxHeight > maxHeight) {
      maxHeight = childMaxHeight;
    }
  }

  // If no fixed-height child nodes found, check total height stretched by
  // children
  if (maxHeight == 0 && childCount > 0) {
    float contentBottom = 0;
    for (size_t i = 0; i < childCount; ++i) {
      YGNodeRef child = node->getChild(i);
      float childHeight = YGNodeLayoutGetHeight(child);
      float childTop = YGNodeLayoutGetTop(child);
      float childBottom = childTop + childHeight;
      if (childBottom > contentBottom) {
        contentBottom = childBottom;
      }
    }
    // Only consider when content stretched by children exceeds screen
    if (contentBottom > screenHeight) {
      maxHeight = contentBottom;
    }
  }

  return maxHeight;
}

YGNodeRef GuideLayout::findModalNode(YGNodeRef rootYogaNode) {
  if (!rootYogaNode) {
    return nullptr;
  }

  auto* node = toYogaNode(rootYogaNode);

  // Safety check: ensure context is valid
  void* context = node->getContext();
  if (!context) {
    return nullptr;
  }

  // Get corresponding ShadowNode from YogaNode's context
  auto* shadowNode = static_cast<ShadowNode*>(context);
  if (!shadowNode) {
    return nullptr;
  }

  const char* componentName = shadowNode->getComponentName();
  if (componentName && std::strcmp(componentName, "ModalHostView") == 0) {
    return rootYogaNode;
  }

  // Recursively find child nodes
  size_t childCount = node->getChildCount();
  for (size_t i = 0; i < childCount; ++i) {
    YGNodeRef child = node->getChild(i);
    if (child) {
      YGNodeRef found = findModalNode(child);
      if (found) {
        return found;
      }
    }
  }

  return nullptr;
}

bool GuideLayout::checkModalNeedsScaling(
    YGNodeRef rootYogaNode,
    float screenHeight) {
  LOG(INFO) << "HZH1111";
  if (!rootYogaNode || !enableModalContentShrink_ || screenHeight <= 0) {
    return false;
  }
  LOG(INFO) << "HZH2222";
  // Subtract estimated height of status bar and navigation bar for scale
  // calculation
  constexpr float SYSTEM_BARS_HEIGHT = 80.0f;
  float availableHeight = screenHeight - SYSTEM_BARS_HEIGHT;
  if (availableHeight <= 0) {
    availableHeight = screenHeight;
  }

  // Cache available height
  screenHeight_ = availableHeight;
  LOG(INFO) << "HZH333";
  // Find Modal node
  YGNodeRef modalNode = findModalNode(rootYogaNode);
  if (!modalNode) {
    // No Modal, reset scale factor
    scaleFactor_ = 1.0f;
    return false;
  }

  // Recursively find maximum content height in Modal subtree (use original
  // screen height as reference)
  float maxContentHeight = findMaxContentHeight(modalNode, screenHeight);

  // Determine if scaling is needed: content height exceeds original screen
  // height
  bool needsScale = maxContentHeight > screenHeight;
  LOG(INFO) << "HZH444" << maxContentHeight;
  if (needsScale) {
    // Auto-calculate scale factor: available height / content height
    float calculatedScale =
        (maxContentHeight > 0) ? availableHeight / maxContentHeight : 1.0f;

    // Scale factor cannot be less than MIN_SCALE_FACTOR (0.85)
    scaleFactor_ = (calculatedScale < MIN_SCALE_FACTOR) ? MIN_SCALE_FACTOR
                                                        : calculatedScale;
  } else {
    // No scaling needed, reset to 1.0
    scaleFactor_ = 1.0f;
  }
  LOG(INFO) << "HZH" << scaleFactor_;

  return needsScale;
}

void GuideLayout::resetYogaTreeState(YGNodeRef nodeRef) {
  if (!nodeRef) {
    return;
  }

  auto* node = toYogaNode(nodeRef);

  // Reset layout flag
  node->setHasNewLayout(false);
  node->setDirty(true);

  // Recursively process child nodes
  size_t childCount = node->getChildCount();
  for (size_t i = 0; i < childCount; ++i) {
    YGNodeRef child = node->getChild(i);
    if (child) {
      resetYogaTreeState(child);
    }
  }
}

} // namespace react
} // namespace facebook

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
#include <yoga/style/StyleLength.h>
#include <yoga/style/StyleSizeLength.h>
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
    // Found Modal node, scale all its children
    // Use scaling function with percentage handling
    // Modal node itself doesn't have percentage, so pass false for both
    size_t childCount = yogaNode->getChildCount();
    for (size_t i = 0; i < childCount; ++i) {
      YGNodeRef child = yogaNode->getChild(i);
      scaleYogaNodeStyleWithPercentHandling(child, false, false);
      // Collect all node Tags in subtree for font scaling judgment
      collectModalSubtreeTags(child);
    }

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
    bool parentHasPercentWidth,
    bool parentHasPercentHeight) {
  if (!yogaNode) {
    return;
  }

  auto* node = toYogaNode(yogaNode);

  // Get ShadowNode Tag for stable identification across clones
  void* context = node->getContext();
  int32_t tag = -1;
  if (context) {
    auto* shadowNode = static_cast<ShadowNode*>(context);
    if (shadowNode) {
      tag = shadowNode->getTag();
    }
  }

  // Save original style before any modification (only save once per tag)
  // Use Tag as key because YGNodeRef changes when ShadowTree is cloned
  if (tag >= 0 && originalStyles_.find(tag) == originalStyles_.end()) {
    originalStyles_[tag] = std::make_pair(yogaNode, node->style());
    if (node->style().dimension(yoga::Dimension::Height).value().isDefined()) {
      LOG(INFO)
          << "hzh331"
          << node->style().dimension(yoga::Dimension::Height).value().unwrap();
    }
  } else if (tag >= 0) {
    // Tag already exists - update YGNodeRef and restore original style first
    // This prevents double scaling when node is cloned with already-scaled
    // style
    originalStyles_[tag].first = yogaNode;
    // Restore original style before scaling
    node->setStyle(originalStyles_[tag].second);
  }

  auto& style = node->style();
  bool modified = false;

  // Check if current node has percentage width/height
  auto width = style.dimension(yoga::Dimension::Width);
  auto height = style.dimension(yoga::Dimension::Height);
  bool currentHasPercentWidth =
      (width.isPercent() && width.value().isDefined() &&
       width.value().unwrap() > 0);
  bool currentHasPercentHeight =
      (height.isPercent() && height.value().isDefined() &&
       height.value().unwrap() > 0);

  // Scale width - supports percentage
  if (width.isPoints() && width.value().isDefined() &&
      width.value().unwrap() > 0) {
    style.setDimension(
        yoga::Dimension::Width,
        yoga::StyleSizeLength::points(width.value().unwrap() * scaleFactor_));
    modified = true;
  } else if (currentHasPercentWidth && !parentHasPercentWidth) {
    // Scale percentage width only if parent doesn't have percentage width
    // If parent has percentage, child's percentage is relative to parent's
    // scaled size
    style.setDimension(
        yoga::Dimension::Width,
        yoga::StyleSizeLength::percent(width.value().unwrap() * scaleFactor_));
    modified = true;
  }

  // Scale height - supports percentage
  if (height.isPoints() && height.value().isDefined() &&
      height.value().unwrap() > 0) {
    style.setDimension(
        yoga::Dimension::Height,
        yoga::StyleSizeLength::points(height.value().unwrap() * scaleFactor_));
    modified = true;
  } else if (currentHasPercentHeight && !parentHasPercentHeight) {
    // Scale percentage height only if parent doesn't have percentage height
    // If parent has percentage, child's percentage is relative to parent's
    // scaled size
    style.setDimension(
        yoga::Dimension::Height,
        yoga::StyleSizeLength::percent(height.value().unwrap() * scaleFactor_));
    modified = true;
  }

  // Scale minimum dimensions (only process absolute values)
  auto minWidth = style.minDimension(yoga::Dimension::Width);
  if (minWidth.isPoints() && minWidth.value().isDefined() &&
      minWidth.value().unwrap() > 0) {
    style.setMinDimension(
        yoga::Dimension::Width,
        yoga::StyleSizeLength::points(
            minWidth.value().unwrap() * scaleFactor_));
    modified = true;
  }

  auto minHeight = style.minDimension(yoga::Dimension::Height);
  if (minHeight.isPoints() && minHeight.value().isDefined() &&
      minHeight.value().unwrap() > 0) {
    style.setMinDimension(
        yoga::Dimension::Height,
        yoga::StyleSizeLength::points(
            minHeight.value().unwrap() * scaleFactor_));
    modified = true;
  }

  // Scale maximum dimensions (only process absolute values)
  auto maxWidth = style.maxDimension(yoga::Dimension::Width);
  if (maxWidth.isPoints() && maxWidth.value().isDefined() &&
      maxWidth.value().unwrap() > 0) {
    style.setMaxDimension(
        yoga::Dimension::Width,
        yoga::StyleSizeLength::points(
            maxWidth.value().unwrap() * scaleFactor_));
    modified = true;
  }

  auto maxHeight = style.maxDimension(yoga::Dimension::Height);
  if (maxHeight.isPoints() && maxHeight.value().isDefined() &&
      maxHeight.value().unwrap() > 0) {
    style.setMaxDimension(
        yoga::Dimension::Height,
        yoga::StyleSizeLength::points(
            maxHeight.value().unwrap() * scaleFactor_));
    modified = true;
  }

  // Scale margin (only process absolute values)
  for (int edge = static_cast<int>(yoga::Edge::Left);
       edge <= static_cast<int>(yoga::Edge::All);
       ++edge) {
    auto margin = style.margin(static_cast<yoga::Edge>(edge));
    if (margin.isPoints() && margin.value().isDefined() &&
        margin.value().unwrap() > 0) {
      style.setMargin(
          static_cast<yoga::Edge>(edge),
          yoga::StyleLength::points(margin.value().unwrap() * scaleFactor_));
      modified = true;
    }
  }

  // Scale padding (only process absolute values)
  for (int edge = static_cast<int>(yoga::Edge::Left);
       edge <= static_cast<int>(yoga::Edge::All);
       ++edge) {
    auto padding = style.padding(static_cast<yoga::Edge>(edge));
    if (padding.isPoints() && padding.value().isDefined() &&
        padding.value().unwrap() > 0) {
      style.setPadding(
          static_cast<yoga::Edge>(edge),
          yoga::StyleLength::points(padding.value().unwrap() * scaleFactor_));
      modified = true;
    }
  }

  if (modified) {
    node->setDirty(true);
  }

  // Recursively process child nodes
  // Pass whether current node or any ancestor has percentage width/height
  bool childParentHasPercentWidth =
      parentHasPercentWidth || currentHasPercentWidth;
  bool childParentHasPercentHeight =
      parentHasPercentHeight || currentHasPercentHeight;

  size_t childCount = node->getChildCount();
  for (size_t i = 0; i < childCount; ++i) {
    YGNodeRef child = node->getChild(i);
    scaleYogaNodeStyleWithPercentHandling(
        child, childParentHasPercentWidth, childParentHasPercentHeight);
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

  // Get node's own layout height
  float selfHeight = YGNodeLayoutGetHeight(nodeRef);

  // Calculate the maximum bottom position stretched by child nodes
  float maxChildBottom = 0;
  size_t childCount = node->getChildCount();

  for (size_t i = 0; i < childCount; ++i) {
    YGNodeRef child = node->getChild(i);
    if (!child) {
      continue;
    }

    // Get child's top offset relative to parent
    float childTop = YGNodeLayoutGetTop(child);

    // Save first non-zero top value and check if it uses absolute positioning
    if (firstNonZeroTop_ == 0.0f) {
      firstNonZeroTop_ = childTop;
    }

    if (!modalContentIsAbsolute_) {
      auto* childNode = toYogaNode(child);
      auto& childStyle = childNode->style();
      modalContentIsAbsolute_ =
          (childStyle.positionType() == yoga::PositionType::Absolute);
    }

    // Recursively get child's effective height (considering its nested
    // children)
    float childEffectiveHeight = findMaxContentHeight(child, screenHeight);

    // Child's bottom position in parent's coordinate system
    float childBottom = childTop + childEffectiveHeight;

    if (childBottom > maxChildBottom) {
      maxChildBottom = childBottom;
    }
  }

  // Determine effective height: max(self height, height stretched by children)
  // For both percentage and non-percentage nodes, use the same rule so that
  // padding/border and node's own height are not undercounted
  float effectiveHeight =
      (maxChildBottom > selfHeight) ? maxChildBottom : selfHeight;

  return effectiveHeight;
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
  if (!rootYogaNode || !enableModalContentShrink_ || screenHeight <= 0) {
    return false;
  }

  // Subtract estimated height of status bar and navigation bar for scale
  // calculation
  constexpr float SYSTEM_BARS_HEIGHT = 45.0f;
  float availableHeight = screenHeight - SYSTEM_BARS_HEIGHT;
  if (availableHeight <= 0) {
    availableHeight = screenHeight;
  }

  // Cache available height
  screenHeight_ = availableHeight;

  // Reset first non-zero top value
  firstNonZeroTop_ = 0.0f;

  // Reset absolute position flag
  modalContentIsAbsolute_ = false;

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
  // Skip scaling if Modal content uses absolute positioning
  if (modalContentIsAbsolute_) {
    scaleFactor_ = 1.0f;
    return false;
  }

  bool needsScale = maxContentHeight > screenHeight;

  // Additional scaling condition: if firstNonZeroTop_ < 30
  constexpr float MIN_TOP_THRESHOLD = 30.0f;
  bool needsScaleForSmallTop = (firstNonZeroTop_ < MIN_TOP_THRESHOLD);
  if (needsScale) {
    // Auto-calculate scale factor: available height / content height
    float calculatedScale =
        (maxContentHeight > 0) ? availableHeight / maxContentHeight : 1.0f;
    // Scale factor cannot be less than MIN_SCALE_FACTOR (0.85)
    scaleFactor_ = (calculatedScale < MIN_SCALE_FACTOR) ? MIN_SCALE_FACTOR
                                                        : calculatedScale;
  } else if (needsScaleForSmallTop) {
    // Scale when top offset is too small (< 30)
    // Scale factor = (screenHeight - 30) / (maxContentHeight -
    // firstNonZeroTop_)
    float adjustedAvailableHeight = screenHeight - MIN_TOP_THRESHOLD;
    float adjustedContentHeight = screenHeight - firstNonZeroTop_;
    float calculatedScale = (adjustedContentHeight > 0)
        ? adjustedAvailableHeight / adjustedContentHeight
        : 1.0f;
    calculatedScale =
        (calculatedScale < scaleFactor_) ? calculatedScale : scaleFactor_;
    // Scale factor cannot be less than MIN_SCALE_FACTOR (0.85)
    scaleFactor_ = (calculatedScale < MIN_SCALE_FACTOR) ? MIN_SCALE_FACTOR
                                                        : calculatedScale;
    needsScale = true;
  } else {
    // No scaling needed, reset to 1.0
    scaleFactor_ = 1.0f;
  }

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

void GuideLayout::restoreOriginalStyles() {
  for (const auto& pair : originalStyles_) {
    int32_t tag = pair.first;
    YGNodeRef nodeRef = pair.second.first;
    const yoga::Style& style = pair.second.second;
    if (nodeRef) {
      auto* node = toYogaNode(nodeRef);
      node->setStyle(style);
      // No need to setDirty since layout calculation is already done
    }
  }
}

} // namespace react
} // namespace facebook

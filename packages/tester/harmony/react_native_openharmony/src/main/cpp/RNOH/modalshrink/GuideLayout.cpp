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

    // Add marginTop to L5 node for vertical centering after scaling
    // Modal (L0) -> L1 -> L2 -> L3 -> L4 -> L5
    // Calculate offset: screenHeight * (1 - scaleFactor) / 2
    if (scaleFactor_ < 1.0f && screenHeight_ > 0) {
      YGNodeRef L4 = findL4Node(rootYogaNode);
      if (L4) {
        auto* nodeL4 = toYogaNode(L4);
        if (nodeL4 && nodeL4->getChildCount() > 0) {
          YGNodeRef L5 = nodeL4->getChild(0);
          if (L5) {
            float marginTopOffset =
                screenHeight_ * (1.0f - scaleFactor_) / 2.0f;
            auto* nodeL5 = toYogaNode(L5);
            auto& styleL5 = nodeL5->style();

            // Get existing marginTop and add offset
            auto existingMargin = styleL5.margin(yoga::Edge::Top);
            float existingValue = 0.0f;
            if (existingMargin.unit() == yoga::Unit::Point &&
                existingMargin.value().isDefined()) {
              existingValue = existingMargin.value().unwrap();
            }

            styleL5.setMargin(
                yoga::Edge::Top,
                yoga::Style::Length::points(existingValue + marginTopOffset));
            nodeL5->setDirty(true);
          }
        }
      }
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
      (width.unit() == yoga::Unit::Percent && width.value().isDefined() &&
       width.value().unwrap() > 0);
  bool currentHasPercentHeight =
      (height.unit() == yoga::Unit::Percent && height.value().isDefined() &&
       height.value().unwrap() > 0);

  // Scale width - supports percentage
  if (width.unit() == yoga::Unit::Point && width.value().isDefined() &&
      width.value().unwrap() > 0) {
    style.setDimension(
        yoga::Dimension::Width,
        yoga::Style::Length::points(width.value().unwrap() * scaleFactor_));
    modified = true;
  } else if (currentHasPercentWidth && !parentHasPercentWidth) {
    // Scale percentage width only if parent doesn't have percentage width
    // If parent has percentage, child's percentage is relative to parent's
    // scaled size
    style.setDimension(
        yoga::Dimension::Width,
        yoga::Style::Length::percent(width.value().unwrap() * scaleFactor_));
    modified = true;
  }

  // Scale height - supports percentage
  if (height.unit() == yoga::Unit::Point && height.value().isDefined() &&
      height.value().unwrap() > 0) {
    style.setDimension(
        yoga::Dimension::Height,
        yoga::Style::Length::points(height.value().unwrap() * scaleFactor_));
    modified = true;
  } else if (currentHasPercentHeight && !parentHasPercentHeight) {
    // Scale percentage height only if parent doesn't have percentage height
    // If parent has percentage, child's percentage is relative to parent
    // scaled size
    style.setDimension(
        yoga::Dimension::Height,
        yoga::Style::Length::percent(height.value().unwrap() * scaleFactor_));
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
      {
        std::lock_guard<std::mutex> lock(mutex_);
        modalSubtreeTags_.insert(tag);

        // If it's a Paragraph node, mark it as needing content cache refresh
        const char* componentName = shadowNode->getComponentName();
        if (componentName && std::strcmp(componentName, "Paragraph") == 0) {
          needsContentRefreshTags_.insert(tag);
        }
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

    // Skip absolute positioned nodes - they are out of normal document flow
    auto* childNode = toYogaNode(child);
    auto& childStyle = childNode->style();
    if (childStyle.positionType() == yoga::PositionType::Absolute) {
      continue;
    }

    // Get child's top offset relative to parent
    float childTop = YGNodeLayoutGetTop(child);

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

YGNodeRef GuideLayout::findL4Node(YGNodeRef modalNode) {
  // Find L4 node: Modal (L0) -> L1 -> L2 -> L3 -> L4
  if (!modalNode) {
    return nullptr;
  }

  auto* modal = toYogaNode(modalNode);
  if (!modal) {
    return nullptr;
  }

  // Get L1: Modal's first child
  YGNodeRef L1 = modal->getChild(0);
  if (!L1) {
    return nullptr;
  }

  // Get L2: L1's first child
  auto* nodeL1 = toYogaNode(L1);
  if (!nodeL1) {
    return nullptr;
  }
  YGNodeRef L2 = nodeL1->getChild(0);
  if (!L2) {
    return nullptr;
  }

  // Get L3: L2's first child
  auto* nodeL2 = toYogaNode(L2);
  if (!nodeL2) {
    return nullptr;
  }
  YGNodeRef L3 = nodeL2->getChild(0);
  if (!L3) {
    return nullptr;
  }

  // Get L4: L3's first child
  auto* nodeL3 = toYogaNode(L3);
  if (!nodeL3) {
    return nullptr;
  }
  YGNodeRef L4 = nodeL3->getChild(0);

  return L4;
}

float GuideLayout::calculateTopDistance(YGNodeRef modalNode) {
  // Calculate top distance: L4.top + L5.top
  // Modal (L0) -> L1 -> L2 -> L3 -> L4 -> L5
  const int DEFAULT_VALUE = 100;

  // Reuse findL4Node to get L4
  YGNodeRef L4 = findL4Node(modalNode);
  if (!L4) {
    return DEFAULT_VALUE;
  }

  auto* nodeL4 = toYogaNode(L4);
  if (!nodeL4) {
    return DEFAULT_VALUE;
  }

  float L4Top = YGNodeLayoutGetTop(L4);

  // Get L5: L4's first child
  if (nodeL4->getChildCount() == 0) {
    return DEFAULT_VALUE;
  }
  YGNodeRef L5 = nodeL4->getChild(0);
  if (!L5) {
    return DEFAULT_VALUE;
  }
  float L5Top = YGNodeLayoutGetTop(L5);

  return L4Top + L5Top;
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

  // Find Modal node
  YGNodeRef modalNode = findModalNode(rootYogaNode);
  if (!modalNode) {
    // No Modal, reset scale factor
    scaleFactor_ = 1.0f;
    return false;
  }

  // Get Modal's Tag for cache lookup
  auto* yogaNode = toYogaNode(modalNode);
  void* context = yogaNode->getContext();
  int32_t modalTag = -1;
  if (context) {
    auto* shadowNode = static_cast<ShadowNode*>(context);
    if (shadowNode) {
      modalTag = shadowNode->getTag();
    }
  }

  // Check if we have cached scale info for this Modal
  if (modalTag >= 0) {
    auto cacheIt = modalScaleCache_.find(modalTag);
    if (cacheIt != modalScaleCache_.end()) {
      // Use cached values
      scaleFactor_ = cacheIt->second.scaleFactor;
      topDistance_ = cacheIt->second.topDistance;
      return cacheIt->second.needsScale;
    }
  }

  // Recursively find maximum content height in Modal subtree (use original
  // screen height as reference)
  float maxContentHeight = findMaxContentHeight(modalNode, screenHeight);

  // Calculate top distance: L4.top + L5.top
  topDistance_ = calculateTopDistance(modalNode);

  bool needsScale = maxContentHeight > screenHeight + 0.5;

  // Additional scaling condition: if topDistance_ < 30
  constexpr float MIN_TOP_THRESHOLD = 30.0f;
  bool needsScaleForSmallTop = (topDistance_ < MIN_TOP_THRESHOLD);
  if (needsScale) {
    // Auto-calculate scale factor: available height / content height
    float calculatedScale =
        (maxContentHeight > 0) ? availableHeight / maxContentHeight : 1.0f;
    // Scale factor cannot be less than MIN_SCALE_FACTOR (0.85)
    scaleFactor_ = (calculatedScale < MIN_SCALE_FACTOR) ? MIN_SCALE_FACTOR
                                                        : calculatedScale;
  } else if (needsScaleForSmallTop) {
    // Scale when top offset is too small (< 30)
    // Scale factor = (screenHeight - 30) / (screenHeight - topDistance_)
    float adjustedAvailableHeight = screenHeight - MIN_TOP_THRESHOLD;
    float adjustedContentHeight = screenHeight - topDistance_;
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

  // Cache the calculated scale info for this Modal
  if (modalTag >= 0) {
    ModalScaleInfo info;
    info.scaleFactor = scaleFactor_;
    info.topDistance = topDistance_;
    info.needsScale = needsScale;
    modalScaleCache_[modalTag] = info;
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

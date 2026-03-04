/*
 * Copyright (c) 2026 Huawei Technologies Co., Ltd.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE-MIT file in the root directory of this source tree.
 */

#include "GuideLayout.h"
#include <react/renderer/components/view/YogaStylableProps.h>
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

  // Check if current node has explicit dimensions (points or percentage).
  // Nodes without explicit dimensions (e.g., flex layout) derive their size
  // from the parent container. Scaling their padding would alter the content
  // area and cause percentage-based children to be scaled incorrectly.
  bool hasExplicitWidth =
      (width.unit() == yoga::Unit::Point && width.value().isDefined() &&
       width.value().unwrap() > 0) ||
      currentHasPercentWidth;
  bool hasExplicitHeight =
      (height.unit() == yoga::Unit::Point && height.value().isDefined() &&
       height.value().unwrap() > 0) ||
      currentHasPercentHeight;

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
  // Skip padding on axes where the node has no explicit dimension (flex
  // layout), because scaling such padding would change the content area and
  // interfere with the scaling of percentage-based children.
  for (int edge = static_cast<int>(yoga::Edge::Left);
       edge <= static_cast<int>(yoga::Edge::All);
       ++edge) {
    auto padEdge = static_cast<yoga::Edge>(edge);

    // Skip horizontal padding when node has no explicit width
    if (!hasExplicitWidth &&
        (padEdge == yoga::Edge::Left || padEdge == yoga::Edge::Right ||
         padEdge == yoga::Edge::Start || padEdge == yoga::Edge::End ||
         padEdge == yoga::Edge::Horizontal)) {
      continue;
    }
    // Skip vertical padding when node has no explicit height
    if (!hasExplicitHeight &&
        (padEdge == yoga::Edge::Top || padEdge == yoga::Edge::Bottom ||
         padEdge == yoga::Edge::Vertical)) {
      continue;
    }
    // Edge::All applies to all axes. When one axis has an explicit dimension
    // but the other does not, we cannot simply scale or skip Edge::All.
    // Instead, decompose it: scale only the axes that have explicit dimensions.
    if (padEdge == yoga::Edge::All) {
      auto padding = style.padding(yoga::Edge::All);
      if (padding.unit() == yoga::Unit::Point && padding.value().isDefined() &&
          padding.value().unwrap() > 0) {
        if (hasExplicitWidth && hasExplicitHeight) {
          // Both axes explicit: scale Edge::All as before
          style.setPadding(
              yoga::Edge::All,
              yoga::Style::Length::points(
                  padding.value().unwrap() * scaleFactor_));
          modified = true;
        } else if (hasExplicitWidth && !hasExplicitHeight) {
          // Only width explicit: scale horizontal padding, keep vertical
          style.setPadding(
              yoga::Edge::Horizontal,
              yoga::Style::Length::points(
                  padding.value().unwrap() * scaleFactor_));
          modified = true;
        } else if (!hasExplicitWidth && hasExplicitHeight) {
          // Only height explicit: scale vertical padding, keep horizontal
          style.setPadding(
              yoga::Edge::Vertical,
              yoga::Style::Length::points(
                  padding.value().unwrap() * scaleFactor_));
          modified = true;
        }
        // Neither axis explicit: skip entirely
      }
      continue;
    }

    auto padding = style.padding(padEdge);
    if (padding.unit() == yoga::Unit::Point && padding.value().isDefined() &&
        padding.value().unwrap() > 0) {
      style.setPadding(
          padEdge,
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
  // At each level, pick the first child that itself has children,
  // to skip leaf nodes like overlay.
  if (!modalNode) {
    return nullptr;
  }

  auto pickChild = [](yoga::Node* parent) -> YGNodeRef {
    if (!parent) {
      return nullptr;
    }
    size_t count = parent->getChildCount();
    for (size_t i = 0; i < count; ++i) {
      YGNodeRef child = parent->getChild(i);
      if (child) {
        auto* c = static_cast<yoga::Node*>(child);
        if (c && c->getChildCount() > 0) {
          return child;
        }
      }
    }
    // fallback: return first child even if it has no children
    return (count > 0) ? parent->getChild(0) : nullptr;
  };

  auto* modal = toYogaNode(modalNode);
  if (!modal) {
    return nullptr;
  }

  // L0 -> L1
  YGNodeRef L1 = pickChild(modal);
  if (!L1) {
    return nullptr;
  }

  // L1 -> L2
  YGNodeRef L2 = pickChild(toYogaNode(L1));
  if (!L2) {
    return nullptr;
  }

  // L2 -> L3
  YGNodeRef L3 = pickChild(toYogaNode(L2));
  if (!L3) {
    return nullptr;
  }

  // L3 -> L4
  YGNodeRef L4 = pickChild(toYogaNode(L3));
  return L4;
}

float GuideLayout::calculateTopDistance(YGNodeRef L4) {
  // Calculate top distance: L4.top + L5.top
  // L4 -> L5
  const int DEFAULT_VALUE = 100;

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
  {
    std::lock_guard<std::mutex> lock(mutex_);
    screenHeight_ = availableHeight;
  }

  // Find Modal node
  YGNodeRef modalNode = findModalNode(rootYogaNode);
  if (!modalNode) {
    std::lock_guard<std::mutex> lock(mutex_);
    scaleFactor_ = 1.0f;
    return false;
  }

  // Get Modal Tag for dedup check
  auto* modalYogaNode = toYogaNode(modalNode);
  void* modalContext = modalYogaNode->getContext();
  int32_t modalTag = -1;
  if (modalContext) {
    auto* modalShadowNode = static_cast<ShadowNode*>(modalContext);
    if (modalShadowNode) {
      modalTag = modalShadowNode->getTag();
    }
  }

  // Get L4 node from Modal
  YGNodeRef L4 = findL4Node(modalNode);
  if (!L4) {
    // L4 not found, cannot proceed with scaling
    std::lock_guard<std::mutex> lock(mutex_);
    scaleFactor_ = 1.0f;
    return false;
  }

  // During keyboard transitions, reuse cached result to avoid
  // reading KAV-distorted layout measurements.
  if (modalTag >= 0) {
    std::lock_guard<std::mutex> lock(mutex_);
    auto cacheIt = modalScaleCache_.find(modalTag);
    if (cacheIt != modalScaleCache_.end()) {
      auto timeSinceKbChange =
          std::chrono::steady_clock::now() - lastKeyboardChangeTime_;
      bool recentKeyboardChange =
          timeSinceKbChange < std::chrono::milliseconds(500);
      bool keyboardUp = keyboardHeight_ > 0 ||
          screenHeight < cacheIt->second.screenHeight - 1.0f ||
          recentKeyboardChange;
      if (keyboardUp) {
        scaleFactor_ = cacheIt->second.scaleFactor;
        topDistance_ = cacheIt->second.topDistance;
        return cacheIt->second.needsScale;
      }
    }
  }

  // Recursively find maximum content height in L5 subtree
  // At this point, if Modal was previously scaled, the caller has already
  // restored original styles and relaid out, so layout results are original
  auto* nodeL4 = toYogaNode(L4);
  float maxContentHeight = 0;
  if (nodeL4) {
    size_t l4ChildCount = nodeL4->getChildCount();
    for (size_t i = 0; i < l4ChildCount; ++i) {
      YGNodeRef child = nodeL4->getChild(i);
      if (!child) {
        continue;
      }
      // Skip absolute positioned nodes - out of normal document flow
      auto* childNode = toYogaNode(child);
      auto& childStyle = childNode->style();
      if (childStyle.positionType() == yoga::PositionType::Absolute) {
        continue;
      }
      float childTop = YGNodeLayoutGetTop(child);
      float childHeight = findMaxContentHeight(child, screenHeight);
      float childBottom = childTop + childHeight;
      if (childBottom > maxContentHeight) {
        maxContentHeight = childBottom;
      }
    }
  }

  // Check cache: if content hasn't changed, reuse cached result
  if (modalTag >= 0) {
    std::lock_guard<std::mutex> lock(mutex_);
    auto cacheIt = modalScaleCache_.find(modalTag);
    if (cacheIt != modalScaleCache_.end()) {
      bool contentChanged =
          std::abs(maxContentHeight - cacheIt->second.maxContentHeight) > 1.0f;
      bool screenChanged =
          std::abs(screenHeight - cacheIt->second.screenHeight) > 1.0f;
      if (!contentChanged && !screenChanged) {
        scaleFactor_ = cacheIt->second.scaleFactor;
        topDistance_ = cacheIt->second.topDistance;
        return cacheIt->second.needsScale;
      }
      // Content changed, clear cache and recalculate
      scaledModalTags_.erase(modalTag);
      modalScaleCache_.erase(cacheIt);
    }
  }

  // Calculate top distance: L4.top + L5.top
  float topDist = calculateTopDistance(L4);

  bool needsScale = maxContentHeight > screenHeight + 0.5;

  // Additional scaling condition: if topDistance < 30
  constexpr float MIN_TOP_THRESHOLD = 30.0f;
  bool needsScaleForSmallTop = (topDist < MIN_TOP_THRESHOLD);
  float newScaleFactor = scaleFactor_;
  if (needsScale) {
    // Auto-calculate scale factor: available height / content height
    float calculatedScale =
        (maxContentHeight > 0) ? availableHeight / maxContentHeight : 1.0f;
    // Scale factor cannot be less than MIN_SCALE_FACTOR (0.85)
    newScaleFactor = (calculatedScale < MIN_SCALE_FACTOR) ? MIN_SCALE_FACTOR
                                                          : calculatedScale;
  } else if (needsScaleForSmallTop) {
    // Scale when top offset is too small (< 30)
    // Scale factor = (screenHeight - 30) / (screenHeight - topDistance)
    float adjustedAvailableHeight = screenHeight - MIN_TOP_THRESHOLD;
    float adjustedContentHeight = screenHeight - topDist;
    float calculatedScale = (adjustedContentHeight > 0)
        ? adjustedAvailableHeight / adjustedContentHeight
        : 1.0f;
    calculatedScale =
        (calculatedScale < newScaleFactor) ? calculatedScale : newScaleFactor;
    // Scale factor cannot be less than MIN_SCALE_FACTOR (0.85)
    newScaleFactor = (calculatedScale < MIN_SCALE_FACTOR) ? MIN_SCALE_FACTOR
                                                          : calculatedScale;
    needsScale = true;
  } else {
    // No scaling needed, reset to 1.0
    newScaleFactor = 1.0f;
  }

  // Update shared state and cache under lock
  {
    std::lock_guard<std::mutex> lock(mutex_);
    scaleFactor_ = newScaleFactor;
    topDistance_ = topDist;
    if (modalTag >= 0) {
      ModalScaleInfo info;
      info.scaleFactor = newScaleFactor;
      info.topDistance = topDist;
      info.maxContentHeight = maxContentHeight;
      info.screenHeight = screenHeight;
      info.needsScale = needsScale;
      modalScaleCache_[modalTag] = info;
      if (needsScale) {
        scaledModalTags_.insert(modalTag);
      }
    }
  }

  return needsScale;
}

// Check whether a Modal (identified by its YGNodeRef) was already scaled
// in a previous layoutTree pass. This is determined by checking whether
// the Modal's ShadowNode tag exists in scaledModalTags_.
bool GuideLayout::isModalAlreadyScaled(YGNodeRef modalNode) {
  if (!modalNode) {
    return false;
  }
  auto* node = toYogaNode(modalNode);
  void* context = node->getContext();
  if (!context) {
    return false;
  }
  auto* shadowNode = static_cast<ShadowNode*>(context);
  if (!shadowNode) {
    return false;
  }
  int32_t tag = shadowNode->getTag();
  std::lock_guard<std::mutex> lock(mutex_);
  return scaledModalTags_.find(tag) != scaledModalTags_.end();
}

// Restore original yoga styles for all children of a Modal node.
// This reads the immutable yogaStyle from each ShadowNode's props and
// writes it back to the corresponding yoga::Node, undoing any in-place
// style modifications made by scaleYogaNodeStyleWithPercentHandling().
// Must be called before re-layout to ensure yoga nodes reflect the true
// authored styles (not previously-scaled values carried over by Fabric
// ShadowNode cloning).
bool GuideLayout::isModalSubtreeStyleDirty(YGNodeRef modalNode) {
  if (!modalNode) {
    return false;
  }

  YGNodeRef L4 = findL4Node(modalNode);
  if (!L4) {
    return false;
  }

  auto* node = toYogaNode(L4);
  auto* ctx = node->getContext();
  auto* shadowNode = ctx ? static_cast<ShadowNode*>(ctx) : nullptr;
  if (!shadowNode) {
    return false;
  }

  auto props = shadowNode->getProps();
  auto* yogaProps =
      props ? dynamic_cast<const YogaStylableProps*>(props.get()) : nullptr;
  if (!yogaProps) {
    return false;
  }

  // Compare L4's live yoga style dimensions against the authored values
  // from props. A mismatch means stale scaled styles were carried over
  // by ShadowNode cloning.
  const auto& cur = node->style();
  const auto& orig = yogaProps->yogaStyle;
  return cur.dimension(yoga::Dimension::Height) !=
      orig.dimension(yoga::Dimension::Height) ||
      cur.dimension(yoga::Dimension::Width) !=
      orig.dimension(yoga::Dimension::Width);
}

void GuideLayout::restoreModalSubtreeStyles(YGNodeRef modalNode) {
  if (!modalNode) {
    return;
  }

  auto* node = toYogaNode(modalNode);
  size_t childCount = node->getChildCount();
  for (size_t i = 0; i < childCount; ++i) {
    YGNodeRef child = node->getChild(i);
    if (child) {
      restoreOriginalStyles(child);
    }
  }
}

void GuideLayout::restoreOriginalStyles(YGNodeRef yogaNode) {
  if (!yogaNode) {
    return;
  }

  auto* node = toYogaNode(yogaNode);

  // Get the ShadowNode from context to access original props
  void* context = node->getContext();
  if (context) {
    auto* shadowNode = static_cast<ShadowNode*>(context);
    if (shadowNode) {
      auto props = shadowNode->getProps();
      if (props) {
        auto* yogaProps = dynamic_cast<const YogaStylableProps*>(props.get());
        if (yogaProps) {
          // Restore the original yogaStyle from props
          // This undoes any previous scaling that was applied to yogaNode_
          node->setStyle(yogaProps->yogaStyle);
        }
      }
    }
  }

  // Recursively restore children
  size_t childCount = node->getChildCount();
  for (size_t i = 0; i < childCount; ++i) {
    YGNodeRef child = node->getChild(i);
    if (child) {
      restoreOriginalStyles(child);
    }
  }
}

void GuideLayout::clearModalScalingState(YGNodeRef modalNode) {
  if (!modalNode) {
    return;
  }

  // Collect all Paragraph nodes in the Modal subtree so their content
  // caches get invalidated (needsContentRefreshTags_ is populated inside
  // collectModalSubtreeTags). After collection we move only the refresh
  // tags out, then clear the rest of the scaling bookkeeping.
  {
    std::lock_guard<std::mutex> lock(mutex_);
    modalSubtreeTags_.clear();
    needsContentRefreshTags_.clear();
  }

  // Re-collect subtree tags – this fills both modalSubtreeTags_ and
  // needsContentRefreshTags_ for every Paragraph under the Modal.
  auto* node = toYogaNode(modalNode);
  size_t childCount = node->getChildCount();
  for (size_t i = 0; i < childCount; ++i) {
    YGNodeRef child = node->getChild(i);
    if (child) {
      collectModalSubtreeTags(child);
    }
  }

  // Now clear all scaling state but keep needsContentRefreshTags_ so that
  // ParagraphShadowNode::getContent() will invalidate its cached content
  // (which still holds the old scaled font sizes).
  {
    std::lock_guard<std::mutex> lock(mutex_);
    modalSubtreeTags_.clear();
    modalScaleCache_.clear();
    scaledModalTags_.clear();
    scaleFactor_ = 1.0f;
    topDistance_ = 0.0f;
  }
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
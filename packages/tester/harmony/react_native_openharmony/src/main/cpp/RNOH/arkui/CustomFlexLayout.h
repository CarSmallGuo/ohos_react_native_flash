/**
 * Copyright (c) 2024 Huawei Technologies Co., Ltd.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#pragma once

/**
 * @file CustomFlexLayout.h
 * @brief Self-implemented Flex layout algorithm for CustomNode.
 *
 * This file contains the Flex layout algorithm that replaces ArkUI's built-in
 * Flex engine. It implements the three-pass measurement flow (First Pass →
 * Grow/Shrink → Third Pass) and child placement (PlaceChildren) in
 * CustomNode's onMeasure/onLayout callbacks.
 *
 * Reference: ArkUI flex_layout_algorithm.cpp
 * See: docs/CustomNode-Flex 布局完整技术方案.md
 */

#include <cstdint>
#include <cmath>
#include <vector>
#include <functional>
#include <limits>

// ArkUI C-API types (ArkUI_NativeNodeAPI_1 and ArkUI_LayoutConstraint are
// typedef'd anonymous structs in native_node.h, cannot be forward-declared)
#include <arkui/native_node.h>

namespace rnoh {

// ============================================================================
// Enums
// ============================================================================

/**
 * @brief Flex direction, maps to CSS/RN flexDirection.
 */
enum class CustomFlexDirection {
  Row = 0,
  Column = 1,
  RowReverse = 2,
  ColumnReverse = 3,
};

/**
 * @brief Flex wrap mode, maps to CSS/RN flexWrap.
 */
enum class CustomFlexWrap {
  NoWrap = 0,
  Wrap = 1,
  WrapReverse = 2,
};

/**
 * @brief Main axis alignment, maps to CSS/RN justifyContent.
 */
enum class CustomJustifyContent {
  FlexStart = 0,
  Center = 1,
  FlexEnd = 2,
  SpaceBetween = 3,
  SpaceAround = 4,
  SpaceEvenly = 5,
};

/**
 * @brief Cross axis alignment, maps to CSS/RN alignItems / alignSelf.
 */
enum class CustomAlignItems {
  Auto = 0,
  FlexStart = 1,
  Center = 2,
  FlexEnd = 3,
  Stretch = 4,
  Baseline = 5,
};

// ============================================================================
// Data Structures
// ============================================================================

/**
 * @brief Size in float.
 */
struct FlexSize {
  float width = 0.0f;
  float height = 0.0f;
};

/**
 * @brief Layout constraint passed from parent to child.
 */
struct FlexConstraint {
  float maxWidth = 0.0f;
  float minWidth = 0.0f;
  float maxHeight = 0.0f;
  float minHeight = 0.0f;
};

/**
 * @brief Flex properties collected from each child node.
 */
struct FlexChildInfo {
  int32_t index = 0;         // Child index in parent
  void* nodeHandle = nullptr; // ArkUI_NodeHandle

  // Flex item properties (from RN props)
  float flexGrow = 0.0f;
  float flexShrink = 0.0f;   // RN default: 0 (not CSS default 1)
  float flexBasis = -1.0f;   // -1 means auto

  // Measured size (from First Pass)
  float measuredMainSize = 0.0f;
  float measuredCrossSize = 0.0f;

  // Final allocated size (after Grow/Shrink)
  float finalMainSize = 0.0f;
  float finalCrossSize = 0.0f;

  // Min/max constraints
  float minMainSize = 0.0f;
  float maxMainSize = std::numeric_limits<float>::max();
  float minCrossSize = 0.0f;
  float maxCrossSize = std::numeric_limits<float>::max();

  // Alignment
  CustomAlignItems alignSelf = CustomAlignItems::Auto;

  // Cross-axis explicit size flag (for Stretch detection)
  // In CSS Flex, align-items:stretch only applies when the child
  // doesn't have an explicit cross dimension set.
  bool hasExplicitCrossSize = false;

  // Explicit cross-axis size in px (for constraining child measurement).
  // When the child has explicit cross dimension (e.g., height in Row),
  // the parent's FlexMeasure uses this to set a tight cross constraint.
  float explicitCrossSizePx = -1.0f;

  // Margin (px) — ArkUI's measureNode automatically subtracts child margin
  // from the constraint before invoking the child's onCustomMeasure.
  // We compensate by adding margin back to tight constraints.
  float marginMainStartPx = 0.0f;
  float marginMainEndPx = 0.0f;
  float marginCrossStartPx = 0.0f;
  float marginCrossEndPx = 0.0f;

  // Position type: absolute-positioned children are excluded from
  // flex layout flow (no flex allocation, no positioning).
  // Their position is set by setLayoutRect from onLayoutChanged.
  bool isAbsolute = false;

  // Aspect ratio (from yogaStyle.aspectRatio()).
  // When defined and positive, cross = main / aspectRatio (for Row),
  // or cross = main * aspectRatio (for Column).
  float aspectRatio = 0.0f;  // 0 means undefined

  // Whether width is percent-based (unit == Percent).
  // Used during FlexMeasure to resolve percent into px before measurement.
  bool hasPercentMainSize = false;
  float percentMainValue = 0.0f;  // raw Yoga value, e.g. 30 for 30%

  // Cache
  // Text pre-measure cache (filled by ViewComponentInstance::onCustomMeasure
  // from TextComponentInstance's intrinsic size cache).
  // When available and constraint >= intrinsic width, FlexMeasure can skip
  // measureNode() and use cached sizes directly.
  bool hasPreMeasureCache = false;
  float preMeasuredMainPx = 0.0f;   // intrinsic main-axis size in px
  float preMeasuredCrossPx = 0.0f;  // intrinsic cross-axis size in px

  bool hasCachedSize = false;
  bool sizeChanged = true;    // true = needs re-measure
  bool isClamped = false;     // hit min/max limit during Grow/Shrink

  // Position (computed in onLayout)
  float mainPos = 0.0f;
  float crossPos = 0.0f;

  // Final pixel position set by FlexLayout (used to update
  // m_layoutMetrics.frame.origin for touch hit-testing).
  float layoutXPx = 0.0f;
  float layoutYPx = 0.0f;
};

/**
 * @brief Flex container context, holds all properties needed for layout.
 */
struct FlexContainerContext {
  // Container flex properties
  CustomFlexDirection flexDirection = CustomFlexDirection::Column;
  CustomFlexWrap flexWrap = CustomFlexWrap::NoWrap;
  CustomJustifyContent justifyContent = CustomJustifyContent::FlexStart;
  CustomAlignItems alignItems = CustomAlignItems::Stretch;

  // Container constraint (from parent)
  FlexConstraint constraint;

  // Container padding
  float paddingLeft = 0.0f;
  float paddingTop = 0.0f;
  float paddingRight = 0.0f;
  float paddingBottom = 0.0f;

  // Gap
  float rowGap = 0.0f;
  float columnGap = 0.0f;

  // Point scale factor (dp→px conversion)
  // ArkUI constraint/measureNode/layoutNode all work in physical pixels (px),
  // but yogaStyle values are in dp. All dp values must be multiplied by this
  // factor before use in FlexMeasure/FlexLayout.
  float scaleFactor = 1.0f;

  // Children
  std::vector<FlexChildInfo> children;

  // Aggregated values (computed during TravelChildrenFlexProps)
  float totalFlexGrow = 0.0f;
  float totalFlexShrink = 0.0f;

  // Measure results
  float allocatedMainSize = 0.0f;
  float maxCrossSize = 0.0f;

  // Constraint hash cache
  size_t lastConstraintHash = 0;
  float cachedWidth = 0.0f;
  float cachedHeight = 0.0f;
  bool childrenDirty = true;

  // Incremental measure cache — after First Pass, if all children
  // measured the same as last time AND constraint is unchanged,
  // skip Second/Third Pass and reuse cached final sizes.
  // This is safe because First Pass always calls measureNode()
  // on all children, detecting any content/subtree changes.
  size_t lastFirstPassHash = 0;
  struct CachedChildSize {
    float finalMain = 0.0f;
    float finalCross = 0.0f;
  };
  std::vector<CachedChildSize> cachedFinalSizes;

  // Wrap lines (computed during FlexMeasure when flexWrap != NoWrap)
  struct WrapLine {
    int startIndex = 0;
    int endIndex = 0;      // exclusive
    float totalMainSize = 0.0f;
    float maxCrossSize = 0.0f;
    float crossOffset = 0.0f; // cumulative cross offset for this line
  };
  std::vector<WrapLine> wrapLines;
};

// ============================================================================
// Helper Functions — Axis mapping
// ============================================================================

/**
 * @brief Check if the flex direction is horizontal (Row or RowReverse).
 */
inline bool IsHorizontal(CustomFlexDirection direction) {
  return direction == CustomFlexDirection::Row ||
         direction == CustomFlexDirection::RowReverse;
}

/**
 * @brief Check if the flex direction starts from top-left.
 */
inline bool IsStartTopLeft(CustomFlexDirection direction) {
  return direction == CustomFlexDirection::Row ||
         direction == CustomFlexDirection::Column;
}

/**
 * @brief Get main axis size from a FlexSize.
 */
inline float GetMainAxisSize(const FlexSize& size, CustomFlexDirection dir) {
  return IsHorizontal(dir) ? size.width : size.height;
}

/**
 * @brief Get cross axis size from a FlexSize.
 */
inline float GetCrossAxisSize(const FlexSize& size, CustomFlexDirection dir) {
  return IsHorizontal(dir) ? size.height : size.width;
}

/**
 * @brief Set main axis size in a FlexSize.
 */
inline void SetMainAxisSize(FlexSize& size, CustomFlexDirection dir, float value) {
  if (IsHorizontal(dir)) {
    size.width = value;
  } else {
    size.height = value;
  }
}

/**
 * @brief Set cross axis size in a FlexSize.
 */
inline void SetCrossAxisSize(FlexSize& size, CustomFlexDirection dir, float value) {
  if (IsHorizontal(dir)) {
    size.height = value;
  } else {
    size.width = value;
  }
}

/**
 * @brief Get the gap value for the main axis.
 */
inline float GetMainAxisGap(const FlexContainerContext& ctx) {
  return IsHorizontal(ctx.flexDirection) ? ctx.columnGap : ctx.rowGap;
}

/**
 * @brief Get the gap value for the cross axis.
 */
inline float GetCrossAxisGap(const FlexContainerContext& ctx) {
  return IsHorizontal(ctx.flexDirection) ? ctx.rowGap : ctx.columnGap;
}

// ============================================================================
// Helper Functions — Float comparison (from ArkUI utils.h)
// ============================================================================

constexpr float FLEX_EPSILON = 0.001f;

inline bool NearEqual(float a, float b, float epsilon = FLEX_EPSILON) {
  return std::abs(a - b) <= epsilon;
}

inline bool NearZero(float value, float epsilon = FLEX_EPSILON) {
  return std::abs(value) <= epsilon;
}

inline bool GreatOrEqual(float a, float b, float epsilon = FLEX_EPSILON) {
  return a > b - epsilon;
}

inline bool LessOrEqual(float a, float b, float epsilon = FLEX_EPSILON) {
  return a < b + epsilon;
}

inline bool GreatNotEqual(float a, float b, float epsilon = FLEX_EPSILON) {
  return a > b + epsilon;
}

inline bool LessNotEqual(float a, float b, float epsilon = FLEX_EPSILON) {
  return a < b - epsilon;
}

// ============================================================================
// Constraint hash (for measure cache)
// ============================================================================

inline size_t HashConstraint(const FlexConstraint& c) {
  // Simple hash combining all constraint values
  size_t h = 0;
  auto hashFloat = [](float f) -> size_t {
    return std::hash<float>{}(f);
  };
  h ^= hashFloat(c.maxWidth) + 0x9e3779b9 + (h << 6) + (h >> 2);
  h ^= hashFloat(c.minWidth) + 0x9e3779b9 + (h << 6) + (h >> 2);
  h ^= hashFloat(c.maxHeight) + 0x9e3779b9 + (h << 6) + (h >> 2);
  h ^= hashFloat(c.minHeight) + 0x9e3779b9 + (h << 6) + (h >> 2);
  return h;
}

// ============================================================================
// Layout Algorithm — Forward declarations
// (Implementation in CustomFlexLayout.cpp)
// ============================================================================

/**
 * @brief Calculate justifyContent spacing.
 *
 * @param justifyContent The justify content mode.
 * @param remainSpace Remaining space on main axis after children.
 * @param childCount Number of children.
 * @param[out] frontSpace Space before first child.
 * @param[out] betweenSpace Space between children.
 */
void CalculateSpace(
    CustomJustifyContent justifyContent,
    float remainSpace,
    int childCount,
    float& frontSpace,
    float& betweenSpace);

/**
 * @brief Calculate cross axis position for a child based on alignment.
 *
 * @param child The child info.
 * @param containerCrossSize The container's cross axis size.
 * @param alignItems The container's alignItems value.
 * @return Cross axis position.
 */
float CalculateCrossPos(
    const FlexChildInfo& child,
    float containerCrossSize,
    CustomAlignItems alignItems);

// ============================================================================
// Core Layout Algorithm — Entry points
// (Implementation in CustomFlexLayout.cpp)
// ============================================================================

/**
 * @brief Perform the complete Flex measurement (three-pass).
 *
 * This is the main entry point for CustomNode onMeasure.
 * The FlexContainerContext must be populated with container properties
 * and children info before calling this function.
 *
 * Steps:
 * 1. Check constraint hash cache
 * 2. First Pass: measure all children with initial constraints
 * 3. Second Pass: Grow/Shrink distribution
 * 4. Third Pass: re-measure children whose size changed
 * 5. Compute container size and call setMeasuredSize
 *
 * @param ctx The Flex container context (pre-populated with props and children).
 * @param nodeApi The ArkUI native node API.
 * @param containerHandle The ArkUI handle of the container node.
 * @param constraint The layout constraint from ArkUI (from parent).
 */
void FlexMeasure(
    FlexContainerContext& ctx,
    ArkUI_NativeNodeAPI_1* nodeApi,
    ArkUI_NodeHandle containerHandle,
    ArkUI_LayoutConstraint* constraint);

/**
 * @brief Place children in the container (onLayout).
 *
 * Uses the measurement results from FlexMeasure to compute each child's
 * position and calls layoutNode(child, x, y) for each.
 *
 * @param ctx The Flex container context (with measurement results).
 * @param nodeApi The ArkUI native node API.
 * @param containerHandle The ArkUI handle of the container node.
 */
void FlexLayout(
    FlexContainerContext& ctx,
    ArkUI_NativeNodeAPI_1* nodeApi,
    ArkUI_NodeHandle containerHandle);

} // namespace rnoh

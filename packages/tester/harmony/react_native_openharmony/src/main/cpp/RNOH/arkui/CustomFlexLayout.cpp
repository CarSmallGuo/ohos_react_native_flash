/**
 * Copyright (c) 2024 Huawei Technologies Co., Ltd.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

/**
 * @file CustomFlexLayout.cpp
 * @brief Self-implemented Flex layout algorithm for CustomNode.
 *
 * Implements the three-pass Flex measurement (FlexMeasure) and child
 * placement (FlexLayout) for CustomNode's onMeasure/onLayout callbacks.
 *
 * Reference: ArkUI flex_layout_algorithm.cpp
 * See: docs/CustomNode-Flex 布局完整技术方案.md
 * See: docs/DirectBinding-FlexNode转CustomNode方案分析.md
 */

#include "CustomFlexLayout.h"
#include "NativeNodeApi.h"

#include <algorithm>
#include <cmath>
#include <glog/logging.h>

namespace rnoh {

// ============================================================================
// CalculateSpace — justifyContent spacing
// Reference: flex_layout_algorithm.cpp CalculateSpace
// ============================================================================

void CalculateSpace(
    CustomJustifyContent justifyContent,
    float remainSpace,
    int childCount,
    float& frontSpace,
    float& betweenSpace) {
  frontSpace = 0.0f;
  betweenSpace = 0.0f;

  if (childCount <= 0 || LessOrEqual(remainSpace, 0.0f)) {
    return;
  }

  switch (justifyContent) {
    case CustomJustifyContent::FlexStart:
      // All children at the start, no spacing
      break;

    case CustomJustifyContent::FlexEnd:
      // All children at the end
      frontSpace = remainSpace;
      break;

    case CustomJustifyContent::Center:
      // Children centered
      frontSpace = remainSpace / 2.0f;
      break;

    case CustomJustifyContent::SpaceBetween:
      // Even spacing between children, no space at edges
      if (childCount > 1) {
        betweenSpace = remainSpace / static_cast<float>(childCount - 1);
      }
      break;

    case CustomJustifyContent::SpaceAround:
      // Even spacing around children (half space at edges)
      if (childCount > 0) {
        betweenSpace = remainSpace / static_cast<float>(childCount);
        frontSpace = betweenSpace / 2.0f;
      }
      break;

    case CustomJustifyContent::SpaceEvenly:
      // Even spacing between children and at edges
      if (childCount > 0) {
        betweenSpace = remainSpace / static_cast<float>(childCount + 1);
        frontSpace = betweenSpace;
      }
      break;
  }
}

// ============================================================================
// CalculateCrossPos — cross axis alignment
// Reference: flex_layout_algorithm.cpp SetCrossPos
// ============================================================================

float CalculateCrossPos(
    const FlexChildInfo& child,
    float containerCrossSize,
    CustomAlignItems alignItems) {
  // alignSelf overrides alignItems (unless Auto)
  CustomAlignItems effectiveAlign =
      (child.alignSelf != CustomAlignItems::Auto)
          ? child.alignSelf
          : alignItems;

  float childCrossSize = child.finalCrossSize;

  switch (effectiveAlign) {
    case CustomAlignItems::FlexStart:
      return 0.0f;

    case CustomAlignItems::FlexEnd:
      return containerCrossSize - childCrossSize;

    case CustomAlignItems::Center:
      return (containerCrossSize - childCrossSize) / 2.0f;

    case CustomAlignItems::Stretch:
      // Stretch: child fills cross axis (crossPos = 0, size adjusted elsewhere)
      return 0.0f;

    case CustomAlignItems::Baseline:
      // TODO: Baseline alignment requires text baseline info
      return 0.0f;

    case CustomAlignItems::Auto:
    default:
      return 0.0f;
  }
}

// ============================================================================
// FlexMeasure — Three-pass measurement algorithm
// Reference: flex_layout_algorithm.cpp three-pass flow
// ============================================================================

void FlexMeasure(
    FlexContainerContext& ctx,
    ArkUI_NativeNodeAPI_1* nodeApi,
    ArkUI_NodeHandle containerHandle,
    ArkUI_LayoutConstraint* constraint) {
  // === 0. Parse constraint from ArkUI ===
  int32_t maxW = OH_ArkUI_LayoutConstraint_GetMaxWidth(constraint);
  int32_t minW = OH_ArkUI_LayoutConstraint_GetMinWidth(constraint);
  int32_t maxH = OH_ArkUI_LayoutConstraint_GetMaxHeight(constraint);
  int32_t minH = OH_ArkUI_LayoutConstraint_GetMinHeight(constraint);

  ctx.constraint.maxWidth = static_cast<float>(maxW);
  ctx.constraint.minWidth = static_cast<float>(minW);
  ctx.constraint.maxHeight = static_cast<float>(maxH);
  ctx.constraint.minHeight = static_cast<float>(minH);

  DLOG(INFO) << "[FlexDbg] FlexMeasure START handle=" << reinterpret_cast<uintptr_t>(containerHandle)
            << " constraint=[" << minW << "~" << maxW << " x " << minH << "~" << maxH << "]"
            << " dir=" << (IsHorizontal(ctx.flexDirection) ? "Row" : "Column")
            << " wrap=" << static_cast<int>(ctx.flexWrap)
            << " children=" << ctx.children.size()
            << " sf=" << ctx.scaleFactor
            << " pad=[" << ctx.paddingLeft << "," << ctx.paddingTop << "," << ctx.paddingRight << "," << ctx.paddingBottom << "]"
            << " gap=[row=" << ctx.rowGap << ",col=" << ctx.columnGap << "]"
            << " align=" << static_cast<int>(ctx.alignItems)
            << " justify=" << static_cast<int>(ctx.justifyContent)
            << " dirty=" << ctx.childrenDirty;

  // === 1. Constraint hash cache check ===
  size_t newHash = HashConstraint(ctx.constraint);
  if (newHash == ctx.lastConstraintHash && !ctx.childrenDirty) {
    // Cache hit — reuse previous measurement
    nodeApi->setMeasuredSize(
        containerHandle,
        static_cast<int32_t>(ctx.cachedWidth),
        static_cast<int32_t>(ctx.cachedHeight));
    DLOG(INFO) << "[FlexDbg] FlexMeasure CACHE HIT -> " << ctx.cachedWidth << "x" << ctx.cachedHeight;
    return;
  }

  bool isHoriz = IsHorizontal(ctx.flexDirection);

  // Available inner space (subtract padding)
  float mainPadStart = isHoriz ? ctx.paddingLeft : ctx.paddingTop;
  float mainPadEnd = isHoriz ? ctx.paddingRight : ctx.paddingBottom;
  float crossPadStart = isHoriz ? ctx.paddingTop : ctx.paddingLeft;
  float crossPadEnd = isHoriz ? ctx.paddingBottom : ctx.paddingRight;
  float totalMainPad = mainPadStart + mainPadEnd;
  float totalCrossPad = crossPadStart + crossPadEnd;

  float availableMainSize = isHoriz
      ? ctx.constraint.maxWidth - totalMainPad
      : ctx.constraint.maxHeight - totalMainPad;
  float availableCrossSize = isHoriz
      ? ctx.constraint.maxHeight - totalCrossPad
      : ctx.constraint.maxWidth - totalCrossPad;

  if (availableMainSize < 0) availableMainSize = 0;
  if (availableCrossSize < 0) availableCrossSize = 0;

  // CSS Flexbox §9.7: flexGrow only distributes remaining space when
  // the container's main axis has a definite size. When the constraint
  // is unbounded (e.g., ArkUI passes maxWidth/maxHeight = 16777216),
  // the container should shrink-wrap to content and grow must not fire.
  constexpr float UNBOUNDED_THRESHOLD = 10000000.0f;
  bool isMainAxisBounded = availableMainSize < UNBOUNDED_THRESHOLD;

  float mainGap = GetMainAxisGap(ctx);
  int childCount = static_cast<int>(ctx.children.size());

  // Total gap space on main axis
  float totalGapSpace = (childCount > 1)
      ? mainGap * static_cast<float>(childCount - 1)
      : 0.0f;

  // === 2. First Pass: measure all children ===
  ctx.allocatedMainSize = 0.0f;
  ctx.maxCrossSize = 0.0f;
  ctx.totalFlexGrow = 0.0f;
  ctx.totalFlexShrink = 0.0f;

  for (auto& child : ctx.children) {
    auto childHandle = static_cast<ArkUI_NodeHandle>(child.nodeHandle);

    // Absolute-positioned children: measure them with full container
    // constraint, but do NOT include in flex flow calculations.
    // Their position comes from setLayoutRect via onLayoutChanged.
    if (child.isAbsolute) {
      // Measure with container constraints (unconstrained on main axis)
      if (isHoriz) {
        OH_ArkUI_LayoutConstraint_SetMaxWidth(constraint,
            static_cast<int32_t>(ctx.constraint.maxWidth));
        OH_ArkUI_LayoutConstraint_SetMinWidth(constraint, 0);
        OH_ArkUI_LayoutConstraint_SetMaxHeight(constraint,
            static_cast<int32_t>(ctx.constraint.maxHeight));
        OH_ArkUI_LayoutConstraint_SetMinHeight(constraint, 0);
      } else {
        OH_ArkUI_LayoutConstraint_SetMaxWidth(constraint,
            static_cast<int32_t>(ctx.constraint.maxWidth));
        OH_ArkUI_LayoutConstraint_SetMinWidth(constraint, 0);
        OH_ArkUI_LayoutConstraint_SetMaxHeight(constraint,
            static_cast<int32_t>(ctx.constraint.maxHeight));
        OH_ArkUI_LayoutConstraint_SetMinHeight(constraint, 0);
      }
      nodeApi->measureNode(childHandle, constraint);
      ArkUI_IntSize absSize = nodeApi->getMeasuredSize(childHandle);
      child.measuredMainSize = isHoriz
          ? static_cast<float>(absSize.width)
          : static_cast<float>(absSize.height);
      child.measuredCrossSize = isHoriz
          ? static_cast<float>(absSize.height)
          : static_cast<float>(absSize.width);
      child.finalMainSize = child.measuredMainSize;
      child.finalCrossSize = child.measuredCrossSize;
      continue;  // Skip flex accumulation
    }

    // Child margin totals (for compensating ArkUI's automatic subtraction)
    // NOTE: declared before pre-measure check since needed for accumulation.
    float childMarginMain = child.marginMainStartPx + child.marginMainEndPx;
    float childMarginCross = child.marginCrossStartPx + child.marginCrossEndPx;

    // ★ Text pre-measure cache optimization (Phase 3).
    // If the child has a pre-measured intrinsic size from TextComponentInstance
    // and the available constraint on the main axis >= intrinsic main size,
    // the text won't wrap, so we can directly use the cached size and skip
    // the expensive measureNode() call.
    bool usedPreMeasureCache = false;
    if (child.hasPreMeasureCache && child.preMeasuredMainPx > 0 &&
        !child.hasPercentMainSize && child.flexBasis <= 0) {
      // Check if constraint allows text to fit without wrapping
      float constraintMainPx = availableMainSize;
      if (constraintMainPx >= child.preMeasuredMainPx) {
        // Constraint >= intrinsic width: text doesn't wrap, use cached size.
        // Also set ArkUI measured size so layout phase works correctly.
        int32_t cachedW, cachedH;
        if (isHoriz) {
          cachedW = static_cast<int32_t>(child.preMeasuredMainPx + 0.5f);
          cachedH = static_cast<int32_t>(child.preMeasuredCrossPx + 0.5f);
        } else {
          cachedW = static_cast<int32_t>(child.preMeasuredCrossPx + 0.5f);
          cachedH = static_cast<int32_t>(child.preMeasuredMainPx + 0.5f);
        }
        nodeApi->setMeasuredSize(childHandle, cachedW, cachedH);

        child.measuredMainSize = child.preMeasuredMainPx;
        child.measuredCrossSize = child.preMeasuredCrossPx;
        child.finalMainSize = child.measuredMainSize;
        child.finalCrossSize = child.measuredCrossSize;

        DLOG(INFO) << "[TextDbg]   FirstPass child[" << child.index
                  << "] TEXT PRE-MEASURE CACHE HIT"
                  << " main=" << child.measuredMainSize
                  << " cross=" << child.measuredCrossSize
                  << " cachedW=" << cachedW << " cachedH=" << cachedH;

        usedPreMeasureCache = true;
      } else {
        DLOG(INFO) << "[TextDbg]   FirstPass child[" << child.index
                  << "] PRE-MEASURE CACHE MISS: constraint(" << constraintMainPx
                  << ") < intrinsicMain(" << child.preMeasuredMainPx << ")";
      }
    } else if (child.hasPreMeasureCache) {
      DLOG(INFO) << "[TextDbg]   FirstPass child[" << child.index
                << "] PRE-MEASURE CACHE SKIP:"
                << " mainPx=" << child.preMeasuredMainPx
                << " hasPercentMain=" << child.hasPercentMainSize
                << " flexBasis=" << child.flexBasis;
    }

    if (!usedPreMeasureCache) {

    // Reuse parent constraint object for child measurement
    // (ArkUI_LayoutConstraint is opaque, cannot be stack-allocated)
    if (isHoriz) {
      OH_ArkUI_LayoutConstraint_SetMaxWidth(constraint,
          static_cast<int32_t>(availableMainSize));
      OH_ArkUI_LayoutConstraint_SetMinWidth(constraint, 0);
      OH_ArkUI_LayoutConstraint_SetMaxHeight(constraint,
          static_cast<int32_t>(availableCrossSize));
      OH_ArkUI_LayoutConstraint_SetMinHeight(constraint, 0);
    } else {
      OH_ArkUI_LayoutConstraint_SetMaxWidth(constraint,
          static_cast<int32_t>(availableCrossSize));
      OH_ArkUI_LayoutConstraint_SetMinWidth(constraint, 0);
      OH_ArkUI_LayoutConstraint_SetMaxHeight(constraint,
          static_cast<int32_t>(availableMainSize));
      OH_ArkUI_LayoutConstraint_SetMinHeight(constraint, 0);
    }

    // Resolve percent main-axis size to pixels.
    // Even though setWidthPercent was called on the ArkUI node, the custom
    // measurement needs explicit tight constraints for correctness.
    float resolvedPercentMainPx = -1.0f;
    if (child.hasPercentMainSize && child.percentMainValue > 0) {
      resolvedPercentMainPx = child.percentMainValue / 100.0f * availableMainSize;
      resolvedPercentMainPx = std::max(resolvedPercentMainPx, child.minMainSize);
      resolvedPercentMainPx = std::min(resolvedPercentMainPx, child.maxMainSize);
      // Set tight main-axis constraint (override the loose constraint above)
      float mainWithMargin = resolvedPercentMainPx + childMarginMain;
      if (isHoriz) {
        OH_ArkUI_LayoutConstraint_SetMaxWidth(constraint,
            static_cast<int32_t>(mainWithMargin));
        OH_ArkUI_LayoutConstraint_SetMinWidth(constraint,
            static_cast<int32_t>(mainWithMargin));
      } else {
        OH_ArkUI_LayoutConstraint_SetMaxHeight(constraint,
            static_cast<int32_t>(mainWithMargin));
        OH_ArkUI_LayoutConstraint_SetMinHeight(constraint,
            static_cast<int32_t>(mainWithMargin));
      }
    }

    // If child has explicit cross dimension, use tight constraint
    // so leaf children report correct cross size (Bug4 fix).
    // Add margin to compensate for ArkUI's automatic subtraction.
    if (child.explicitCrossSizePx > 0) {
      float crossWithMargin = child.explicitCrossSizePx + childMarginCross;
      if (isHoriz) {
        OH_ArkUI_LayoutConstraint_SetMaxHeight(constraint,
            static_cast<int32_t>(crossWithMargin));
        OH_ArkUI_LayoutConstraint_SetMinHeight(constraint,
            static_cast<int32_t>(crossWithMargin));
      } else {
        OH_ArkUI_LayoutConstraint_SetMaxWidth(constraint,
            static_cast<int32_t>(crossWithMargin));
        OH_ArkUI_LayoutConstraint_SetMinWidth(constraint,
            static_cast<int32_t>(crossWithMargin));
      }
    }

    // If flexBasis is set, use it as initial main size hint.
    // Add margin to compensate for ArkUI's automatic subtraction.
    if (child.flexBasis > 0) {
      float basis = std::min(child.flexBasis, availableMainSize);
      basis = std::max(basis, child.minMainSize);
      basis = std::min(basis, child.maxMainSize);
      float basisWithMargin = basis + childMarginMain;
      if (isHoriz) {
        OH_ArkUI_LayoutConstraint_SetMaxWidth(constraint,
            static_cast<int32_t>(basisWithMargin));
        OH_ArkUI_LayoutConstraint_SetMinWidth(constraint,
            static_cast<int32_t>(basisWithMargin));
      } else {
        OH_ArkUI_LayoutConstraint_SetMaxHeight(constraint,
            static_cast<int32_t>(basisWithMargin));
        OH_ArkUI_LayoutConstraint_SetMinHeight(constraint,
            static_cast<int32_t>(basisWithMargin));
      }
    }

    // Reset percent properties on child to prevent ArkUI from applying
    // widthPercent/heightPercent during measureNode (double-percentage).
    // The parent FlexMeasure handles percent resolution via FlexChildInfo.
    if (child.hasPercentMainSize) {
      nodeApi->resetAttribute(childHandle, isHoriz ? NODE_WIDTH_PERCENT : NODE_HEIGHT_PERCENT);
    }

    // Measure child
    nodeApi->measureNode(childHandle, constraint);
    ArkUI_IntSize measuredSize = nodeApi->getMeasuredSize(childHandle);

    float childWidth = static_cast<float>(measuredSize.width);
    float childHeight = static_cast<float>(measuredSize.height);

    if (isHoriz) {
      child.measuredMainSize = childWidth;
      child.measuredCrossSize = childHeight;
    } else {
      child.measuredMainSize = childHeight;
      child.measuredCrossSize = childWidth;
    }

    // If flexBasis > 0, override measured main size with basis
    if (child.flexBasis > 0) {
      float basis = child.flexBasis;
      basis = std::max(basis, child.minMainSize);
      basis = std::min(basis, child.maxMainSize);
      child.measuredMainSize = basis;
    }
    // Override main size with resolved percent if applicable
    if (resolvedPercentMainPx > 0) {
      child.measuredMainSize = resolvedPercentMainPx;
    }

    // Apply aspectRatio: derive cross size from resolved main size.
    // Yoga convention: aspectRatio = width / height.
    // For Row: main=width, cross=height → cross = main / ar
    // For Column: main=height, cross=width → cross = main * ar
    if (child.aspectRatio > 0 && child.measuredMainSize > 0) {
      float arCross = isHoriz
          ? child.measuredMainSize / child.aspectRatio
          : child.measuredMainSize * child.aspectRatio;
      child.measuredCrossSize = arCross;
    }

    child.finalMainSize = child.measuredMainSize;
    child.finalCrossSize = child.measuredCrossSize;

    DLOG(INFO) << "[FlexDbg]   FirstPass child[" << child.index << "] handle=" << reinterpret_cast<uintptr_t>(childHandle)
              << " measured=" << child.measuredMainSize << "x" << child.measuredCrossSize
              << " basis=" << child.flexBasis
              << " grow=" << child.flexGrow << " shrink=" << child.flexShrink
              << " explCross=" << child.explicitCrossSizePx
              << " hasExplCross=" << child.hasExplicitCrossSize
              << " hasPctMain=" << child.hasPercentMainSize
              << " resolvedPct=" << resolvedPercentMainPx
              << " ar=" << child.aspectRatio
              << " abs=" << child.isAbsolute;
    } // end if (!usedPreMeasureCache)

    ctx.allocatedMainSize += child.measuredMainSize + childMarginMain;
    float childCrossWithMargin = child.measuredCrossSize + childMarginCross;
    if (childCrossWithMargin > ctx.maxCrossSize) {
      ctx.maxCrossSize = childCrossWithMargin;
    }

    ctx.totalFlexGrow += child.flexGrow;
    ctx.totalFlexShrink += child.flexShrink;
  }

  // =====================================================================
  // WRAP MODE: Break children into lines, per-line grow/shrink/stretch
  // =====================================================================
  if (ctx.flexWrap != CustomFlexWrap::NoWrap) {
    // --- 1. Line Breaking ---
    ctx.wrapLines.clear();
    float lineMainAccum = 0.0f;
    int lineStart = 0;
    int lineFlexCount = 0;
    float lineMaxCross = 0.0f;

    for (int i = 0; i < childCount; i++) {
      auto& child = ctx.children[i];
      if (child.isAbsolute) continue;

      float cmMain = child.marginMainStartPx + child.marginMainEndPx;
      float cmCross = child.marginCrossStartPx + child.marginCrossEndPx;
      float childOuterMain = child.measuredMainSize + cmMain;
      float gapNeeded = (lineFlexCount > 0) ? mainGap : 0;

      // Check if adding this child exceeds available main size
      if (lineFlexCount > 0 &&
          lineMainAccum + gapNeeded + childOuterMain > availableMainSize + 0.5f) {
        // Finish current line
        FlexContainerContext::WrapLine wline;
        wline.startIndex = lineStart;
        wline.endIndex = i;
        wline.totalMainSize = lineMainAccum;
        wline.maxCrossSize = lineMaxCross;
        ctx.wrapLines.push_back(wline);

        // Start new line
        lineStart = i;
        lineMainAccum = childOuterMain;
        lineMaxCross = child.measuredCrossSize + cmCross;
        lineFlexCount = 1;
      } else {
        lineMainAccum += gapNeeded + childOuterMain;
        float crossWithMargin = child.measuredCrossSize + cmCross;
        if (crossWithMargin > lineMaxCross) lineMaxCross = crossWithMargin;
        lineFlexCount++;
      }
    }
    // Push last line
    if (lineFlexCount > 0) {
      FlexContainerContext::WrapLine wline;
      wline.startIndex = lineStart;
      wline.endIndex = childCount;
      wline.totalMainSize = lineMainAccum;
      wline.maxCrossSize = lineMaxCross;
      ctx.wrapLines.push_back(wline);
    }

    DLOG(INFO) << "[FlexDbg] WRAP lineBreaking: " << ctx.wrapLines.size() << " lines"
              << " availMain=" << availableMainSize;
    for (size_t li = 0; li < ctx.wrapLines.size(); li++) {
      auto& wl = ctx.wrapLines[li];
      DLOG(INFO) << "[FlexDbg]   line[" << li << "] start=" << wl.startIndex
                << " end=" << wl.endIndex << " totalMain=" << wl.totalMainSize
                << " maxCross=" << wl.maxCrossSize;
    }

    // --- 2. Per-line Grow/Shrink ---
    for (auto& wline : ctx.wrapLines) {
      int lineItems = 0;
      float lineGrow = 0, lineShrink = 0;
      for (int i = wline.startIndex; i < wline.endIndex; i++) {
        auto& ch = ctx.children[i];
        if (ch.isAbsolute) continue;
        lineItems++;
        lineGrow += ch.flexGrow;
        lineShrink += ch.flexShrink;
      }
      float lineGapSpace = (lineItems > 1)
          ? mainGap * static_cast<float>(lineItems - 1) : 0;
      float lineRemain = availableMainSize - wline.totalMainSize - lineGapSpace;

      if (GreatNotEqual(lineRemain, 0.0f) && !NearZero(lineGrow) && isMainAxisBounded) {
        float perFlex = lineRemain / lineGrow;
        for (int i = wline.startIndex; i < wline.endIndex; i++) {
          auto& ch = ctx.children[i];
          if (ch.isAbsolute || NearZero(ch.flexGrow)) continue;
          ch.finalMainSize = ch.measuredMainSize + ch.flexGrow * perFlex;
          ch.finalMainSize = std::min(ch.finalMainSize, ch.maxMainSize);
        }
      } else if (LessNotEqual(lineRemain, 0.0f) && !NearZero(lineShrink)) {
        float totalWeight = 0;
        for (int i = wline.startIndex; i < wline.endIndex; i++) {
          auto& ch = ctx.children[i];
          if (!ch.isAbsolute && !NearZero(ch.flexShrink))
            totalWeight += ch.measuredMainSize * ch.flexShrink;
        }
        if (!NearZero(totalWeight)) {
          float overflow = -lineRemain;
          for (int i = wline.startIndex; i < wline.endIndex; i++) {
            auto& ch = ctx.children[i];
            if (ch.isAbsolute || NearZero(ch.flexShrink)) continue;
            float w = ch.measuredMainSize * ch.flexShrink;
            float shrinkAmt = (w / totalWeight) * overflow;
            ch.finalMainSize = std::max(
                ch.measuredMainSize - shrinkAmt, ch.minMainSize);
          }
        }
      }
    }

    // --- 3. Per-line Stretch + recalculate maxCross ---
    for (auto& wline : ctx.wrapLines) {
      // Recalculate maxCross after grow/shrink (finalCrossSize may differ)
      wline.maxCrossSize = 0;
      for (int i = wline.startIndex; i < wline.endIndex; i++) {
        auto& child = ctx.children[i];
        if (child.isAbsolute) continue;
        float cmCross = child.marginCrossStartPx + child.marginCrossEndPx;
        float crossWithMargin = child.finalCrossSize + cmCross;
        if (crossWithMargin > wline.maxCrossSize)
          wline.maxCrossSize = crossWithMargin;
      }

      // Apply stretch for children without explicit cross size and
      // without aspectRatio (CSS: aspectRatio takes precedence over stretch)
      for (int i = wline.startIndex; i < wline.endIndex; i++) {
        auto& child = ctx.children[i];
        if (child.isAbsolute) continue;

        CustomAlignItems effectiveAlign =
            (child.alignSelf != CustomAlignItems::Auto)
                ? child.alignSelf : ctx.alignItems;

        if (effectiveAlign == CustomAlignItems::Stretch &&
            !child.hasExplicitCrossSize && child.aspectRatio <= 0) {
          child.finalCrossSize = wline.maxCrossSize
              - child.marginCrossStartPx - child.marginCrossEndPx;
        }
      }
    }

    // --- 4. Compute cross offsets and container size ---
    float crossGap = GetCrossAxisGap(ctx);
    float crossPadStartVal = isHoriz ? ctx.paddingTop : ctx.paddingLeft;
    float crossPadEndVal = isHoriz ? ctx.paddingBottom : ctx.paddingRight;
    float crossCursor = crossPadStartVal;

    if (ctx.flexWrap == CustomFlexWrap::Wrap) {
      for (size_t li = 0; li < ctx.wrapLines.size(); li++) {
        if (li > 0) crossCursor += crossGap;
        ctx.wrapLines[li].crossOffset = crossCursor;
        crossCursor += ctx.wrapLines[li].maxCrossSize;
      }
    } else {
      // WrapReverse: lines laid out in reverse cross direction
      // Compute total cross first, then assign offsets bottom-to-top
      float totalLinesCross = 0;
      for (size_t li = 0; li < ctx.wrapLines.size(); li++) {
        if (li > 0) totalLinesCross += crossGap;
        totalLinesCross += ctx.wrapLines[li].maxCrossSize;
      }
      crossCursor = crossPadStartVal + totalLinesCross;
      for (size_t li = 0; li < ctx.wrapLines.size(); li++) {
        crossCursor -= ctx.wrapLines[li].maxCrossSize;
        ctx.wrapLines[li].crossOffset = crossCursor;
        if (li + 1 < ctx.wrapLines.size()) crossCursor -= crossGap;
      }
      crossCursor = crossPadStartVal + totalLinesCross;
    }

    float totalCross = crossCursor + crossPadEndVal;

    float containerWidth, containerHeight;
    if (isHoriz) {
      containerWidth = std::max(availableMainSize + totalMainPad,
                                ctx.constraint.minWidth);
      containerWidth = std::min(containerWidth, ctx.constraint.maxWidth);
      containerHeight = std::max(totalCross, ctx.constraint.minHeight);
      containerHeight = std::min(containerHeight, ctx.constraint.maxHeight);
    } else {
      containerHeight = std::max(availableMainSize + totalMainPad,
                                 ctx.constraint.minHeight);
      containerHeight = std::min(containerHeight, ctx.constraint.maxHeight);
      containerWidth = std::max(totalCross, ctx.constraint.minWidth);
      containerWidth = std::min(containerWidth, ctx.constraint.maxWidth);
    }

    // --- 5. Set measured size and cache ---
    nodeApi->setMeasuredSize(
        containerHandle,
        static_cast<int32_t>(containerWidth),
        static_cast<int32_t>(containerHeight));

    ctx.cachedWidth = containerWidth;
    ctx.cachedHeight = containerHeight;
    ctx.lastConstraintHash = newHash;
    ctx.childrenDirty = false;

    ctx.cachedFinalSizes.resize(ctx.children.size());
    for (size_t i = 0; i < ctx.children.size(); i++) {
      ctx.cachedFinalSizes[i] = {
          ctx.children[i].finalMainSize,
          ctx.children[i].finalCrossSize};
    }
    for (auto& child : ctx.children) {
      child.isClamped = false;
    }

    // --- 5.5. Update children's ArkUI measured sizes ---
    // FlexMeasure First Pass called measureNode → child's onMeasure reported
    // its content-based size. After that, parent overrode child.measuredMainSize
    // (from percent resolution) and child.measuredCrossSize (from aspectRatio).
    // Per-line Grow/Shrink/Stretch may have further adjusted finalMainSize/
    // finalCrossSize. The child's ArkUI measured size is still the First Pass
    // value. We must update it so that layoutNode() renders at the correct size.
    for (auto& child : ctx.children) {
      if (child.isAbsolute) continue;
      auto childHandle = static_cast<ArkUI_NodeHandle>(child.nodeHandle);
      int32_t childW, childH;
      if (isHoriz) {
        childW = static_cast<int32_t>(child.finalMainSize);
        childH = static_cast<int32_t>(child.finalCrossSize);
      } else {
        childW = static_cast<int32_t>(child.finalCrossSize);
        childH = static_cast<int32_t>(child.finalMainSize);
      }
      nodeApi->setMeasuredSize(childHandle, childW, childH);
    }

    DLOG(INFO) << "[FlexDbg] FlexMeasure WRAP DONE handle="
              << reinterpret_cast<uintptr_t>(containerHandle)
              << " -> " << containerWidth << "x" << containerHeight
              << " lines=" << ctx.wrapLines.size()
              << " dir=" << (isHoriz ? "Row" : "Column");
    for (size_t di = 0; di < ctx.children.size(); di++) {
      auto& dc = ctx.children[di];
      if (dc.isAbsolute) continue;
      DLOG(INFO) << "[FlexDbg]   final child[" << di << "] main=" << dc.finalMainSize
                << " cross=" << dc.finalCrossSize;
    }
    return;  // Early return — skip NoWrap Second/Third Pass
  }
  // =====================================================================
  // END WRAP MODE
  // =====================================================================

  // === 2.5 Incremental measure optimization ===
  // After First Pass, all children have been measured via measureNode()
  // which detects any subtree/content changes. Compute a hash of the
  // First Pass results. If it matches the previous pass AND constraint
  // is the same, the Second/Third Pass would produce identical results,
  // so we can skip them and reuse cached final sizes.
  {
    size_t fpHash = 0;
    auto hf = [](float f) -> size_t { return std::hash<float>{}(f); };
    auto hi = [](int v) -> size_t { return std::hash<int>{}(v); };
    fpHash ^= hf(ctx.allocatedMainSize) + 0x9e3779b9 + (fpHash << 6) + (fpHash >> 2);
    fpHash ^= hf(ctx.maxCrossSize) + 0x9e3779b9 + (fpHash << 6) + (fpHash >> 2);
    fpHash ^= hf(ctx.totalFlexGrow) + 0x9e3779b9 + (fpHash << 6) + (fpHash >> 2);
    fpHash ^= hf(ctx.totalFlexShrink) + 0x9e3779b9 + (fpHash << 6) + (fpHash >> 2);
    // Include container alignItems (affects Third Pass stretch)
    fpHash ^= hi(static_cast<int>(ctx.alignItems)) + 0x9e3779b9 + (fpHash << 6) + (fpHash >> 2);
    for (const auto& c : ctx.children) {
      fpHash ^= hf(c.measuredMainSize) + 0x9e3779b9 + (fpHash << 6) + (fpHash >> 2);
      fpHash ^= hf(c.measuredCrossSize) + 0x9e3779b9 + (fpHash << 6) + (fpHash >> 2);
      // Per-child flex props (distribution depends on individual ratios, not just totals)
      fpHash ^= hf(c.flexGrow) + 0x9e3779b9 + (fpHash << 6) + (fpHash >> 2);
      fpHash ^= hf(c.flexShrink) + 0x9e3779b9 + (fpHash << 6) + (fpHash >> 2);
      fpHash ^= hf(c.minMainSize) + 0x9e3779b9 + (fpHash << 6) + (fpHash >> 2);
      fpHash ^= hf(c.maxMainSize) + 0x9e3779b9 + (fpHash << 6) + (fpHash >> 2);
      // Per-child cross axis props (affects Third Pass stretch)
      fpHash ^= hi(static_cast<int>(c.alignSelf)) + 0x9e3779b9 + (fpHash << 6) + (fpHash >> 2);
      fpHash ^= hi(c.hasExplicitCrossSize ? 1 : 0) + 0x9e3779b9 + (fpHash << 6) + (fpHash >> 2);
      fpHash ^= hi(c.isAbsolute ? 1 : 0) + 0x9e3779b9 + (fpHash << 6) + (fpHash >> 2);
    }

    if (fpHash == ctx.lastFirstPassHash &&
        newHash == ctx.lastConstraintHash &&
        ctx.cachedFinalSizes.size() == ctx.children.size()) {
      // Cache hit: restore final sizes from previous Grow/Shrink/Stretch pass
      for (size_t i = 0; i < ctx.children.size(); i++) {
        ctx.children[i].finalMainSize = ctx.cachedFinalSizes[i].finalMain;
        ctx.children[i].finalCrossSize = ctx.cachedFinalSizes[i].finalCross;
      }
      nodeApi->setMeasuredSize(
          containerHandle,
          static_cast<int32_t>(ctx.cachedWidth),
          static_cast<int32_t>(ctx.cachedHeight));
      // Update children's ArkUI measured sizes.
      // First Pass (above) called measureNode on all children, resetting
      // their ArkUI sizes to content-based values. Restore to final sizes.
      for (auto& child : ctx.children) {
        if (child.isAbsolute) continue;
        auto childHandle = static_cast<ArkUI_NodeHandle>(child.nodeHandle);
        int32_t childW, childH;
        if (isHoriz) {
          childW = static_cast<int32_t>(child.finalMainSize);
          childH = static_cast<int32_t>(child.finalCrossSize);
        } else {
          childW = static_cast<int32_t>(child.finalCrossSize);
          childH = static_cast<int32_t>(child.finalMainSize);
        }
        nodeApi->setMeasuredSize(childHandle, childW, childH);
      }
      // Reset clamped flags
      for (auto& child : ctx.children) {
        child.isClamped = false;
      }
      DLOG(INFO) << "[CustomFlexLayout] FlexMeasure incremental cache hit: "
                << ctx.cachedWidth << "x" << ctx.cachedHeight;
      return;
    }
    // Save hash for next comparison (final sizes updated after Third Pass)
    ctx.lastFirstPassHash = fpHash;
  }

  // === 3. Second Pass: Grow/Shrink distribution ===
  float remainSpace = availableMainSize - ctx.allocatedMainSize - totalGapSpace;

  DLOG(INFO) << "[FlexDbg] SecondPass: availMain=" << availableMainSize
            << " allocMain=" << ctx.allocatedMainSize
            << " totalGap=" << totalGapSpace
            << " remain=" << remainSpace
            << " totalGrow=" << ctx.totalFlexGrow
            << " totalShrink=" << ctx.totalFlexShrink;

  if (GreatNotEqual(remainSpace, 0.0f) &&
      !NearZero(ctx.totalFlexGrow) && isMainAxisBounded) {
    // --- Grow mode ---
    // Iterative clamping: distribute remaining space by flexGrow,
    // re-distribute if any child hits maxMainSize
    float spaceToDistribute = remainSpace;
    float activeGrow = ctx.totalFlexGrow;
    bool hasClamped = true;

    while (hasClamped && !NearZero(activeGrow) &&
           GreatNotEqual(spaceToDistribute, 0.0f)) {
      hasClamped = false;
      float spacePerFlex = spaceToDistribute / activeGrow;

      for (auto& child : ctx.children) {
        if (child.isAbsolute || child.isClamped ||
            NearZero(child.flexGrow)) continue;

        float growAmount = child.flexGrow * spacePerFlex;
        float newSize = child.measuredMainSize + growAmount;

        if (GreatNotEqual(newSize, child.maxMainSize)) {
          // Clamped at max
          child.finalMainSize = child.maxMainSize;
          child.isClamped = true;
          hasClamped = true;
          spaceToDistribute -= (child.maxMainSize - child.measuredMainSize);
          activeGrow -= child.flexGrow;
        } else {
          child.finalMainSize = newSize;
        }
      }
    }

    // Final pass for unclamped children
    if (!NearZero(activeGrow) && GreatNotEqual(spaceToDistribute, 0.0f)) {
      float spacePerFlex = spaceToDistribute / activeGrow;
      for (auto& child : ctx.children) {
        if (child.isAbsolute || child.isClamped ||
            NearZero(child.flexGrow)) continue;
        child.finalMainSize = child.measuredMainSize +
            child.flexGrow * spacePerFlex;
      }
    }
  } else if (LessNotEqual(remainSpace, 0.0f) &&
             !NearZero(ctx.totalFlexShrink)) {
    // --- Shrink mode (weighted shrink) ---
    // weight = measuredMainSize * flexShrink
    float overflow = -remainSpace;
    float totalWeightedShrink = 0.0f;

    for (auto& child : ctx.children) {
      if (child.isAbsolute) continue;
      if (!NearZero(child.flexShrink)) {
        totalWeightedShrink += child.measuredMainSize * child.flexShrink;
      }
    }

    // Iterative clamping for min size
    float spaceToReclaim = overflow;
    float activeWeightedShrink = totalWeightedShrink;
    bool hasClamped = true;

    while (hasClamped && !NearZero(activeWeightedShrink) &&
           GreatNotEqual(spaceToReclaim, 0.0f)) {
      hasClamped = false;

      for (auto& child : ctx.children) {
        if (child.isAbsolute || child.isClamped ||
            NearZero(child.flexShrink)) continue;

        float weight = child.measuredMainSize * child.flexShrink;
        float shrinkAmount =
            (weight / activeWeightedShrink) * spaceToReclaim;
        float newSize = child.measuredMainSize - shrinkAmount;

        if (LessNotEqual(newSize, child.minMainSize)) {
          // Clamped at min
          child.finalMainSize = child.minMainSize;
          child.isClamped = true;
          hasClamped = true;
          spaceToReclaim -=
              (child.measuredMainSize - child.minMainSize);
          activeWeightedShrink -= weight;
        } else {
          child.finalMainSize = newSize;
        }
      }
    }

    // Final pass for unclamped children
    if (!NearZero(activeWeightedShrink) &&
        GreatNotEqual(spaceToReclaim, 0.0f)) {
      for (auto& child : ctx.children) {
        if (child.isAbsolute || child.isClamped ||
            NearZero(child.flexShrink)) continue;
        float weight = child.measuredMainSize * child.flexShrink;
        float shrinkAmount =
            (weight / activeWeightedShrink) * spaceToReclaim;
        child.finalMainSize = child.measuredMainSize - shrinkAmount;
        if (child.finalMainSize < child.minMainSize) {
          child.finalMainSize = child.minMainSize;
        }
      }
    }
  }

  // === 4. Third Pass: re-measure children whose size changed ===
  // Also handle stretch on cross axis
  ctx.maxCrossSize = 0.0f;  // Recalculate after potential cross-axis stretch

  for (auto& child : ctx.children) {
    auto childHandle = static_cast<ArkUI_NodeHandle>(child.nodeHandle);

    // Skip absolute children in Third Pass (not part of flex flow)
    if (child.isAbsolute) continue;

    // Handle alignItems: Stretch on cross axis
    // In CSS Flex, stretch only applies when the child has no explicit
    // cross dimension set (e.g., no explicit height in Row direction)
    // AND no aspectRatio (CSS: aspectRatio takes precedence over stretch).
    CustomAlignItems effectiveAlign =
        (child.alignSelf != CustomAlignItems::Auto)
            ? child.alignSelf
            : ctx.alignItems;
    if (effectiveAlign == CustomAlignItems::Stretch &&
        !child.hasExplicitCrossSize && child.aspectRatio <= 0) {
      // Stretch fills available cross minus child margin
      child.finalCrossSize = availableCrossSize
          - child.marginCrossStartPx - child.marginCrossEndPx;
    }

    bool mainChanged = !NearEqual(child.finalMainSize, child.measuredMainSize);
    bool crossChanged = (effectiveAlign == CustomAlignItems::Stretch &&
        !NearEqual(child.finalCrossSize, child.measuredCrossSize));

    if (mainChanged || crossChanged) {
      DLOG(INFO) << "[FlexDbg]   ThirdPass child[" << child.index << "] RE-MEASURE"
                << " mainChanged=" << mainChanged << " crossChanged=" << crossChanged
                << " finalMain=" << child.finalMainSize << " measMain=" << child.measuredMainSize
                << " finalCross=" << child.finalCrossSize << " measCross=" << child.measuredCrossSize
                << " effectAlign=" << static_cast<int>(effectiveAlign);
      // Re-measure with updated constraint (reuse parent constraint object)
      // Add margin to compensate for ArkUI's automatic subtraction
      float cmMain = child.marginMainStartPx + child.marginMainEndPx;
      float cmCross = child.marginCrossStartPx + child.marginCrossEndPx;
      float constraintMain = child.finalMainSize + cmMain;
      float constraintCross = crossChanged
          ? (child.finalCrossSize + cmCross)
          : (child.measuredCrossSize + cmCross);

      // For cross axis: if stretching, set both min and max to force
      // the child to the target cross size
      int32_t crossMin = crossChanged
          ? static_cast<int32_t>(constraintCross) : 0;

      if (isHoriz) {
        OH_ArkUI_LayoutConstraint_SetMaxWidth(constraint,
            static_cast<int32_t>(constraintMain));
        OH_ArkUI_LayoutConstraint_SetMinWidth(constraint,
            static_cast<int32_t>(constraintMain));
        OH_ArkUI_LayoutConstraint_SetMaxHeight(constraint,
            static_cast<int32_t>(constraintCross));
        OH_ArkUI_LayoutConstraint_SetMinHeight(constraint, crossMin);
      } else {
        OH_ArkUI_LayoutConstraint_SetMaxWidth(constraint,
            static_cast<int32_t>(constraintCross));
        OH_ArkUI_LayoutConstraint_SetMinWidth(constraint, crossMin);
        OH_ArkUI_LayoutConstraint_SetMaxHeight(constraint,
            static_cast<int32_t>(constraintMain));
        OH_ArkUI_LayoutConstraint_SetMinHeight(constraint,
            static_cast<int32_t>(constraintMain));
      }

      nodeApi->measureNode(childHandle, constraint);
      ArkUI_IntSize remeasured = nodeApi->getMeasuredSize(childHandle);

      if (isHoriz) {
        child.finalMainSize = static_cast<float>(remeasured.width);
        child.finalCrossSize = static_cast<float>(remeasured.height);
      } else {
        child.finalMainSize = static_cast<float>(remeasured.height);
        child.finalCrossSize = static_cast<float>(remeasured.width);
      }
    }

    float childCrossPlusMargin = child.finalCrossSize
        + child.marginCrossStartPx + child.marginCrossEndPx;
    if (childCrossPlusMargin > ctx.maxCrossSize) {
      ctx.maxCrossSize = childCrossPlusMargin;
    }
  }

  // === 4.5. Update children's ArkUI measured sizes (NoWrap) ===
  // Same reason as Wrap Mode: if parent overrode child.measuredMainSize
  // (percent resolution) or child.measuredCrossSize (aspectRatio) in
  // First Pass, the child's ArkUI measured size is stale. Third Pass
  // only re-measures children where finalMainSize != measuredMainSize
  // OR stretch changed cross, but after the override both are equal.
  // Directly set ArkUI measured size to ensure layoutNode renders correctly.
  for (auto& child : ctx.children) {
    if (child.isAbsolute) continue;
    auto childHandle = static_cast<ArkUI_NodeHandle>(child.nodeHandle);
    int32_t childW, childH;
    if (isHoriz) {
      childW = static_cast<int32_t>(child.finalMainSize);
      childH = static_cast<int32_t>(child.finalCrossSize);
    } else {
      childW = static_cast<int32_t>(child.finalCrossSize);
      childH = static_cast<int32_t>(child.finalMainSize);
    }
    nodeApi->setMeasuredSize(childHandle, childW, childH);
  }

  // === 5. Compute container size ===
  float totalMainSize = totalMainPad + totalGapSpace;
  for (auto& child : ctx.children) {
    if (child.isAbsolute) continue;  // Absolute children don't contribute
    totalMainSize += child.finalMainSize
        + child.marginMainStartPx + child.marginMainEndPx;
  }

  float totalCrossSize = ctx.maxCrossSize + totalCrossPad;

  // Clamp to constraint
  float containerWidth, containerHeight;
  if (isHoriz) {
    containerWidth = std::max(totalMainSize, ctx.constraint.minWidth);
    containerWidth = std::min(containerWidth, ctx.constraint.maxWidth);
    containerHeight = std::max(totalCrossSize, ctx.constraint.minHeight);
    containerHeight = std::min(containerHeight, ctx.constraint.maxHeight);
  } else {
    containerHeight = std::max(totalMainSize, ctx.constraint.minHeight);
    containerHeight = std::min(containerHeight, ctx.constraint.maxHeight);
    containerWidth = std::max(totalCrossSize, ctx.constraint.minWidth);
    containerWidth = std::min(containerWidth, ctx.constraint.maxWidth);
  }

  // === 6. Set measured size and update cache ===
  nodeApi->setMeasuredSize(
      containerHandle,
      static_cast<int32_t>(containerWidth),
      static_cast<int32_t>(containerHeight));

  ctx.cachedWidth = containerWidth;
  ctx.cachedHeight = containerHeight;
  ctx.lastConstraintHash = newHash;
  ctx.childrenDirty = false;

  // Cache per-child final sizes for incremental optimization
  ctx.cachedFinalSizes.resize(ctx.children.size());
  for (size_t i = 0; i < ctx.children.size(); i++) {
    ctx.cachedFinalSizes[i] = {
        ctx.children[i].finalMainSize,
        ctx.children[i].finalCrossSize};
  }

  // Reset clamped flags for next measure pass
  for (auto& child : ctx.children) {
    child.isClamped = false;
  }

  DLOG(INFO) << "[FlexDbg] FlexMeasure DONE handle=" << reinterpret_cast<uintptr_t>(containerHandle)
            << " -> " << containerWidth << "x" << containerHeight
            << " children=" << childCount
            << " dir=" << (isHoriz ? "Row" : "Column")
            << " remain=" << remainSpace
            << " maxCross=" << ctx.maxCrossSize;
  for (size_t di = 0; di < ctx.children.size(); di++) {
    auto& dc = ctx.children[di];
    if (dc.isAbsolute) continue;
    DLOG(INFO) << "[FlexDbg]   final child[" << di << "] main=" << dc.finalMainSize
              << " cross=" << dc.finalCrossSize;
  }
}

// ============================================================================
// FlexLayout — Place children (PlaceChildren)
// Reference: flex_layout_algorithm.cpp PlaceChildren
// ============================================================================

void FlexLayout(
    FlexContainerContext& ctx,
    ArkUI_NativeNodeAPI_1* nodeApi,
    ArkUI_NodeHandle containerHandle) {
  int childCount = static_cast<int>(ctx.children.size());
  if (childCount == 0) return;

  bool isHoriz = IsHorizontal(ctx.flexDirection);
  bool isStartDir = IsStartTopLeft(ctx.flexDirection);

  float mainPadStart = isHoriz ? ctx.paddingLeft : ctx.paddingTop;
  float mainPadEnd = isHoriz ? ctx.paddingRight : ctx.paddingBottom;
  float crossPadStart = isHoriz ? ctx.paddingTop : ctx.paddingLeft;

  float mainGap = GetMainAxisGap(ctx);

  // Get container measured size
  ArkUI_IntSize containerSize = nodeApi->getMeasuredSize(containerHandle);
  float containerMainSize, containerCrossSize;
  if (isHoriz) {
    containerMainSize = static_cast<float>(containerSize.width);
    containerCrossSize = static_cast<float>(containerSize.height);
  } else {
    containerMainSize = static_cast<float>(containerSize.height);
    containerCrossSize = static_cast<float>(containerSize.width);
  }

  // =====================================================================
  // WRAP MODE LAYOUT: position children per-line
  // =====================================================================
  if (ctx.flexWrap != CustomFlexWrap::NoWrap && !ctx.wrapLines.empty()) {
    float innerMainSize = containerMainSize - mainPadStart - mainPadEnd;

    DLOG(INFO) << "[FlexDbg] FlexLayout WRAP START handle="
              << reinterpret_cast<uintptr_t>(containerHandle)
              << " container=" << containerMainSize << "x" << containerCrossSize
              << " lines=" << ctx.wrapLines.size();

    for (size_t li = 0; li < ctx.wrapLines.size(); li++) {
      auto& wline = ctx.wrapLines[li];

      // Count flex items and compute total main in this line
      int lineItems = 0;
      float lineTotalMain = 0;
      for (int i = wline.startIndex; i < wline.endIndex; i++) {
        auto& ch = ctx.children[i];
        if (ch.isAbsolute) continue;
        lineTotalMain += ch.finalMainSize
            + ch.marginMainStartPx + ch.marginMainEndPx;
        lineItems++;
      }
      float lineGapSpace = (lineItems > 1)
          ? mainGap * static_cast<float>(lineItems - 1) : 0;
      float lineRemain = innerMainSize - lineTotalMain - lineGapSpace;

      // JustifyContent spacing for this line
      float lineFront = 0, lineBetween = 0;
      CalculateSpace(ctx.justifyContent, lineRemain, lineItems,
                     lineFront, lineBetween);

      // Start position on main axis
      float childMainPos;
      if (isStartDir) {
        childMainPos = mainPadStart + lineFront;
      } else {
        childMainPos = containerMainSize - mainPadEnd - lineFront;
      }

      for (int i = wline.startIndex; i < wline.endIndex; i++) {
        auto& child = ctx.children[i];
        auto childHandle = static_cast<ArkUI_NodeHandle>(child.nodeHandle);

        if (child.isAbsolute) {
          nodeApi->layoutNode(childHandle, 0, 0);
          continue;
        }

        // Cross position: align within line's cross space
        float childMarginCross =
            child.marginCrossStartPx + child.marginCrossEndPx;
        float lineCrossSpace = wline.maxCrossSize - childMarginCross;
        float childCrossPos = wline.crossOffset +
            CalculateCrossPos(child, lineCrossSpace, ctx.alignItems);

        int32_t x, y;
        if (isHoriz) {
          if (isStartDir) {
            x = static_cast<int32_t>(childMainPos);
          } else {
            x = static_cast<int32_t>(childMainPos - child.finalMainSize);
          }
          y = static_cast<int32_t>(childCrossPos);
        } else {
          x = static_cast<int32_t>(childCrossPos);
          if (isStartDir) {
            y = static_cast<int32_t>(childMainPos);
          } else {
            y = static_cast<int32_t>(childMainPos - child.finalMainSize);
          }
        }

        DLOG(INFO) << "[FlexDbg]   wrap layout line[" << li << "] child["
                  << i << "] pos=(" << x << "," << y << ") size="
                  << child.finalMainSize << "x" << child.finalCrossSize;

        nodeApi->layoutNode(childHandle, x, y);
        child.layoutXPx = static_cast<float>(x);
        child.layoutYPx = static_cast<float>(y);

        // Advance main axis position
        float childOuterMain = child.finalMainSize
            + child.marginMainStartPx + child.marginMainEndPx;
        if (isStartDir) {
          childMainPos += childOuterMain + mainGap + lineBetween;
        } else {
          childMainPos -= childOuterMain + mainGap + lineBetween;
        }
      }
    }

    DLOG(INFO) << "[FlexDbg] FlexLayout WRAP DONE lines="
              << ctx.wrapLines.size()
              << " containerSize=" << containerMainSize << "x" << containerCrossSize;
    return;  // Early return - skip NoWrap layout
  }
  // =====================================================================
  // END WRAP MODE LAYOUT
  // =====================================================================

  // Total children main size (non-absolute only, including margin)
  float totalChildrenMain = 0.0f;
  int flexChildCount = 0;
  for (auto& child : ctx.children) {
    if (child.isAbsolute) continue;
    totalChildrenMain += child.finalMainSize
        + child.marginMainStartPx + child.marginMainEndPx;
    flexChildCount++;
  }
  float totalGapSpace = (flexChildCount > 1)
      ? mainGap * static_cast<float>(flexChildCount - 1)
      : 0.0f;

  // Inner container size (excluding padding)
  float innerMainSize = containerMainSize - mainPadStart - mainPadEnd;
  float innerCrossSize = containerCrossSize - crossPadStart -
      (isHoriz ? ctx.paddingBottom : ctx.paddingRight);

  float remainMainSpace = innerMainSize - totalChildrenMain - totalGapSpace;

  // Calculate justifyContent spacing
  float frontSpace = 0.0f;
  float betweenSpace = 0.0f;
  CalculateSpace(
      ctx.justifyContent, remainMainSpace, flexChildCount,
      frontSpace, betweenSpace);

  // Place children
  float childMainPos;
  if (isStartDir) {
    // Normal direction: start from padding start
    childMainPos = mainPadStart + frontSpace;
  } else {
    // Reverse direction: start from the end
    childMainPos = containerMainSize - mainPadEnd - frontSpace;
  }

  DLOG(INFO) << "[FlexDbg] FlexLayout START handle=" << reinterpret_cast<uintptr_t>(containerHandle)
            << " container=" << containerMainSize << "x" << containerCrossSize
            << " inner=" << innerMainSize << "x" << innerCrossSize
            << " front=" << frontSpace << " between=" << betweenSpace
            << " gap=" << mainGap << " remain=" << remainMainSpace;

  for (int i = 0; i < childCount; i++) {
    auto& child = ctx.children[i];
    auto childHandle = static_cast<ArkUI_NodeHandle>(child.nodeHandle);

    // Skip absolute children: their position comes from setLayoutRect.
    // Call layoutNode(0,0) as placeholder; setLayoutRect will override.
    if (child.isAbsolute) {
      nodeApi->layoutNode(childHandle, 0, 0);
      DLOG(INFO) << "[FlexDbg]   layout child[" << i << "] ABSOLUTE -> (0,0)";
      continue;
    }

    // Calculate cross axis position (accounting for child margin)
    // ArkUI's layoutNode automatically applies margin offset, so we only
    // subtract margin from available space for alignment calculation.
    float childMarginCross = child.marginCrossStartPx + child.marginCrossEndPx;
    float childCrossPos = crossPadStart +
        CalculateCrossPos(child, innerCrossSize - childMarginCross, ctx.alignItems);

    // Map to x, y based on direction
    // NOTE: Do NOT add marginMainStart/marginCrossStart here —
    // ArkUI's layoutNode automatically applies margin offset.
    int32_t x, y;
    if (isHoriz) {
      if (isStartDir) {
        x = static_cast<int32_t>(childMainPos);
      } else {
        x = static_cast<int32_t>(childMainPos - child.finalMainSize);
      }
      y = static_cast<int32_t>(childCrossPos);
    } else {
      x = static_cast<int32_t>(childCrossPos);
      if (isStartDir) {
        y = static_cast<int32_t>(childMainPos);
      } else {
        y = static_cast<int32_t>(childMainPos - child.finalMainSize);
      }
    }

    DLOG(INFO) << "[FlexDbg]   layout child[" << i << "] pos=(" << x << "," << y << ")"
              << " size=" << child.finalMainSize << "x" << child.finalCrossSize
              << " mainPos=" << childMainPos << " crossPos=" << childCrossPos;

    // Place the child
    nodeApi->layoutNode(childHandle, x, y);

    // Save final position for touch hit-testing (origin update)
    child.layoutXPx = static_cast<float>(x);
    child.layoutYPx = static_cast<float>(y);

    // Advance main axis position (size + margin + gap + justifyContent spacing)
    float childOuterMain = child.finalMainSize
        + child.marginMainStartPx + child.marginMainEndPx;
    if (isStartDir) {
      childMainPos += childOuterMain + mainGap + betweenSpace;
    } else {
      childMainPos -= childOuterMain + mainGap + betweenSpace;
    }
  }

  DLOG(INFO) << "[FlexDbg] FlexLayout DONE children=" << childCount
            << " containerSize=" << containerMainSize << "x" << containerCrossSize;
}

} // namespace rnoh

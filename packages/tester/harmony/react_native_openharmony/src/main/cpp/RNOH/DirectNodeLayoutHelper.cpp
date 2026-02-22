/**
 * Copyright (c) 2024 Huawei Technologies Co., Ltd.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include "DirectNodeLayoutHelper.h"
#include <glog/logging.h>

namespace rnoh {

using namespace facebook::react;
using namespace facebook::yoga;

facebook::react::LayoutMetrics DirectNodeLayoutHelper::calculateLayoutMetrics(
    const ViewProps& props,
    Size parentSize) {
  LayoutMetrics layoutMetrics;
  layoutMetrics.displayType = DisplayType::Flex;
  layoutMetrics.pointScaleFactor = 1.0f;  // TODO: 从系统获取
  
  const auto& yogaStyle = props.yogaStyle;
  
  // 1. 计算尺寸
  float width = 0.0f;
  float height = 0.0f;
  
  auto widthDim = yogaStyle.dimension(Dimension::Width);
  width = getDimensionValue(widthDim, parentSize.width, 0.0f);
  
  auto heightDim = yogaStyle.dimension(Dimension::Height);
  height = getDimensionValue(heightDim, parentSize.height, 0.0f);
  
  // 如果有 flex: 1 且没有明确尺寸，使用父容器尺寸
  auto flexGrow = yogaStyle.flexGrow();
  if (flexGrow.isDefined() && flexGrow.unwrap() > 0) {
    auto flexDirection = yogaStyle.flexDirection();
    if (width == 0.0f && 
        (flexDirection == FlexDirection::Row || flexDirection == FlexDirection::RowReverse)) {
      width = parentSize.width;
    }
    if (height == 0.0f &&
        (flexDirection == FlexDirection::Column || flexDirection == FlexDirection::ColumnReverse)) {
      height = parentSize.height;
    }
  }
  
  layoutMetrics.frame.size = {width, height};
  
  // 2. 计算位置
  float left = 0.0f;
  float top = 0.0f;
  
  auto positionType = yogaStyle.positionType();

  if (positionType == facebook::yoga::PositionType::Absolute) {
    auto leftPos = yogaStyle.position(Edge::Left);
    auto topPos = yogaStyle.position(Edge::Top);
    auto rightPos = yogaStyle.position(Edge::Right);
    auto bottomPos = yogaStyle.position(Edge::Bottom);

    if (leftPos.unit() == Unit::Point && leftPos.value().isDefined()) {
      left = leftPos.value().unwrap();
    } else if (rightPos.unit() == Unit::Point && rightPos.value().isDefined()) {
      left = parentSize.width - width - rightPos.value().unwrap();
    }
    
    if (topPos.unit() == Unit::Point && topPos.value().isDefined()) {
      top = topPos.value().unwrap();
    } else if (bottomPos.unit() == Unit::Point && bottomPos.value().isDefined()) {
      top = parentSize.height - height - bottomPos.value().unwrap();
    }
  }

  layoutMetrics.frame.origin = {left, top};
  
  return layoutMetrics;
}

bool DirectNodeLayoutHelper::hasExplicitSize(const facebook::react::ViewProps& props) {
  const auto& yogaStyle = props.yogaStyle;

  // 检查宽度是否明确指定
  auto widthDim = yogaStyle.dimension(Dimension::Width);
  bool hasExplicitWidth = (widthDim.unit() == Unit::Point || widthDim.unit() == Unit::Percent)
                          && widthDim.value().isDefined();

  // 检查高度是否明确指定
  auto heightDim = yogaStyle.dimension(Dimension::Height);
  bool hasExplicitHeight = (heightDim.unit() == Unit::Point || heightDim.unit() == Unit::Percent)
                           && heightDim.value().isDefined();

  // 检查是否有 flex 相关属性（flex: 1 等会让组件填充父容器）
  auto flexGrow = yogaStyle.flexGrow();
  auto flex = yogaStyle.flex();
  bool hasFlexGrow = flexGrow.isDefined() && flexGrow.unwrap() > 0;
  bool hasFlex = flex.isDefined() && flex.unwrap() > 0;

  // 检查是否是绝对定位（绝对定位需要明确尺寸或通过 left/right/top/bottom 推断）
  bool isAbsolute = (yogaStyle.positionType() == facebook::yoga::PositionType::Absolute);

  // 如果宽度和高度都明确指定，返回 true
  if (hasExplicitWidth && hasExplicitHeight) {
    return true;
  }

  // 如果有 flex 属性，认为是明确的（会填充父容器）
  // if (hasFlexGrow || hasFlex) {
  //   return true;
  // }

  // 如果是绝对定位，检查是否可以从 position 属性推断尺寸
  if (isAbsolute) {
    auto leftPos = yogaStyle.position(Edge::Left);
    auto rightPos = yogaStyle.position(Edge::Right);
    auto topPos = yogaStyle.position(Edge::Top);
    auto bottomPos = yogaStyle.position(Edge::Bottom);

    bool hasLeftRight = (leftPos.unit() == Unit::Point && leftPos.value().isDefined())
                        && (rightPos.unit() == Unit::Point && rightPos.value().isDefined());
    bool hasTopBottom = (topPos.unit() == Unit::Point && topPos.value().isDefined())
                        && (bottomPos.unit() == Unit::Point && bottomPos.value().isDefined());

    // 如果可以从 left+right 或 top+bottom 推断尺寸，也认为是明确的
    if ((hasExplicitWidth || hasLeftRight) && (hasExplicitHeight || hasTopBottom)) {
      return true;
    }
  }

  // 其他情况，没有明确指定尺寸
  return false;
}

void DirectNodeLayoutHelper::applyFlexItemPropertiesToNode(
    ArkUINode& node,
    const ViewProps& props,
    bool isCustomNode) {
  // [方案变更] CustomNode 方案：Flex 子项属性（flexGrow/flexShrink/flexBasis/alignSelf）
  // 由自实现算法直接从 yogaStyle 读取，不需要设置到 ArkUI 节点上。
  // 这些属性是 ARKUI_NODE_FLEX 子节点特有的，对 CustomNode 子节点无效。
  if (isCustomNode) {
    return;
  }

  // === 原 FlexNode 子项属性设置逻辑（保留，不删除）===
  const auto& yogaStyle = props.yogaStyle;

  // ========== 子项属性 (Item Properties) ==========
  // 这些属性控制节点作为子项在父容器中的布局行为

  // 1. FlexGrow
  auto flexGrow = yogaStyle.flexGrow();
  if (flexGrow.isDefined() && flexGrow.unwrap() > 0) {
    float growValue = flexGrow.unwrap();
    node.setFlexGrow(growValue);
  }

  // 2. FlexShrink
  // 关键修复：RN/Yoga 默认 flexShrink=0（不收缩），但 ArkUI/CSS 默认 flexShrink=1（收缩）
  // 如果不显式设置为 0，当内容溢出父容器时，ArkUI 会自动收缩子节点高度到 0
  // 这就是叶子节点 FlexNode 高度变为 0 的根因
  auto flexShrink = yogaStyle.flexShrink();
  if (flexShrink.isDefined()) {
    float shrinkValue = flexShrink.unwrap();
    node.setFlexShrink(shrinkValue);
  } else {
    // RN 默认 flexShrink=0，必须显式设置以覆盖 ArkUI 的 CSS 默认值 1
    node.setFlexShrink(0.0f);
  }

  // 3. FlexBasis
  auto flexBasis = yogaStyle.flexBasis();
  if (flexBasis.unit() == Unit::Point && flexBasis.value().isDefined()) {
    float basisValue = flexBasis.value().unwrap();
    node.setFlexBasis(basisValue);
  }

  // 4. AlignSelf
  auto alignSelf = yogaStyle.alignSelf();
  if (alignSelf != Align::Auto) {
    int32_t arkAlignSelf = convertAlignSelf(alignSelf);
    node.setAlignSelf(arkAlignSelf);
  } else {
    // Fix: ArkUI STRETCH 与 Yoga/CSS Flexbox 行为差异
    // Yoga: alignItems:stretch 只拉伸没有明确交叉轴尺寸的子节点
    //       如果子节点有 width:60，stretch 不会覆盖它
    // ArkUI: STRETCH 无条件拉伸，覆盖子节点的显式尺寸
    // 修复策略：当子节点有显式尺寸且 alignSelf=Auto 时，
    //          设置 alignSelf=START 防止父容器 STRETCH 覆盖显式尺寸
    auto widthDim = yogaStyle.dimension(facebook::yoga::Dimension::Width);
    auto heightDim = yogaStyle.dimension(facebook::yoga::Dimension::Height);
    bool hasExplicitWidth = widthDim.unit() == facebook::yoga::Unit::Point &&
        widthDim.value().isDefined() && widthDim.value().unwrap() > 0;
    bool hasExplicitHeight = heightDim.unit() == facebook::yoga::Unit::Point &&
        heightDim.value().isDefined() && heightDim.value().unwrap() > 0;

    if (hasExplicitWidth || hasExplicitHeight) {
      node.setAlignSelf(1);  // ARKUI_ITEM_ALIGNMENT_START
    }
  }
}

void DirectNodeLayoutHelper::applyFlexContainerPropertiesToNode(
    ArkUINode& node,
    const ViewProps& props,
    bool isCustomNode) {
  const auto& yogaStyle = props.yogaStyle;

  auto justifyContent = yogaStyle.justifyContent();
  auto alignItems = yogaStyle.alignItems();

  // O4 fast path: default alignment (justifyContent=FlexStart +
  // alignItems=Stretch/Auto/FlexStart). stackAlign = 0 (TOP_START).
  // Skip flexDirection read + isColumn computation + full if/else block.
  bool isDefaultAlign = (justifyContent == Justify::FlexStart &&
                          alignItems != Align::Center &&
                          alignItems != Align::FlexEnd);

  if (isDefaultAlign) {
    node.setStackAlignment(0);  // cached, no-op if already 0
    if (isCustomNode) {
      return;
    }
    // Non-CustomNode: fall through to set container props below
  } else {
    // Compute non-default stackAlign
    int32_t stackAlign = 0;
    auto flexDirection = yogaStyle.flexDirection();
    bool isColumn = (flexDirection == FlexDirection::Column ||
                     flexDirection == FlexDirection::ColumnReverse);

    if (isColumn) {
      int verticalAlign = 0;
      int horizontalAlign = 0;
      if (justifyContent == Justify::Center) verticalAlign = 1;
      else if (justifyContent == Justify::FlexEnd) verticalAlign = 2;
      if (alignItems == Align::Center) horizontalAlign = 1;
      else if (alignItems == Align::FlexEnd) horizontalAlign = 2;
      stackAlign = verticalAlign * 3 + horizontalAlign;
    } else {
      int verticalAlign = 0;
      int horizontalAlign = 0;
      if (justifyContent == Justify::Center) horizontalAlign = 1;
      else if (justifyContent == Justify::FlexEnd) horizontalAlign = 2;
      if (alignItems == Align::Center) verticalAlign = 1;
      else if (alignItems == Align::FlexEnd) verticalAlign = 2;
      stackAlign = verticalAlign * 3 + horizontalAlign;
    }

    node.setStackAlignment(stackAlign);

    if (isCustomNode) {
      return;
    }
  }

  // === 原 FlexNode 容器属性设置逻辑（保留，不删除）===
  auto flexDirection = yogaStyle.flexDirection();

  // 2. JustifyContent (应用到 Container)
  if (justifyContent != Justify::FlexStart) {
    int32_t arkJustifyContent = convertJustifyContent(justifyContent);
    node.setJustifyContent(arkJustifyContent);
  }

  // 3. AlignItems (应用到 Container)
  if (alignItems != Align::Stretch && alignItems != Align::Auto) {
    int32_t arkAlignItems = convertAlignItems(alignItems);
    node.setAlignItems(arkAlignItems);
  }

  // 4. FlexDirection (应用到 Container)
  if (flexDirection != FlexDirection::Column) {
    int32_t arkFlexDirection = convertFlexDirection(flexDirection);
    node.setFlexDirection(arkFlexDirection);
  }

  // 5. FlexWrap (应用到 Container)
  auto flexWrap = yogaStyle.flexWrap();
  if (flexWrap != Wrap::NoWrap) {
    int32_t arkFlexWrap = convertFlexWrap(flexWrap);
    node.setFlexWrap(arkFlexWrap);
  }

  // 6. AlignContent (应用到多行 Flex Container)
  auto alignContent = yogaStyle.alignContent();
  if (alignContent != Align::FlexStart && alignContent != Align::Auto) {
    int32_t arkAlignContent = convertAlignContent(alignContent);
    node.setAlignContent(arkAlignContent);
  }
}

void DirectNodeLayoutHelper::applyMarginToNode(
    ArkUINode& node,
    const ViewProps& props) {
  const auto& yogaStyle = props.yogaStyle;

  // O3 fast path: check if any margin is defined at all.
  // Most nodes have no margin. Quick unit checks (~7 int comparisons)
  // avoid 4x getEdgeValue calls (~12 yogaStyle reads + 4 lambda evals).
  {
    auto allM = yogaStyle.margin(Edge::All);
    if (allM.unit() == Unit::Undefined) {
      auto hM = yogaStyle.margin(Edge::Horizontal);
      auto vM = yogaStyle.margin(Edge::Vertical);
      if (hM.unit() == Unit::Undefined && vM.unit() == Unit::Undefined) {
        auto tM = yogaStyle.margin(Edge::Top);
        auto rM = yogaStyle.margin(Edge::Right);
        auto bM = yogaStyle.margin(Edge::Bottom);
        auto lM = yogaStyle.margin(Edge::Left);
        if (tM.unit() == Unit::Undefined && rM.unit() == Unit::Undefined &&
            bM.unit() == Unit::Undefined && lM.unit() == Unit::Undefined) {
          return;  // No margin defined at all
        }
      }
    }
  }

  // Slow path: resolve each edge value
  float marginTop = getEdgeValue(yogaStyle, Edge::Top, true);
  float marginRight = getEdgeValue(yogaStyle, Edge::Right, true);
  float marginBottom = getEdgeValue(yogaStyle, Edge::Bottom, true);
  float marginLeft = getEdgeValue(yogaStyle, Edge::Left, true);

  if (marginTop != 0 || marginRight != 0 || marginBottom != 0 || marginLeft != 0) {
    DLOG(INFO) << "[MeasureDiag] applyMargin non-zero l=" << marginLeft
              << " t=" << marginTop << " r=" << marginRight
              << " b=" << marginBottom;
    node.setMargin(marginLeft, marginTop, marginRight, marginBottom);
  }
}

void DirectNodeLayoutHelper::applyPaddingToNode(
    ArkUINode& node,
    const ViewProps& props) {
  const auto& yogaStyle = props.yogaStyle;

  float paddingTop = getEdgeValue(yogaStyle, Edge::Top, false);
  float paddingRight = getEdgeValue(yogaStyle, Edge::Right, false);
  float paddingBottom = getEdgeValue(yogaStyle, Edge::Bottom, false);
  float paddingLeft = getEdgeValue(yogaStyle, Edge::Left, false);

  if (paddingTop != 0 || paddingRight != 0 || paddingBottom != 0 || paddingLeft != 0) {
    DLOG(INFO) << "[MeasureDiag] applyPadding non-zero l=" << paddingLeft
              << " t=" << paddingTop << " r=" << paddingRight
              << " b=" << paddingBottom;
    node.setPadding(paddingLeft, paddingTop, paddingRight, paddingBottom);
  }
}

float DirectNodeLayoutHelper::getDimensionValue(
    const StyleLength& dim,
    float parentValue,
    float defaultValue) {
  if (dim.unit() == Unit::Point && dim.value().isDefined()) {
    return dim.value().unwrap();
  } else if (dim.unit() == Unit::Percent && dim.value().isDefined()) {
    return parentValue * dim.value().unwrap() / 100.0f;
  }
  return defaultValue;
}

float DirectNodeLayoutHelper::getEdgeValue(
    const Style& yogaStyle,
    Edge edge,
    bool isMargin,
    float percentRefSize) {
  float value = 0.0f;
  
  StyleLength edgeValue;
  StyleLength horizontalValue;
  StyleLength verticalValue;
  StyleLength allValue;
  
  if (isMargin) {
    edgeValue = yogaStyle.margin(edge);
    if (edge == Edge::Left || edge == Edge::Right) {
      horizontalValue = yogaStyle.margin(Edge::Horizontal);
    } else {
      verticalValue = yogaStyle.margin(Edge::Vertical);
    }
    allValue = yogaStyle.margin(Edge::All);
  } else {
    edgeValue = yogaStyle.padding(edge);
    if (edge == Edge::Left || edge == Edge::Right) {
      horizontalValue = yogaStyle.padding(Edge::Horizontal);
    } else {
      verticalValue = yogaStyle.padding(Edge::Vertical);
    }
    allValue = yogaStyle.padding(Edge::All);
  }
  
  // Helper: try to resolve a StyleLength to a dp value.
  // Supports Unit::Point (direct value) and Unit::Percent (when percentRefSize > 0).
  auto tryResolve = [percentRefSize](const StyleLength& sl, float& out) -> bool {
    if (sl.unit() == Unit::Point && sl.value().isDefined()) {
      out = sl.value().unwrap();
      return true;
    }
    if (sl.unit() == Unit::Percent && sl.value().isDefined() &&
        percentRefSize > 0) {
      out = sl.value().unwrap() / 100.0f * percentRefSize;
      return true;
    }
    return false;
  };
  
  // Priority: specific edge > horizontal/vertical > all
  float resolved;
  if (tryResolve(edgeValue, resolved)) return resolved;
  if (tryResolve(horizontalValue, resolved)) return resolved;
  if (tryResolve(verticalValue, resolved)) return resolved;
  if (tryResolve(allValue, resolved)) return resolved;
  
  return value;
}

int32_t DirectNodeLayoutHelper::convertJustifyContent(Justify justify) {
  // ArkUI FlexAlign 枚举值
  // ARKUI_FLEX_ALIGNMENT_START = 1
  // ARKUI_FLEX_ALIGNMENT_CENTER = 2
  // ARKUI_FLEX_ALIGNMENT_END = 3
  // ARKUI_FLEX_ALIGNMENT_SPACE_BETWEEN = 6
  // ARKUI_FLEX_ALIGNMENT_SPACE_AROUND = 7
  // ARKUI_FLEX_ALIGNMENT_SPACE_EVENLY = 8
  switch (justify) {
    case Justify::FlexStart:
      return 1;  // ARKUI_FLEX_ALIGNMENT_START
    case Justify::Center:
      return 2;  // ARKUI_FLEX_ALIGNMENT_CENTER
    case Justify::FlexEnd:
      return 3;  // ARKUI_FLEX_ALIGNMENT_END
    case Justify::SpaceBetween:
      return 6;  // ARKUI_FLEX_ALIGNMENT_SPACE_BETWEEN
    case Justify::SpaceAround:
      return 7;  // ARKUI_FLEX_ALIGNMENT_SPACE_AROUND
    case Justify::SpaceEvenly:
      return 8;  // ARKUI_FLEX_ALIGNMENT_SPACE_EVENLY
    default:
      return 1;  // ARKUI_FLEX_ALIGNMENT_START
  }
}

int32_t DirectNodeLayoutHelper::convertAlignItems(Align align) {
  // ArkUI ItemAlign 枚举值
  // ARKUI_ITEM_ALIGNMENT_AUTO = 0
  // ARKUI_ITEM_ALIGNMENT_START = 1
  // ARKUI_ITEM_ALIGNMENT_CENTER = 2
  // ARKUI_ITEM_ALIGNMENT_END = 3
  // ARKUI_ITEM_ALIGNMENT_STRETCH = 4
  // ARKUI_ITEM_ALIGNMENT_BASELINE = 5
  switch (align) {
    case Align::Auto:
      return 0;  // ARKUI_ITEM_ALIGNMENT_AUTO
    case Align::FlexStart:
      return 1;  // ARKUI_ITEM_ALIGNMENT_START
    case Align::Center:
      return 2;  // ARKUI_ITEM_ALIGNMENT_CENTER
    case Align::FlexEnd:
      return 3;  // ARKUI_ITEM_ALIGNMENT_END
    case Align::Stretch:
      return 4;  // ARKUI_ITEM_ALIGNMENT_STRETCH
    case Align::Baseline:
      return 5;  // ARKUI_ITEM_ALIGNMENT_BASELINE
    default:
      return 4;  // ARKUI_ITEM_ALIGNMENT_STRETCH (默认)
  }
}

int32_t DirectNodeLayoutHelper::convertAlignSelf(Align align) {
  return convertAlignItems(align);
}

int32_t DirectNodeLayoutHelper::convertFlexWrap(Wrap wrap) {
  // ArkUI FlexWrap 枚举值
  // ARKUI_FLEX_WRAP_NO_WRAP = 0
  // ARKUI_FLEX_WRAP_WRAP = 1
  // ARKUI_FLEX_WRAP_WRAP_REVERSE = 2
  switch (wrap) {
    case Wrap::NoWrap:
      return 0;
    case Wrap::Wrap:
      return 1;
    case Wrap::WrapReverse:
      return 2;
    default:
      return 0;
  }
}

int32_t DirectNodeLayoutHelper::convertFlexDirection(FlexDirection direction) {
  // ArkUI FlexDirection 枚举值
  // ARKUI_FLEX_DIRECTION_ROW = 0
  // ARKUI_FLEX_DIRECTION_COLUMN = 1
  // ARKUI_FLEX_DIRECTION_ROW_REVERSE = 2
  // ARKUI_FLEX_DIRECTION_COLUMN_REVERSE = 3
  switch (direction) {
    case FlexDirection::Row:
      return 0;
    case FlexDirection::Column:
      return 1;
    case FlexDirection::RowReverse:
      return 2;
    case FlexDirection::ColumnReverse:
      return 3;
    default:
      return 1;  // Column 是 React Native 默认值
  }
}

int32_t DirectNodeLayoutHelper::convertAlignContent(Align align) {
  // ArkUI FlexAlign 枚举值 (alignContent 使用与 justifyContent 相同的枚举)
  // ARKUI_FLEX_ALIGNMENT_START = 1
  // ARKUI_FLEX_ALIGNMENT_CENTER = 2
  // ARKUI_FLEX_ALIGNMENT_END = 3
  // ARKUI_FLEX_ALIGNMENT_STRETCH = 5
  // ARKUI_FLEX_ALIGNMENT_SPACE_BETWEEN = 6
  // ARKUI_FLEX_ALIGNMENT_SPACE_AROUND = 7
  // ARKUI_FLEX_ALIGNMENT_SPACE_EVENLY = 8
  switch (align) {
    case Align::FlexStart:
      return 1;  // ARKUI_FLEX_ALIGNMENT_START
    case Align::Center:
      return 2;  // ARKUI_FLEX_ALIGNMENT_CENTER
    case Align::FlexEnd:
      return 3;  // ARKUI_FLEX_ALIGNMENT_END
    case Align::Stretch:
      return 5;  // ARKUI_FLEX_ALIGNMENT_STRETCH
    case Align::SpaceBetween:
      return 6;  // ARKUI_FLEX_ALIGNMENT_SPACE_BETWEEN
    case Align::SpaceAround:
      return 7;  // ARKUI_FLEX_ALIGNMENT_SPACE_AROUND
    default:
      return 5;  // ARKUI_FLEX_ALIGNMENT_STRETCH (默认)
  }
}

void DirectNodeLayoutHelper::applySizeConstraintsToNode(
    ArkUINode& node,
    const ViewProps& props,
    Size parentSize) {
  const auto& yogaStyle = props.yogaStyle;
  
  // NOTE: min/max width/height are not available in current OpenHarmony SDK
  // The methods are implemented as no-ops with warnings
  
  // 1. minWidth
  auto minWidthDim = yogaStyle.minDimension(Dimension::Width);
  if (minWidthDim.unit() == Unit::Point && minWidthDim.value().isDefined()) {
    float minWidth = minWidthDim.value().unwrap();
    node.setMinWidth(minWidth);
    DLOG(INFO) << "DirectNodeLayoutHelper: minWidth=" << minWidth << " (not supported)";
  } else if (minWidthDim.unit() == Unit::Percent && minWidthDim.value().isDefined() && parentSize.width > 0) {
    float minWidth = parentSize.width * minWidthDim.value().unwrap() / 100.0f;
    node.setMinWidth(minWidth);
    DLOG(INFO) << "DirectNodeLayoutHelper: minWidth(percent)=" << minWidth << " (not supported)";
  }
  
  // 2. maxWidth
  auto maxWidthDim = yogaStyle.maxDimension(Dimension::Width);
  if (maxWidthDim.unit() == Unit::Point && maxWidthDim.value().isDefined()) {
    float maxWidth = maxWidthDim.value().unwrap();
    node.setMaxWidth(maxWidth);
    DLOG(INFO) << "DirectNodeLayoutHelper: maxWidth=" << maxWidth << " (not supported)";
  } else if (maxWidthDim.unit() == Unit::Percent && maxWidthDim.value().isDefined() && parentSize.width > 0) {
    float maxWidth = parentSize.width * maxWidthDim.value().unwrap() / 100.0f;
    node.setMaxWidth(maxWidth);
    DLOG(INFO) << "DirectNodeLayoutHelper: maxWidth(percent)=" << maxWidth << " (not supported)";
  }
  
  // 3. minHeight
  auto minHeightDim = yogaStyle.minDimension(Dimension::Height);
  if (minHeightDim.unit() == Unit::Point && minHeightDim.value().isDefined()) {
    float minHeight = minHeightDim.value().unwrap();
    node.setMinHeight(minHeight);
    DLOG(INFO) << "DirectNodeLayoutHelper: minHeight=" << minHeight << " (not supported)";
  } else if (minHeightDim.unit() == Unit::Percent && minHeightDim.value().isDefined() && parentSize.height > 0) {
    float minHeight = parentSize.height * minHeightDim.value().unwrap() / 100.0f;
    node.setMinHeight(minHeight);
    DLOG(INFO) << "DirectNodeLayoutHelper: minHeight(percent)=" << minHeight << " (not supported)";
  }
  
  // 4. maxHeight
  auto maxHeightDim = yogaStyle.maxDimension(Dimension::Height);
  if (maxHeightDim.unit() == Unit::Point && maxHeightDim.value().isDefined()) {
    float maxHeight = maxHeightDim.value().unwrap();
    node.setMaxHeight(maxHeight);
    DLOG(INFO) << "DirectNodeLayoutHelper: maxHeight=" << maxHeight << " (not supported)";
  } else if (maxHeightDim.unit() == Unit::Percent && maxHeightDim.value().isDefined() && parentSize.height > 0) {
    float maxHeight = parentSize.height * maxHeightDim.value().unwrap() / 100.0f;
    node.setMaxHeight(maxHeight);
    DLOG(INFO) << "DirectNodeLayoutHelper: maxHeight(percent)=" << maxHeight << " (not supported)";
  }
}

} // namespace rnoh

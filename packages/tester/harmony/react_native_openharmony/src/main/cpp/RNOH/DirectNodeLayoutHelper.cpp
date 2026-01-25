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
  LOG(INFO) << "DirectNodeLayoutHelper: positionType=" << static_cast<int>(positionType)
            << " parentSize=" << parentSize.width << "x" << parentSize.height;
  
  if (positionType == facebook::yoga::PositionType::Absolute) {
    auto leftPos = yogaStyle.position(Edge::Left);
    auto topPos = yogaStyle.position(Edge::Top);
    auto rightPos = yogaStyle.position(Edge::Right);
    auto bottomPos = yogaStyle.position(Edge::Bottom);
    
    LOG(INFO) << "DirectNodeLayoutHelper: position values -"
              << " left.unit=" << static_cast<int>(leftPos.unit())
              << " left.isDefined=" << (leftPos.value().isDefined() ? "true" : "false")
              << " left.value=" << (leftPos.value().isDefined() ? leftPos.value().unwrap() : -1)
              << " top.unit=" << static_cast<int>(topPos.unit())
              << " top.isDefined=" << (topPos.value().isDefined() ? "true" : "false")
              << " top.value=" << (topPos.value().isDefined() ? topPos.value().unwrap() : -1);
    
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
    
    LOG(INFO) << "DirectNodeLayoutHelper: absolute position calculated"
              << " left=" << left << " top=" << top;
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

  LOG(INFO) << "DirectNodeLayoutHelper::hasExplicitSize:"
            << " width=" << hasExplicitWidth
            << " height=" << hasExplicitHeight
            << " flexGrow=" << hasFlexGrow
            << " flex=" << hasFlex
            << " absolute=" << isAbsolute;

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
    const ViewProps& props) {
  const auto& yogaStyle = props.yogaStyle;

  // ========== 子项属性 (Item Properties) ==========
  // 这些属性控制节点作为子项在父容器中的布局行为

  // 1. FlexGrow
  auto flexGrow = yogaStyle.flexGrow();
  if (flexGrow.isDefined() && flexGrow.unwrap() > 0) {
    float growValue = flexGrow.unwrap();
    node.setFlexGrow(growValue);
    LOG(INFO) << "DirectNodeLayoutHelper: flexGrow=" << growValue;
  }

  // 2. FlexShrink
  auto flexShrink = yogaStyle.flexShrink();
  if (flexShrink.isDefined()) {
    float shrinkValue = flexShrink.unwrap();
    node.setFlexShrink(shrinkValue);
    LOG(INFO) << "DirectNodeLayoutHelper: flexShrink=" << shrinkValue;
  }

  // 3. FlexBasis
  auto flexBasis = yogaStyle.flexBasis();
  if (flexBasis.unit() == Unit::Point && flexBasis.value().isDefined()) {
    float basisValue = flexBasis.value().unwrap();
    node.setFlexBasis(basisValue);
    LOG(INFO) << "DirectNodeLayoutHelper: flexBasis=" << basisValue;
  }

  // 4. AlignSelf
  auto alignSelf = yogaStyle.alignSelf();
  if (alignSelf != Align::Auto) {
    int32_t arkAlignSelf = convertAlignSelf(alignSelf);
    node.setAlignSelf(arkAlignSelf);
    LOG(INFO) << "DirectNodeLayoutHelper: alignSelf=" << arkAlignSelf;
  }
}

void DirectNodeLayoutHelper::applyFlexContainerPropertiesToNode(
    ArkUINode& node,
    const ViewProps& props) {
  const auto& yogaStyle = props.yogaStyle;

  // ========== 容器属性 (Container Properties) ==========
  // 这些属性控制子节点的布局方式，只应在节点作为容器时调用

  // 1. JustifyContent + AlignItems -> Stack Alignment
  // 对于 CustomNode/StackNode，使用 NODE_STACK_ALIGN_CONTENT 设置对齐
  auto justifyContent = yogaStyle.justifyContent();
  auto alignItems = yogaStyle.alignItems();

  LOG(INFO) << "DirectNodeLayoutHelper: checking alignment"
            << " justifyContent=" << static_cast<int>(justifyContent)
            << " alignItems=" << static_cast<int>(alignItems);

  // 将 justifyContent 和 alignItems 转换为 ArkUI Stack 对齐
  // ARKUI_ALIGNMENT 枚举:
  // ARKUI_ALIGNMENT_TOP_START = 0
  // ARKUI_ALIGNMENT_TOP = 1
  // ARKUI_ALIGNMENT_TOP_END = 2
  // ARKUI_ALIGNMENT_START = 3
  // ARKUI_ALIGNMENT_CENTER = 4
  // ARKUI_ALIGNMENT_END = 5
  // ARKUI_ALIGNMENT_BOTTOM_START = 6
  // ARKUI_ALIGNMENT_BOTTOM = 7
  // ARKUI_ALIGNMENT_BOTTOM_END = 8

  int32_t stackAlign = 0;  // 默认 TOP_START (与 React Native 默认行为一致)

  // 根据 justifyContent (主轴) 和 alignItems (交叉轴) 计算 Stack 对齐
  // React Native 默认 flexDirection 是 Column，所以主轴是垂直的
  // justifyContent 控制垂直方向，alignItems 控制水平方向
  auto flexDirection = yogaStyle.flexDirection();
  bool isColumn = (flexDirection == FlexDirection::Column || flexDirection == FlexDirection::ColumnReverse);

  if (isColumn) {
    // Column 方向：justifyContent 控制垂直，alignItems 控制水平
    int verticalAlign = 0;  // top
    int horizontalAlign = 0;  // start

    if (justifyContent == Justify::Center) {
      verticalAlign = 1;  // center
    } else if (justifyContent == Justify::FlexEnd) {
      verticalAlign = 2;  // bottom
    }

    if (alignItems == Align::Center) {
      horizontalAlign = 1;  // center
    } else if (alignItems == Align::FlexEnd) {
      horizontalAlign = 2;  // end
    }

    // 转换为 ARKUI_ALIGNMENT
    // verticalAlign: 0=top, 1=center, 2=bottom
    // horizontalAlign: 0=start, 1=center, 2=end
    stackAlign = verticalAlign * 3 + horizontalAlign;
  } else {
    // Row 方向：justifyContent 控制水平，alignItems 控制垂直
    int verticalAlign = 0;  // top
    int horizontalAlign = 0;  // start

    if (justifyContent == Justify::Center) {
      horizontalAlign = 1;  // center
    } else if (justifyContent == Justify::FlexEnd) {
      horizontalAlign = 2;  // end
    }

    if (alignItems == Align::Center) {
      verticalAlign = 1;  // center
    } else if (alignItems == Align::FlexEnd) {
      verticalAlign = 2;  // bottom
    }

    stackAlign = verticalAlign * 3 + horizontalAlign;
  }

  // 使用 setStackAlignment 设置 Stack/Custom 节点的内容对齐
  node.setStackAlignment(stackAlign);
  LOG(INFO) << "DirectNodeLayoutHelper: set stackAlign=" << stackAlign;

  // 2. JustifyContent (应用到 Container)
  if (justifyContent != Justify::FlexStart) {
    int32_t arkJustifyContent = convertJustifyContent(justifyContent);
    node.setJustifyContent(arkJustifyContent);
    LOG(INFO) << "DirectNodeLayoutHelper: justifyContent=" << arkJustifyContent;
  }

  // 3. AlignItems (应用到 Container)
  if (alignItems != Align::Stretch) {
    int32_t arkAlignItems = convertAlignItems(alignItems);
    node.setAlignItems(arkAlignItems);
    LOG(INFO) << "DirectNodeLayoutHelper: alignItems=" << arkAlignItems;
  }

  // 4. FlexDirection (应用到 Container)
  if (flexDirection != FlexDirection::Column) {
    int32_t arkFlexDirection = convertFlexDirection(flexDirection);
    node.setFlexDirection(arkFlexDirection);
    LOG(INFO) << "DirectNodeLayoutHelper: flexDirection=" << arkFlexDirection;
  }

  // 5. FlexWrap (应用到 Container)
  auto flexWrap = yogaStyle.flexWrap();
  if (flexWrap != Wrap::NoWrap) {
    int32_t arkFlexWrap = convertFlexWrap(flexWrap);
    node.setFlexWrap(arkFlexWrap);
    LOG(INFO) << "DirectNodeLayoutHelper: flexWrap=" << arkFlexWrap;
  }

  // 6. AlignContent (应用到多行 Flex Container)
  auto alignContent = yogaStyle.alignContent();
  if (alignContent != Align::FlexStart && alignContent != Align::Auto) {
    int32_t arkAlignContent = convertAlignContent(alignContent);
    node.setAlignContent(arkAlignContent);
    LOG(INFO) << "DirectNodeLayoutHelper: alignContent=" << arkAlignContent;
  }
}

void DirectNodeLayoutHelper::applyMarginToNode(
    ArkUINode& node,
    const ViewProps& props) {
  const auto& yogaStyle = props.yogaStyle;
  
  float marginTop = getEdgeValue(yogaStyle, Edge::Top, true);
  float marginRight = getEdgeValue(yogaStyle, Edge::Right, true);
  float marginBottom = getEdgeValue(yogaStyle, Edge::Bottom, true);
  float marginLeft = getEdgeValue(yogaStyle, Edge::Left, true);
  
  if (marginTop != 0 || marginRight != 0 || marginBottom != 0 || marginLeft != 0) {
    node.setMargin(marginLeft, marginTop, marginRight, marginBottom);
    LOG(INFO) << "DirectNodeLayoutHelper: margin=" 
              << marginTop << "," << marginRight << "," 
              << marginBottom << "," << marginLeft;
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
    node.setPadding(paddingLeft, paddingTop, paddingRight, paddingBottom);
    LOG(INFO) << "DirectNodeLayoutHelper: padding=" 
              << paddingTop << "," << paddingRight << "," 
              << paddingBottom << "," << paddingLeft;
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
    bool isMargin) {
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
  
  // 优先级：具体边缘 > horizontal/vertical > all
  if (edgeValue.unit() == Unit::Point && edgeValue.value().isDefined()) {
    value = edgeValue.value().unwrap();
  } else if (horizontalValue.unit() == Unit::Point && horizontalValue.value().isDefined()) {
    value = horizontalValue.value().unwrap();
  } else if (verticalValue.unit() == Unit::Point && verticalValue.value().isDefined()) {
    value = verticalValue.value().unwrap();
  } else if (allValue.unit() == Unit::Point && allValue.value().isDefined()) {
    value = allValue.value().unwrap();
  }
  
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


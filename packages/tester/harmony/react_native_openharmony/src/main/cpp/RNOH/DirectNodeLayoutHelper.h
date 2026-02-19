/**
 * Copyright (c) 2024 Huawei Technologies Co., Ltd.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#pragma once

#include <react/renderer/components/view/ViewProps.h>
#include <react/renderer/core/LayoutMetrics.h>
#include "arkui/ArkUINode.h"

namespace rnoh {

/**
 * @brief 布局辅助类
 * 
 * 负责从 React Native 的 yogaStyle 读取布局属性，
 * 并映射到 ArkUI 原生布局属性
 */
class DirectNodeLayoutHelper {
 public:
  /**
   * @brief 从 ViewProps 的 yogaStyle 计算 LayoutMetrics
   *
   * @param props ViewProps
   * @param parentSize 父容器尺寸（用于计算百分比）
   * @return LayoutMetrics
   */
  static facebook::react::LayoutMetrics calculateLayoutMetrics(
      const facebook::react::ViewProps& props,
      facebook::react::Size parentSize = {0, 0});

  /**
   * @brief 检查 ViewProps 是否明确指定了尺寸
   *
   * 当 width/height 明确指定（Point 或 Percent 单位）时返回 true，
   * 此时应该使用指定的值；当没有明确指定时返回 false，
   * 此时应该让 ArkUI 自行计算尺寸。
   *
   * @param props ViewProps
   * @return true 如果明确指定了尺寸，false 如果应该让 ArkUI 自行计算
   */
  static bool hasExplicitSize(const facebook::react::ViewProps& props);

  /**
   * @brief 将 Flex 子项属性应用到 ArkUI 节点
   *
   * 包括 flexGrow、flexShrink、flexBasis、alignSelf 等
   * 这些属性控制节点在父容器中的布局行为
   *
   * @param node ArkUI 节点
   * @param props ViewProps
   */
  static void applyFlexItemPropertiesToNode(
      ArkUINode& node,
      const facebook::react::ViewProps& props,
      bool isCustomNode = false);

  /**
   * @brief 将 Flex 容器属性应用到 ArkUI 节点
   *
   * 包括 flexDirection、justifyContent、alignItems、flexWrap、alignContent、stackAlignment 等
   * 这些属性控制子节点的布局方式，只应在节点作为容器时调用
   *
   * @param node ArkUI 节点
   * @param props ViewProps
   */
  static void applyFlexContainerPropertiesToNode(
      ArkUINode& node,
      const facebook::react::ViewProps& props,
      bool isCustomNode = false);

  /**
   * @brief 将 margin 应用到 ArkUI 节点
   */
  static void applyMarginToNode(
      ArkUINode& node,
      const facebook::react::ViewProps& props);

  /**
   * @brief 将 padding 应用到 ArkUI 节点
   */
  static void applyPaddingToNode(
      ArkUINode& node,
      const facebook::react::ViewProps& props);

  /**
   * @brief 将尺寸约束（min/max width/height）应用到 ArkUI 节点
   */
  static void applySizeConstraintsToNode(
      ArkUINode& node,
      const facebook::react::ViewProps& props,
      facebook::react::Size parentSize = {0, 0});

  /**
   * @brief 获取尺寸值（支持 Point 和 Percent）
   * 
   * @param dim yoga::StyleLength
   * @param parentValue 父容器对应维度的值
   * @param defaultValue 默认值
   * @return float
   */
  static float getDimensionValue(
      const facebook::yoga::StyleLength& dim,
      float parentValue,
      float defaultValue);

  /**
   * @brief 获取 Edge 值（支持 margin/padding）
   * 
   * @param yogaStyle yoga::Style
   * @param edge 边缘（Left/Right/Top/Bottom）
   * @param isMargin true 为 margin，false 为 padding
   * @param percentRefSize 百分比参考尺寸(dp)。>0 时支持 Unit::Percent 解析。
   *        CSS 规范：百分比 margin/padding 始终基于包含块的 inline size（宽度）。
   * @return float dp 值
   */
  static float getEdgeValue(
      const facebook::yoga::Style& yogaStyle,
      facebook::yoga::Edge edge,
      bool isMargin,
      float percentRefSize = 0.0f);

  /**
   * @brief 转换 JustifyContent 到 ArkUI FlexAlign
   */
  static int32_t convertJustifyContent(facebook::yoga::Justify justify);

  /**
   * @brief 转换 AlignItems 到 ArkUI ItemAlign
   */
  static int32_t convertAlignItems(facebook::yoga::Align align);

  /**
   * @brief 转换 AlignSelf 到 ArkUI ItemAlign
   */
  static int32_t convertAlignSelf(facebook::yoga::Align align);

  /**
   * @brief 转换 FlexWrap 到 ArkUI FlexWrap
   */
  static int32_t convertFlexWrap(facebook::yoga::Wrap wrap);

  /**
   * @brief 转换 FlexDirection 到 ArkUI FlexDirection
   */
  static int32_t convertFlexDirection(facebook::yoga::FlexDirection direction);

  /**
   * @brief 转换 AlignContent 到 ArkUI FlexAlign
   */
  static int32_t convertAlignContent(facebook::yoga::Align align);
};

} // namespace rnoh


/**
 * Copyright (c) 2024 Huawei Technologies Co., Ltd.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include "RootViewComponentInstance.h"
#include "conversions.h"
#include "RNOH/arkui/NativeNodeApi.h"
#include "RNOH/DirectNodeLayoutHelper.h"
#include <arkui/native_node.h>
#include <glog/logging.h>
#include <limits>

namespace rnoh {
RootViewComponentInstance::RootViewComponentInstance(Context context)
    : CppComponentInstance(std::move(context)), m_customNode(m_arkUINodeCtx) {
  // [方案变更] RootView 也使用 CustomNode + 自实现 Flex 布局
  LOG(INFO) << "[RootViewComponentInstance] Constructor, tag=" << getTag()
            << ", CustomNode handle=" << reinterpret_cast<uintptr_t>(m_customNode.getArkUINodeHandle());
  m_customNode.setCustomNodeDelegate(this);
  m_customNode.setCustomMeasureEnabled(true);  // 启用自定义 measure/layout

  /* === 原 FlexNode 初始化逻辑（保留，不删除）===
  // : m_flexNode(m_arkUINodeCtx)
  LOG(INFO) << "[RootViewComponentInstance] Constructor, tag=" << getTag()
            << ", FlexNode handle=" << reinterpret_cast<uintptr_t>(m_flexNode.getArkUINodeHandle());
  m_flexNode.setFlexNodeDelegate(this);
  */
}

void RootViewComponentInstance::onChildInserted(
    ComponentInstance::Shared const& childComponentInstance,
    std::size_t index) {
  CppComponentInstance::onChildInserted(childComponentInstance, index);
  m_customNode.insertChild(
      childComponentInstance->getLocalRootArkUINode(), index);
  /* === 原 FlexNode 逻辑（保留，不删除）===
  m_flexNode.insertChild(
      childComponentInstance->getLocalRootArkUINode(), index);
  */
}

void RootViewComponentInstance::onChildRemoved(
    ComponentInstance::Shared const& childComponentInstance) {
  CppComponentInstance::onChildRemoved(childComponentInstance);
  m_customNode.removeChild(childComponentInstance->getLocalRootArkUINode());
  /* === 原 FlexNode 逻辑（保留，不删除）===
  m_flexNode.removeChild(childComponentInstance->getLocalRootArkUINode());
  */
};

void RootViewComponentInstance::onHoverIn() {
  m_eventEmitter->dispatchEvent(
      "pointerEnter", [=](facebook::jsi::Runtime& runtime) {
        auto payload = facebook::jsi::Object(runtime);
        return payload;
      });
}

void RootViewComponentInstance::onHoverOut() {
  m_eventEmitter->dispatchEvent(
      "pointerLeave", [=](facebook::jsi::Runtime& runtime) {
        auto payload = facebook::jsi::Object(runtime);
        return payload;
      });
}

void RootViewComponentInstance::onClick() {
  if (m_eventEmitter != nullptr) {
    m_eventEmitter->dispatchEvent(
        "click", [=](facebook::jsi::Runtime& runtime) {
          auto payload = facebook::jsi::Object(runtime);
          return payload;
        });
  }
}

CustomNode& RootViewComponentInstance::getLocalRootArkUINode() {
  return m_customNode;
  /* === 原 FlexNode 逻辑（保留，不删除）===
  return m_flexNode;
  */
}

void RootViewComponentInstance::onLayoutChanged(
    const facebook::react::LayoutMetrics& layoutMetrics) {
  CppComponentInstance::onLayoutChanged(layoutMetrics);
  folly::dynamic payload = folly::dynamic::object("surfaceId", this->getTag())(
      "width", layoutMetrics.frame.size.width)(
      "height", layoutMetrics.frame.size.height);
  m_deps->arkTSChannel->postMessage(
      "RNOH::ROOT_COMPONENT_DIMENSIONS_CHANGED", payload);
}

// ============================================================================
// onCustomMeasure / onCustomLayout — Self-implemented Flex layout for RootView
// RootView is a simple container: defaults to Column, FlexStart, Stretch.
// It collects children properties the same way as ViewComponentInstance.
// ============================================================================

void RootViewComponentInstance::onCustomMeasure(
    ArkUI_NodeCustomEvent* event) {
  auto* constraint =
      OH_ArkUI_NodeCustomEvent_GetLayoutConstraintInMeasure(event);
  if (!constraint) {
    LOG(WARNING) << "[RootViewCI] onCustomMeasure: null constraint, tag="
                 << getTag();
    return;
  }

  auto* nodeApi = NativeNodeApi::getInstance();
  auto containerHandle = m_customNode.getArkUINodeHandle();

  // Mark dirty so FlexMeasure won't use stale cache
  m_flexCtx.childrenDirty = true;

  // RootView defaults: Column direction, FlexStart, Stretch
  m_flexCtx.flexDirection = CustomFlexDirection::Column;
  m_flexCtx.flexWrap = CustomFlexWrap::NoWrap;
  m_flexCtx.justifyContent = CustomJustifyContent::FlexStart;
  m_flexCtx.alignItems = CustomAlignItems::Stretch;
  m_flexCtx.paddingLeft = 0.0f;
  m_flexCtx.paddingTop = 0.0f;
  m_flexCtx.paddingRight = 0.0f;
  m_flexCtx.paddingBottom = 0.0f;
  m_flexCtx.rowGap = 0.0f;
  m_flexCtx.columnGap = 0.0f;

  // dp→px scale factor (ArkUI constraint/measureNode work in px)
  float sf = m_layoutMetrics.pointScaleFactor;
  if (sf <= 0) sf = 1.0f;  // fallback if not yet set
  m_flexCtx.scaleFactor = sf;

  // === Collect children flex properties ===
  m_flexCtx.children.clear();
  m_flexCtx.children.reserve(m_children.size());

  DLOG(INFO) << "[FlexDbg] RootViewCI::onCustomMeasure tag=" << getTag()
             << " sf=" << sf
             << " childCount=" << m_children.size();

  for (int32_t i = 0; i < static_cast<int32_t>(m_children.size()); i++) {
    auto& child = m_children[i];
    FlexChildInfo info;
    info.index = i;
    info.nodeHandle =
        static_cast<void*>(child->getLocalRootArkUINode().getArkUINodeHandle());

    auto childProps =
        std::dynamic_pointer_cast<const facebook::react::ViewProps>(
            child->getProps());
    if (childProps) {
      const auto& s = childProps->yogaStyle;

      // Helper lambdas (same as ViewComponentInstance)
      auto getPointDp = [](const auto& len) -> float {
        if (len.unit() == facebook::yoga::Unit::Point &&
            len.value().isDefined()) {
          return len.value().unwrap();
        }
        return -1.0f;
      };
      auto hasExplicitValue = [](const auto& len) -> bool {
        return (len.unit() == facebook::yoga::Unit::Point ||
                len.unit() == facebook::yoga::Unit::Percent) &&
               len.value().isDefined() && len.value().unwrap() > 0;
      };

      // Position type
      if (s.positionType() == facebook::yoga::PositionType::Absolute) {
        info.isAbsolute = true;
      }

      // Flex factors — must mirror Yoga's Node::resolveFlexGrow/resolveFlexShrink.
      // In RN, `flex: 1` sets yogaStyle.flex()=1 but NOT yogaStyle.flexGrow(),
      // so we must fallback to flex() shorthand.
      auto fg = s.flexGrow();
      auto fs = s.flexShrink();
      auto flex = s.flex();
      if (fg.isDefined()) {
        info.flexGrow = fg.unwrap();
      } else if (flex.isDefined() && flex.unwrap() > 0.0f) {
        info.flexGrow = flex.unwrap();
      } else {
        info.flexGrow = 0.0f;
      }
      if (fs.isDefined()) {
        info.flexShrink = fs.unwrap();
      } else if (flex.isDefined() && flex.unwrap() < 0.0f) {
        info.flexShrink = -flex.unwrap();
      } else {
        info.flexShrink = 0.0f;
      }

      // Dimensions (RootView is Column: main=Height, cross=Width)
      auto widthDim = s.dimension(facebook::yoga::Dimension::Width);
      auto heightDim = s.dimension(facebook::yoga::Dimension::Height);

      // flexBasis (dp → px); auto → use child's explicit main dimension (Height)
      float basisDp = getPointDp(s.flexBasis());
      if (basisDp >= 0) {
        info.flexBasis = basisDp * sf;
      } else {
        float mainDimDp = getPointDp(heightDim);
        info.flexBasis = (mainDimDp > 0) ? mainDimDp * sf : -1.0f;
      }

      // alignSelf
      switch (s.alignSelf()) {
        case facebook::yoga::Align::FlexStart:
          info.alignSelf = CustomAlignItems::FlexStart; break;
        case facebook::yoga::Align::Center:
          info.alignSelf = CustomAlignItems::Center; break;
        case facebook::yoga::Align::FlexEnd:
          info.alignSelf = CustomAlignItems::FlexEnd; break;
        case facebook::yoga::Align::Stretch:
          info.alignSelf = CustomAlignItems::Stretch; break;
        default:
          info.alignSelf = CustomAlignItems::Auto; break;
      }

      // Min/max constraints (dp → px) — Column: main=Height, cross=Width
      float minWVal = std::max(0.0f, getPointDp(s.minDimension(facebook::yoga::Dimension::Width)) * sf);
      float maxWVal = getPointDp(s.maxDimension(facebook::yoga::Dimension::Width));
      maxWVal = (maxWVal >= 0) ? maxWVal * sf : std::numeric_limits<float>::max();
      float minHVal = std::max(0.0f, getPointDp(s.minDimension(facebook::yoga::Dimension::Height)) * sf);
      float maxHVal = getPointDp(s.maxDimension(facebook::yoga::Dimension::Height));
      maxHVal = (maxHVal >= 0) ? maxHVal * sf : std::numeric_limits<float>::max();

      info.minMainSize = minHVal;  info.maxMainSize = maxHVal;
      info.minCrossSize = minWVal; info.maxCrossSize = maxWVal;

      // Explicit cross dimension (Width for Column direction)
      info.hasExplicitCrossSize = hasExplicitValue(widthDim);
      float crossDimDp = getPointDp(widthDim);
      if (crossDimDp > 0) {
        info.explicitCrossSizePx = crossDimDp * sf;
      }

      // Margin (dp → px) — compensate for ArkUI's automatic margin subtraction
      // RootView is always Column, so main=vertical, cross=horizontal
      float mL = DirectNodeLayoutHelper::getEdgeValue(s, facebook::yoga::Edge::Left, true) * sf;
      float mR = DirectNodeLayoutHelper::getEdgeValue(s, facebook::yoga::Edge::Right, true) * sf;
      float mT = DirectNodeLayoutHelper::getEdgeValue(s, facebook::yoga::Edge::Top, true) * sf;
      float mB = DirectNodeLayoutHelper::getEdgeValue(s, facebook::yoga::Edge::Bottom, true) * sf;
      // Column: main=vertical, cross=horizontal
      info.marginMainStartPx = mT;  info.marginMainEndPx = mB;
      info.marginCrossStartPx = mL; info.marginCrossEndPx = mR;
    }

    m_flexCtx.children.push_back(std::move(info));
  }

  // Log collected children summary
  for (size_t ci = 0; ci < m_flexCtx.children.size(); ci++) {
    auto& c = m_flexCtx.children[ci];
    DLOG(INFO) << "[FlexDbg]   RootViewCI child[" << ci << "]"
              << " handle=" << reinterpret_cast<uintptr_t>(static_cast<ArkUI_NodeHandle>(c.nodeHandle))
              << " basis=" << c.flexBasis
              << " grow=" << c.flexGrow << " shrink=" << c.flexShrink
              << " abs=" << c.isAbsolute
              << " hasExplCross=" << c.hasExplicitCrossSize
              << " explCrossPx=" << c.explicitCrossSizePx;
  }

  FlexMeasure(m_flexCtx, nodeApi, containerHandle, constraint);
}

void RootViewComponentInstance::onCustomLayout(
    ArkUI_NodeCustomEvent* event) {
  auto* nodeApi = NativeNodeApi::getInstance();
  auto containerHandle = m_customNode.getArkUINodeHandle();
  DLOG(INFO) << "[FlexDbg] RootViewCI::onCustomLayout tag=" << getTag()
             << " children=" << m_flexCtx.children.size();
  FlexLayout(m_flexCtx, nodeApi, containerHandle);

  // After FlexLayout, update each child's m_layoutMetrics so that
  // borderRadius/transform resolve correctly (they depend on non-zero size).
  // RootView is always Column direction.
  float sf = m_flexCtx.scaleFactor;
  if (sf <= 0) sf = 1.0f;
  bool isHoriz = IsHorizontal(m_flexCtx.flexDirection);

  for (size_t i = 0; i < m_flexCtx.children.size() && i < m_children.size(); i++) {
    auto& childInfo = m_flexCtx.children[i];
    if (childInfo.isAbsolute) continue;

    float widthPx, heightPx;
    if (isHoriz) {
      widthPx = childInfo.finalMainSize;
      heightPx = childInfo.finalCrossSize;
    } else {
      widthPx = childInfo.finalCrossSize;
      heightPx = childInfo.finalMainSize;
    }

    facebook::react::Size childSizeDp = {widthPx / sf, heightPx / sf};
    m_children[i]->updateLayoutMetricsSizeOnly(childSizeDp, sf);
  }
}

} // namespace rnoh

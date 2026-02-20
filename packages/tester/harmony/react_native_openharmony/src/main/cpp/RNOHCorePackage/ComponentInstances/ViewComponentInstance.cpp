/**
 * Copyright (c) 2024 Huawei Technologies Co., Ltd.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include "ViewComponentInstance.h"
#include "conversions.h"
#include "RNOH/DirectNodeLayoutHelper.h"
#include "RNOH/arkui/NativeNodeApi.h"
#include <arkui/native_node.h>
#include <glog/logging.h>

namespace rnoh {

// ============================================================================
// CustomNode Strategy:
// All View components use CustomNode + self-implemented Flex layout.
// FlexNode code is preserved as comments for potential rollback.
// ============================================================================

bool ViewComponentInstance::shouldUseFlexNode(
    const facebook::react::ViewProps& props) {
  // [方案变更] CustomNode 方案：始终返回 false，不使用 FlexNode
  (void)props;
  return false;

  /* === 原 FlexNode-First 逻辑（保留，不删除）===
  // FlexNode-First: Always return true
  return true;
  */

  /* === 原始条件判断逻辑（保留，不删除）===
  const auto& yogaStyle = props.yogaStyle;
  auto flexWrap = yogaStyle.flexWrap();
  auto flexDirection = yogaStyle.flexDirection();
  auto justifyContent = yogaStyle.justifyContent();
  auto alignItems = yogaStyle.alignItems();

  if (flexWrap == facebook::yoga::Wrap::Wrap ||
      flexWrap == facebook::yoga::Wrap::WrapReverse) {
    return true;
  }
  if (flexDirection != facebook::yoga::FlexDirection::Column) {
    return true;
  }
  if (justifyContent == facebook::yoga::Justify::SpaceBetween ||
      justifyContent == facebook::yoga::Justify::SpaceAround ||
      justifyContent == facebook::yoga::Justify::SpaceEvenly) {
    return true;
  }
  if (justifyContent != facebook::yoga::Justify::FlexStart ||
      (alignItems != facebook::yoga::Align::Stretch &&
       alignItems != facebook::yoga::Align::Auto)) {
    return true;
  }
  return false;
  */
}

ViewComponentInstance::ViewComponentInstance(Context context)
    : CppComponentInstance(std::move(context)) {
  if (m_isDirectBinding) {
    // [方案变更] DirectBinding 模式：使用 CustomNode + 自实现 Flex 布局
    // CustomNode 无内置 Flex 引擎，避免 setSize 触发 measure 级联
    m_customNode = std::make_unique<CustomNode>(m_arkUINodeCtx);
    m_customNode->setCustomNodeDelegate(this);
    m_customNode->setCustomMeasureEnabled(true);  // 启用自定义 measure/layout
    m_useFlexNode = false;
    m_nodeInitialized = true;

    /* === 原 FlexNode 逻辑（保留，不删除）===
    m_flexNode = std::make_unique<FlexNode>(m_arkUINodeCtx);
    m_flexNode->setFlexNodeDelegate(this);
    m_useFlexNode = true;
    m_nodeInitialized = true;
    */
  } else {
    // 非 DirectBinding 模式：始终使用 CustomNode
    m_customNode = std::make_unique<CustomNode>(m_arkUINodeCtx);
    m_customNode->setCustomNodeDelegate(this);
    m_useFlexNode = false;
    m_nodeInitialized = true;
  }
  
  DLOG(INFO) << "[ViewCI] Created with "
            << (m_useFlexNode ? "FlexNode" : "CustomNode")
            << ", tag=" << getTag()
            << ", directBinding=" << m_isDirectBinding;
}

void ViewComponentInstance::initializeNode(
    const facebook::react::ViewProps* props) {
  // FlexNode-First: Node already initialized in constructor, nothing to do
  (void)props;
  
  /* === Original logic (preserved) ===
  if (!props) {
    return;
  }
  bool needFlexNode = shouldUseFlexNode(*props);
  if (!m_nodeInitialized) {
    m_nodeInitialized = true;
    if (needFlexNode) {
      m_flexNode = std::make_unique<FlexNode>(m_arkUINodeCtx);
      m_flexNode->setFlexNodeDelegate(this);
      m_customNode.reset();
      m_useFlexNode = true;
    }
  }
  */
}

ArkUINode& ViewComponentInstance::getCurrentNode() {
  if (m_useFlexNode && m_flexNode) {
    return *m_flexNode;
  }
  return *m_customNode;
}

void ViewComponentInstance::insertChildToCurrentNode(
    ArkUINode& child,
    std::size_t index) {
  if (m_useFlexNode && m_flexNode) {
    m_flexNode->insertChild(child, index);
  } else if (m_customNode) {
    m_customNode->insertChild(child, index);
  }
}

void ViewComponentInstance::removeChildFromCurrentNode(ArkUINode& child) {
  if (m_useFlexNode && m_flexNode) {
    m_flexNode->removeChild(child);
  } else if (m_customNode) {
    m_customNode->removeChild(child);
  }
}

bool ViewComponentInstance::childNeedsFlexNode(
    const ComponentInstance::Shared& child) {
  // Get child's props
  auto childProps =
      std::dynamic_pointer_cast<const facebook::react::ViewProps>(
          child->getProps());

  if (!childProps) {
    return false; // Non-View component, no need to check
  }

  const auto& yogaStyle = childProps->yogaStyle;

  // Check alignSelf
  // alignSelf != Auto requires a real Flex container to work
  auto alignSelf = yogaStyle.alignSelf();
  if (alignSelf != facebook::yoga::Align::Auto) {
    return true;
  }

  // Optional: check other flex item properties that need Flex container
  // e.g., flexGrow, flexShrink, flexBasis in certain scenarios
  // For now, only check alignSelf

  return false;
}

void ViewComponentInstance::upgradeToFlexNode() {
  if (m_useFlexNode) {
    return;
  }

  if (!m_customNode) {
    DLOG(ERROR) << "[ViewCI] upgradeToFlexNode: m_customNode is null, tag=" << getTag();
    return;
  }

  DLOG(INFO) << "[ViewCI] tag=" << getTag() << " upgradeToFlexNode, children=" << m_children.size();

  std::vector<ArkUINode*> childNodes;
  childNodes.reserve(m_children.size());

  for (const auto& child : m_children) {
    childNodes.push_back(&child->getLocalRootArkUINode());
  }

  for (auto* childNode : childNodes) {
    m_customNode->removeChild(*childNode);
  }

  m_flexNode = std::make_unique<FlexNode>(m_arkUINodeCtx);
  m_flexNode->setFlexNodeDelegate(this);

  for (size_t i = 0; i < childNodes.size(); i++) {
    m_flexNode->insertChild(*childNodes[i], i);
  }

  m_customNode.reset();
  m_useFlexNode = true;

  // Re-apply layout properties to the new FlexNode.
  // calculateAndApplyLayout was called before the upgrade and set properties
  // on the old CustomNode. Those properties are lost when CustomNode is
  // destroyed, so we must re-apply them to the new FlexNode.
  reapplyLayoutToCurrentNode();
}

void ViewComponentInstance::reapplyLayoutToCurrentNode() {
  if (!m_props) {
    return;
  }

  auto& arkNode = getCurrentNode();
  const auto& yogaStyle = m_props->yogaStyle;

  // Re-apply size/flex strategy (mirrors calculateAndApplyLayout logic)
  auto widthDim = yogaStyle.dimension(facebook::yoga::Dimension::Width);
  auto heightDim = yogaStyle.dimension(facebook::yoga::Dimension::Height);

  bool hasExplicitWidth = widthDim.unit() == facebook::yoga::Unit::Point &&
                          widthDim.value().isDefined() && widthDim.value().unwrap() > 0;
  bool hasExplicitHeight = heightDim.unit() == facebook::yoga::Unit::Point &&
                           heightDim.value().isDefined() && heightDim.value().unwrap() > 0;
  bool hasPercentWidth = widthDim.unit() == facebook::yoga::Unit::Percent;
  bool hasPercentHeight = heightDim.unit() == facebook::yoga::Unit::Percent;

  auto flexGrow = yogaStyle.flexGrow();
  auto flex = yogaStyle.flex();
  bool hasFlexGrow = flexGrow.isDefined() && flexGrow.unwrap() > 0;
  bool hasFlex = flex.isDefined() && flex.unwrap() > 0;

  bool isAbsolutePosition = (yogaStyle.positionType() == facebook::yoga::PositionType::Absolute);

  if (isAbsolutePosition) {
    // Absolute positioning is handled via setLayout, which operates on
    // ComponentInstance level (not tied to ArkUI node handle), so no
    // re-application needed here.
  } else if (hasExplicitWidth && hasExplicitHeight) {
    float width = widthDim.value().unwrap();
    float height = heightDim.value().unwrap();
    arkNode.setSize({width, height});
  } else if (hasPercentWidth || hasPercentHeight) {
    if (hasPercentWidth) {
      arkNode.setWidthPercent(widthDim.value().unwrap());
    } else if (hasExplicitWidth) {
      arkNode.setWidth(widthDim.value().unwrap());
    }
    if (hasPercentHeight) {
      arkNode.setHeightPercent(heightDim.value().unwrap());
    } else if (hasExplicitHeight) {
      arkNode.setHeight(heightDim.value().unwrap());
    }
  } else if (hasFlex || hasFlexGrow) {
    float flexValue = hasFlex ? flex.unwrap() : flexGrow.unwrap();
    arkNode.setFlexGrow(flexValue);
    // flex/flexGrow 只影响主轴，显式尺寸应保留
    if (hasExplicitWidth) {
      arkNode.setWidth(widthDim.value().unwrap());
    }
    if (hasExplicitHeight) {
      arkNode.setHeight(heightDim.value().unwrap());
    }
  }

  // Re-apply common layout properties
  DirectNodeLayoutHelper::applyMarginToNode(arkNode, *m_props);
  DirectNodeLayoutHelper::applyPaddingToNode(arkNode, *m_props);
  DirectNodeLayoutHelper::applyFlexItemPropertiesToNode(arkNode, *m_props);
  DirectNodeLayoutHelper::applyFlexContainerPropertiesToNode(arkNode, *m_props);

  // Re-apply visual properties that were set on the old CustomNode
  arkNode.setBackgroundColor(m_props->backgroundColor);

  if (m_props->getClipsContentToBounds()) {
    arkNode.setClip(true);
  } else if (yogaStyle.overflow() != facebook::yoga::Overflow::Scroll) {
    arkNode.setClip(false);
  }

  arkNode.setId(getIdFromProps(m_props));

  DLOG(INFO) << "[ViewCI] tag=" << getTag() << " reapplyLayoutToCurrentNode done";
}

void ViewComponentInstance::onChildInserted(
    ComponentInstance::Shared const& childComponentInstance,
    std::size_t index) {
  // FlexNode-First: No upgrade check needed, always using FlexNode
  /* === Original upgrade logic (preserved) ===
  if (!m_useFlexNode && childNeedsFlexNode(childComponentInstance)) {
    upgradeToFlexNode();
  }
  */

  CppComponentInstance::onChildInserted(childComponentInstance, index);
  if (m_props->removeClippedSubviews && !m_parent.expired()) {
    return;
  }
  insertChildToCurrentNode(
      childComponentInstance->getLocalRootArkUINode(), index);
}

void ViewComponentInstance::onChildRemoved(
    ComponentInstance::Shared const& childComponentInstance) {
  CppComponentInstance::onChildRemoved(childComponentInstance);
  m_childrenClippedState.erase(childComponentInstance->getTag());
  removeChildFromCurrentNode(childComponentInstance->getLocalRootArkUINode());
}

void ViewComponentInstance::onHoverIn() {
  if (m_eventEmitter != nullptr) {
    m_eventEmitter->dispatchEvent(
        "pointerEnter", [=](facebook::jsi::Runtime& runtime) {
          auto payload = facebook::jsi::Object(runtime);
          return payload;
        });
  }
}

void ViewComponentInstance::onHoverOut() {
  if (m_eventEmitter != nullptr) {
    m_eventEmitter->dispatchEvent(
        "pointerLeave", [=](facebook::jsi::Runtime& runtime) {
          auto payload = facebook::jsi::Object(runtime);
          return payload;
        });
  }
}

void ViewComponentInstance::setIsJSResponder(bool isJSResponder) {
  m_isJSResponder = isJSResponder;
}

bool ViewComponentInstance::isJSResponder() const {
  return m_isJSResponder;
}

void ViewComponentInstance::onPropsChanged(SharedConcreteProps const& props) {
  // Initialize node type before applying props
  initializeNode(props.get());

  CppComponentInstance::onPropsChanged(props);

  if (!props->removeClippedSubviews && !m_childrenClippedState.empty()) {
    restoreClippedSubviews();
  }

  // Apply focusable to the current node
  if (props->accessible) {
    if (m_useFlexNode && m_flexNode) {
      m_flexNode->setFocusable(props->accessible);
    } else if (m_customNode) {
      m_customNode->setFocusable(props->accessible);
    }
  } else if (props->rawProps.count("focusable") > 0) {
    bool focusable = props->rawProps["focusable"].asBool();
    if (m_useFlexNode && m_flexNode) {
      m_flexNode->setFocusable(focusable);
    } else if (m_customNode) {
      m_customNode->setFocusable(focusable);
    }
  }
}

bool ViewComponentInstance::isViewClipped(
    const ComponentInstance::Shared& child,
    facebook::react::Point currentOffset,
    facebook::react::Rect parentBoundingBox) {
  auto scrollRectOrigin =
      facebook::react::Point{currentOffset.x, currentOffset.y};
  auto scrollRect =
      facebook::react::Rect{scrollRectOrigin, parentBoundingBox.size};

  return !rnoh::rectIntersects(scrollRect, child->getLayoutMetrics().frame);
}

void ViewComponentInstance::restoreClippedSubviews() {
  size_t i = 0;
  for (const auto& child : m_children) {
    auto tag = child->getTag();
    if (auto it = m_childrenClippedState.find(tag);
        it != m_childrenClippedState.end() && it->second) {
      insertChildToCurrentNode(child->getLocalRootArkUINode(), i);
      it->second = false;
    }
    i++;
  }
}

void ViewComponentInstance::updateClippedSubviews(bool childrenChange) {
  auto parent = m_parent.lock();
  if (!m_props->removeClippedSubviews || !parent) {
    return;
  }

  auto currentOffset = parent->getCurrentOffset();
  auto parentBoundingBox = parent->getBoundingBox();
  if (m_previousOffset == currentOffset && !childrenChange) {
    return;
  }

  m_previousOffset = currentOffset;

  size_t nextChildIndex = 0;
  for (const auto& child : m_children) {
    auto tag = child->getTag();
    bool childClipped = isViewClipped(child, currentOffset, parentBoundingBox);
    auto it = m_childrenClippedState.find(tag);
    bool wasChildClipped =
        it == m_childrenClippedState.end() || it->second != childClipped;

    if (wasChildClipped) {
      m_childrenClippedState.insert_or_assign(tag, childClipped);
      if (childClipped) {
        removeChildFromCurrentNode(child->getLocalRootArkUINode());
      } else {
        insertChildToCurrentNode(
            child->getLocalRootArkUINode(), nextChildIndex);
      }
    }

    if (!childClipped) {
      nextChildIndex++;
    }
  }
}

void ViewComponentInstance::onFinalizeUpdates() {
  CppComponentInstance::onFinalizeUpdates();
  if (!m_props->removeClippedSubviews) {
    return;
  }
  updateClippedSubviews(true);
}

void ViewComponentInstance::onClick() {
  if (m_eventEmitter != nullptr) {
    m_eventEmitter->dispatchEvent(
        "click", [=](facebook::jsi::Runtime& runtime) {
          auto payload = facebook::jsi::Object(runtime);
          return payload;
        });
  }
}

ArkUINode& ViewComponentInstance::getLocalRootArkUINode() {
  return getCurrentNode();
}

bool ViewComponentInstance::shouldApplyLayoutRect() const {
  if (!m_isDirectBinding) {
    // 非 DirectBinding：始终需要 setLayoutRect
    return true;
  }

  // [方案变更] CustomNode 方案：DirectBinding 也走 setLayoutRect
  // 布局由自实现 Flex 算法计算，通过 setLayoutRect 应用
  if (!m_useFlexNode) {
    return true;
  }

  /* === 原 FlexNode 逻辑（保留，不删除）===
  // FlexNode (ARKUI_NODE_FLEX) has a built-in Flex layout engine.
  // For relatively-positioned children, the Flex engine handles positioning.
  // Calling setLayoutRect (NODE_LAYOUT_RECT) conflicts with the Flex engine.
  // Only absolute-positioned nodes need setLayoutRect for explicit positioning.
  if (m_props) {
    const auto& yogaStyle = m_props->yogaStyle;
    if (yogaStyle.positionType() == facebook::yoga::PositionType::Absolute) {
      return true;
    }
  }
  return false;
  */

  return false;  // 不会执行到这里（m_useFlexNode=false）
}

void ViewComponentInstance::onLayoutChanged(
    const facebook::react::LayoutMetrics& layoutMetrics) {
  auto maybeLocalRoot = maybeGetLocalRoot();
  if (!maybeLocalRoot) {
    return;
  }
  auto& localRoot = *maybeLocalRoot;

  // [方案变更] CustomNode 方案：
  // 对 DirectBinding 相对定位子节点，不使用 setLayoutRect（NODE_LAYOUT_RECT），
  // 因为 NODE_LAYOUT_RECT 会覆盖父容器 FlexLayout 的 layoutNode(child, x, y) 定位，
  // 导致所有子节点都在 (0,0) 位置重叠。
  // 改为只更新 measuredSize 缓存 + markDirty，让父容器的 FlexMeasure/FlexLayout
  // 通过 measureNode/layoutNode 管理子节点的尺寸和位置。
  if (shouldApplyLayoutRect()) {
    if (m_isDirectBinding && m_customNode) {
      auto parent = getParent().lock();
      if (parent) {
        // Relative child of a CustomNode parent:
        // Only update measured size cache, let parent position us via layoutNode
        auto sf = layoutMetrics.pointScaleFactor;
        int32_t w = static_cast<int32_t>(layoutMetrics.frame.size.width * sf + 0.5);
        int32_t h = static_cast<int32_t>(layoutMetrics.frame.size.height * sf + 0.5);
        m_customNode->updateMeasuredSize(w, h);
        // Mark dirty to trigger parent re-measure/re-layout
        localRoot.markDirty();
        DLOG(INFO) << "[FlexDbg] ViewCI::onLayoutChanged tag=" << getTag()
                  << " updateMeasuredSize(" << w << "," << h << ")+markDirty"
                  << " frame=(" << layoutMetrics.frame.origin.x << "," << layoutMetrics.frame.origin.y
                  << " " << layoutMetrics.frame.size.width << "x" << layoutMetrics.frame.size.height << ")"
                  << " sf=" << sf;
      } else {
        // No parent (standalone/root-level): use setLayoutRect
        DLOG(INFO) << "[FlexDbg] ViewCI::onLayoutChanged tag=" << getTag()
                  << " setLayoutRect (no parent)"
                  << " frame=(" << layoutMetrics.frame.origin.x << "," << layoutMetrics.frame.origin.y
                  << " " << layoutMetrics.frame.size.width << "x" << layoutMetrics.frame.size.height << ")"
                  << " sf=" << layoutMetrics.pointScaleFactor;
        localRoot.setLayoutRect(
            layoutMetrics.frame.origin,
            layoutMetrics.frame.size,
            layoutMetrics.pointScaleFactor);
      }
    } else {
      // Non-DirectBinding or no CustomNode: use setLayoutRect as before
      DLOG(INFO) << "[FlexDbg] ViewCI::onLayoutChanged tag=" << getTag()
                << " setLayoutRect (non-DB)"
                << " frame=(" << layoutMetrics.frame.origin.x << "," << layoutMetrics.frame.origin.y
                << " " << layoutMetrics.frame.size.width << "x" << layoutMetrics.frame.size.height << ")"
                << " sf=" << layoutMetrics.pointScaleFactor;
      localRoot.setLayoutRect(
          layoutMetrics.frame.origin,
          layoutMetrics.frame.size,
          layoutMetrics.pointScaleFactor);
    }
  }
  /* === 原 FlexNode 分支逻辑（保留，不删除）===
  else {
    DLOG(INFO) << "[MeasureDiag] ViewCI::onLayoutChanged tag=" << getTag()
              << " shouldApplyLayoutRect=false -> setSize";
    // For FlexNode with relative positioning:
    // Only apply size, let FlexNode's layout engine handle position
    localRoot.setSize({
        static_cast<float>(layoutMetrics.frame.size.width),
        static_cast<float>(layoutMetrics.frame.size.height)
    });
  }
  */

  // Apply transform
  auto transform = m_props->resolveTransform(layoutMetrics);
  localRoot.setTransform(transform, layoutMetrics.pointScaleFactor);

  // Update shadow if pixel density changed
  if (layoutMetrics.pointScaleFactor != m_layoutMetrics.pointScaleFactor) {
    localRoot.setShadow(
        m_props->shadowColor,
        m_props->shadowOffset,
        m_props->shadowOpacity,
        m_props->shadowRadius,
        layoutMetrics.pointScaleFactor);
  }

  // Update layout direction if changed
  if (layoutMetrics.layoutDirection != m_layoutMetrics.layoutDirection) {
    ArkUI_Direction direction =
        convertLayoutDirection(layoutMetrics.layoutDirection);
    localRoot.setDirection(direction);
  }

  markBoundingBoxAsDirty();
}

// ============================================================================
// onCustomMeasure / onCustomLayout — Self-implemented Flex layout
// Collects Flex properties from RN props and children, then delegates
// to FlexMeasure/FlexLayout in CustomFlexLayout.cpp.
// ============================================================================

void ViewComponentInstance::onCustomMeasure(
    ArkUI_NodeCustomEvent* event) {
  if (!m_isDirectBinding || !m_customNode) return;

  // === FAST PATH: leaf node with fixed width + height ===
  // No children + both dimensions are explicit Point values
  // → skip constraint extraction, flex context setup, and FlexMeasure entirely.
  if (m_children.empty() && m_props) {
    const auto& yogaStyle = m_props->yogaStyle;
    auto widthDim = yogaStyle.dimension(facebook::yoga::Dimension::Width);
    auto heightDim = yogaStyle.dimension(facebook::yoga::Dimension::Height);
    bool hasFixedWidth = widthDim.unit() == facebook::yoga::Unit::Point &&
        widthDim.value().isDefined() && widthDim.value().unwrap() > 0;
    bool hasFixedHeight = heightDim.unit() == facebook::yoga::Unit::Point &&
        heightDim.value().isDefined() && heightDim.value().unwrap() > 0;
    if (hasFixedWidth && hasFixedHeight) {
      float sf = resolveScaleFactor();
      int32_t w = static_cast<int32_t>(widthDim.value().unwrap() * sf);
      int32_t h = static_cast<int32_t>(heightDim.value().unwrap() * sf);
      auto* nodeApi = NativeNodeApi::getInstance();
      nodeApi->setMeasuredSize(
          m_customNode->getArkUINodeHandle(), w, h);
      DLOG(INFO) << "[FlexDbg] ViewCI::onCustomMeasure FAST PATH tag="
                << getTag() << " leaf+fixed " << w << "x" << h;
      return;
    }

    // === FAST PATH B: leaf node with non-fixed size (flex:1, percent, auto) ===
    // No children → no FlexMeasure needed. Use constraint max as measured size.
    // This covers flex:1, percentage width/height, and auto-sized leaf Views.
    auto* constraint =
        OH_ArkUI_NodeCustomEvent_GetLayoutConstraintInMeasure(event);
    if (constraint) {
      int32_t w = OH_ArkUI_LayoutConstraint_GetMaxWidth(constraint);
      int32_t h = OH_ArkUI_LayoutConstraint_GetMaxHeight(constraint);
      auto* nodeApi = NativeNodeApi::getInstance();
      nodeApi->setMeasuredSize(
          m_customNode->getArkUINodeHandle(), w, h);
      DLOG(INFO) << "[FlexDbg] ViewCI::onCustomMeasure FAST PATH B tag="
                << getTag() << " leaf+constraint " << w << "x" << h;
      return;
    }
  }

  // === Normal path: need FlexMeasure ===
  auto* constraint =
      OH_ArkUI_NodeCustomEvent_GetLayoutConstraintInMeasure(event);
  if (!constraint) {
    DLOG(WARNING) << "[ViewCI] onCustomMeasure: null constraint, tag="
                 << getTag();
    return;
  }

  auto* nodeApi = NativeNodeApi::getInstance();
  auto containerHandle = m_customNode->getArkUINodeHandle();

  // Mark dirty so FlexMeasure won't use stale cache.
  m_flexCtx.childrenDirty = true;

  float sf = resolveScaleFactor();
  m_flexCtx.scaleFactor = sf;

  // === Collect container flex properties from m_props ===
  if (m_props) {
    const auto& yogaStyle = m_props->yogaStyle;

    // flexDirection
    auto fd = yogaStyle.flexDirection();
    switch (fd) {
      case facebook::yoga::FlexDirection::Row:
        m_flexCtx.flexDirection = CustomFlexDirection::Row;
        break;
      case facebook::yoga::FlexDirection::RowReverse:
        m_flexCtx.flexDirection = CustomFlexDirection::RowReverse;
        break;
      case facebook::yoga::FlexDirection::Column:
        m_flexCtx.flexDirection = CustomFlexDirection::Column;
        break;
      case facebook::yoga::FlexDirection::ColumnReverse:
        m_flexCtx.flexDirection = CustomFlexDirection::ColumnReverse;
        break;
    }

    // flexWrap
    auto fw = yogaStyle.flexWrap();
    switch (fw) {
      case facebook::yoga::Wrap::NoWrap:
        m_flexCtx.flexWrap = CustomFlexWrap::NoWrap;
        break;
      case facebook::yoga::Wrap::Wrap:
        m_flexCtx.flexWrap = CustomFlexWrap::Wrap;
        break;
      case facebook::yoga::Wrap::WrapReverse:
        m_flexCtx.flexWrap = CustomFlexWrap::WrapReverse;
        break;
    }

    // justifyContent
    auto jc = yogaStyle.justifyContent();
    switch (jc) {
      case facebook::yoga::Justify::FlexStart:
        m_flexCtx.justifyContent = CustomJustifyContent::FlexStart;
        break;
      case facebook::yoga::Justify::Center:
        m_flexCtx.justifyContent = CustomJustifyContent::Center;
        break;
      case facebook::yoga::Justify::FlexEnd:
        m_flexCtx.justifyContent = CustomJustifyContent::FlexEnd;
        break;
      case facebook::yoga::Justify::SpaceBetween:
        m_flexCtx.justifyContent = CustomJustifyContent::SpaceBetween;
        break;
      case facebook::yoga::Justify::SpaceAround:
        m_flexCtx.justifyContent = CustomJustifyContent::SpaceAround;
        break;
      case facebook::yoga::Justify::SpaceEvenly:
        m_flexCtx.justifyContent = CustomJustifyContent::SpaceEvenly;
        break;
    }

    // alignItems
    auto ai = yogaStyle.alignItems();
    switch (ai) {
      case facebook::yoga::Align::Auto:
      case facebook::yoga::Align::Stretch:
        m_flexCtx.alignItems = CustomAlignItems::Stretch;
        break;
      case facebook::yoga::Align::FlexStart:
        m_flexCtx.alignItems = CustomAlignItems::FlexStart;
        break;
      case facebook::yoga::Align::Center:
        m_flexCtx.alignItems = CustomAlignItems::Center;
        break;
      case facebook::yoga::Align::FlexEnd:
        m_flexCtx.alignItems = CustomAlignItems::FlexEnd;
        break;
      case facebook::yoga::Align::Baseline:
        m_flexCtx.alignItems = CustomAlignItems::Baseline;
        break;
      default:
        m_flexCtx.alignItems = CustomAlignItems::Stretch;
        break;
    }

    // Padding (dp → px: ArkUI constraint/measureNode work in px)
    m_flexCtx.paddingLeft = DirectNodeLayoutHelper::getEdgeValue(
        yogaStyle, facebook::yoga::Edge::Left, false) * sf;
    m_flexCtx.paddingTop = DirectNodeLayoutHelper::getEdgeValue(
        yogaStyle, facebook::yoga::Edge::Top, false) * sf;
    m_flexCtx.paddingRight = DirectNodeLayoutHelper::getEdgeValue(
        yogaStyle, facebook::yoga::Edge::Right, false) * sf;
    m_flexCtx.paddingBottom = DirectNodeLayoutHelper::getEdgeValue(
        yogaStyle, facebook::yoga::Edge::Bottom, false) * sf;

    // Gap (dp → px)
    auto rowGap = yogaStyle.gap(facebook::yoga::Gutter::Row);
    auto colGap = yogaStyle.gap(facebook::yoga::Gutter::Column);
    auto allGap = yogaStyle.gap(facebook::yoga::Gutter::All);
    m_flexCtx.rowGap = 0.0f;
    m_flexCtx.columnGap = 0.0f;
    if (rowGap.unit() == facebook::yoga::Unit::Point &&
        rowGap.value().isDefined()) {
      m_flexCtx.rowGap = rowGap.value().unwrap() * sf;
    } else if (allGap.unit() == facebook::yoga::Unit::Point &&
               allGap.value().isDefined()) {
      m_flexCtx.rowGap = allGap.value().unwrap() * sf;
    }
    if (colGap.unit() == facebook::yoga::Unit::Point &&
        colGap.value().isDefined()) {
      m_flexCtx.columnGap = colGap.value().unwrap() * sf;
    } else if (allGap.unit() == facebook::yoga::Unit::Point &&
               allGap.value().isDefined()) {
      m_flexCtx.columnGap = allGap.value().unwrap() * sf;
    }
  }

  // === Collect children flex properties ===
  m_flexCtx.children.clear();
  m_flexCtx.children.reserve(m_children.size());

  DLOG(INFO) << "[FlexDbg] ViewCI::onCustomMeasure tag=" << getTag()
            << " sf=" << m_flexCtx.scaleFactor
            << " dir=" << static_cast<int>(m_flexCtx.flexDirection)
            << " wrap=" << static_cast<int>(m_flexCtx.flexWrap)
            << " pad=[" << m_flexCtx.paddingLeft << "," << m_flexCtx.paddingTop
            << "," << m_flexCtx.paddingRight << "," << m_flexCtx.paddingBottom << "]"
            << " gap=[row=" << m_flexCtx.rowGap << ",col=" << m_flexCtx.columnGap << "]"
            << " align=" << static_cast<int>(m_flexCtx.alignItems)
            << " justify=" << static_cast<int>(m_flexCtx.justifyContent)
            << " childCount=" << m_children.size();

  // Helper: extract dp value from yoga style length, return -1 if not a point value
  auto getPointDp = [](const auto& styleLength) -> float {
    if (styleLength.unit() == facebook::yoga::Unit::Point &&
        styleLength.value().isDefined()) {
      return styleLength.value().unwrap();
    }
    return -1.0f;
  };

  // Helper: check if a yoga style length has an explicit positive value (Point or Percent)
  auto hasExplicitValue = [](const auto& styleLength) -> bool {
    return (styleLength.unit() == facebook::yoga::Unit::Point ||
            styleLength.unit() == facebook::yoga::Unit::Percent) &&
           styleLength.value().isDefined() &&
           styleLength.value().unwrap() > 0;
  };

  bool isHoriz = IsHorizontal(m_flexCtx.flexDirection);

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

      // Position type
      if (s.positionType() == facebook::yoga::PositionType::Absolute) {
        info.isAbsolute = true;
      }

      // Flex factors — must mirror Yoga's Node::resolveFlexGrow/resolveFlexShrink.
      // In RN, `flex: 1` sets yogaStyle.flex()=1 but NOT yogaStyle.flexGrow(),
      // so we must fallback to flex() shorthand (same as Yoga does internally).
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

      // Dimensions (lookup once, reuse below)
      auto widthDim = s.dimension(facebook::yoga::Dimension::Width);
      auto heightDim = s.dimension(facebook::yoga::Dimension::Height);
      auto mainDim = isHoriz ? widthDim : heightDim;
      auto crossDim = isHoriz ? heightDim : widthDim;

      // flexBasis (dp → px); auto → use child's explicit main dimension
      float basisDp = getPointDp(s.flexBasis());
      if (basisDp >= 0) {
        info.flexBasis = basisDp * sf;
      } else {
        float mainDimDp = getPointDp(mainDim);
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
        case facebook::yoga::Align::Baseline:
          info.alignSelf = CustomAlignItems::Baseline; break;
        default:
          info.alignSelf = CustomAlignItems::Auto; break;
      }

      // Min/max constraints (dp → px)
      float minW = std::max(0.0f, getPointDp(s.minDimension(facebook::yoga::Dimension::Width)) * sf);
      float maxW = getPointDp(s.maxDimension(facebook::yoga::Dimension::Width));
      maxW = (maxW >= 0) ? maxW * sf : std::numeric_limits<float>::max();
      float minH = std::max(0.0f, getPointDp(s.minDimension(facebook::yoga::Dimension::Height)) * sf);
      float maxH = getPointDp(s.maxDimension(facebook::yoga::Dimension::Height));
      maxH = (maxH >= 0) ? maxH * sf : std::numeric_limits<float>::max();

      if (isHoriz) {
        info.minMainSize = minW;  info.maxMainSize = maxW;
        info.minCrossSize = minH; info.maxCrossSize = maxH;
      } else {
        info.minMainSize = minH;  info.maxMainSize = maxH;
        info.minCrossSize = minW; info.maxCrossSize = maxW;
      }

      // Explicit cross dimension (for Stretch detection + tight constraint)
      info.hasExplicitCrossSize = hasExplicitValue(crossDim);
      float crossDimDp = getPointDp(crossDim);
      if (crossDimDp > 0) {
        info.explicitCrossSizePx = crossDimDp * sf;
      }

      // Aspect ratio
      auto ar = s.aspectRatio();
      if (ar.isDefined() && ar.unwrap() > 0) {
        info.aspectRatio = ar.unwrap();
      }

      // Percent main-axis size (for resolving in FlexMeasure)
      if (mainDim.unit() == facebook::yoga::Unit::Percent &&
          mainDim.value().isDefined() && mainDim.value().unwrap() > 0) {
        info.hasPercentMainSize = true;
        info.percentMainValue = mainDim.value().unwrap();
      }

      // Margin (dp → px) — collected to compensate for ArkUI's automatic
      // margin subtraction from constraint in measureNode.
      // For percent margins (e.g., margin: '1.5%'), resolve against container
      // width in dp. CSS spec: percent margins always resolve against the
      // inline size (width) of the containing block, regardless of direction.
      int32_t constraintMaxW = OH_ArkUI_LayoutConstraint_GetMaxWidth(constraint);
      float containerWidthDp = static_cast<float>(constraintMaxW) / sf;
      float mL = DirectNodeLayoutHelper::getEdgeValue(s, facebook::yoga::Edge::Left, true, containerWidthDp) * sf;
      float mR = DirectNodeLayoutHelper::getEdgeValue(s, facebook::yoga::Edge::Right, true, containerWidthDp) * sf;
      float mT = DirectNodeLayoutHelper::getEdgeValue(s, facebook::yoga::Edge::Top, true, containerWidthDp) * sf;
      float mB = DirectNodeLayoutHelper::getEdgeValue(s, facebook::yoga::Edge::Bottom, true, containerWidthDp) * sf;
      if (isHoriz) {
        info.marginMainStartPx = mL;  info.marginMainEndPx = mR;
        info.marginCrossStartPx = mT; info.marginCrossEndPx = mB;
      } else {
        info.marginMainStartPx = mT;  info.marginMainEndPx = mB;
        info.marginCrossStartPx = mL; info.marginCrossEndPx = mR;
      }
    }

    // Check for pre-measure cache (Phase 3 optimization).
    // ComponentInstance base class provides virtual hasPreMeasureCache();
    // TextComponentInstance overrides it to expose intrinsic size cache.
    // No need to know the concrete type — polymorphism handles it.
    if (child->hasPreMeasureCache()) {
      float intrinsicW = child->getCachedIntrinsicWidth() * sf;
      float intrinsicH = child->getCachedIntrinsicHeight() * sf;
      info.hasPreMeasureCache = true;
      if (isHoriz) {
        info.preMeasuredMainPx = intrinsicW;
        info.preMeasuredCrossPx = intrinsicH;
      } else {
        info.preMeasuredMainPx = intrinsicH;
        info.preMeasuredCrossPx = intrinsicW;
      }
      DLOG(INFO) << "[TextDbg] ViewCI tag=" << getTag()
                << " child[" << i << "] PRE-MEASURE CACHE FOUND"
                << " intrinsicW=" << child->getCachedIntrinsicWidth()
                << " intrinsicH=" << child->getCachedIntrinsicHeight()
                << " mainPx=" << info.preMeasuredMainPx
                << " crossPx=" << info.preMeasuredCrossPx;
    }

    m_flexCtx.children.push_back(std::move(info));
  }

  // Log collected children summary
  for (size_t ci = 0; ci < m_flexCtx.children.size(); ci++) {
    auto& c = m_flexCtx.children[ci];
    DLOG(INFO) << "[FlexDbg]   ViewCI tag=" << getTag() << " child[" << ci << "]"
              << " handle=" << reinterpret_cast<uintptr_t>(static_cast<ArkUI_NodeHandle>(c.nodeHandle))
              << " basis=" << c.flexBasis
              << " grow=" << c.flexGrow << " shrink=" << c.flexShrink
              << " abs=" << c.isAbsolute
              << " hasExplCross=" << c.hasExplicitCrossSize
              << " explCrossPx=" << c.explicitCrossSizePx
              << " hasPctMain=" << c.hasPercentMainSize
              << " pctMainVal=" << c.percentMainValue
              << " ar=" << c.aspectRatio
              << " margin=[" << c.marginMainStartPx << "," << c.marginMainEndPx
              << "," << c.marginCrossStartPx << "," << c.marginCrossEndPx << "]"
              << " minMain=" << c.minMainSize << " maxMain=" << c.maxMainSize;
  }

  // === Call FlexMeasure ===
  FlexMeasure(m_flexCtx, nodeApi, containerHandle, constraint);
}

void ViewComponentInstance::onCustomLayout(
    ArkUI_NodeCustomEvent* event) {
  if (!m_isDirectBinding || !m_customNode) return;

  // === Early-return guard: no children and no cached size ===
  // Skip meaningless FlexLayout call and metrics write-back loop.
  if (m_flexCtx.children.empty() &&
      m_flexCtx.cachedWidth <= 0 && m_flexCtx.cachedHeight <= 0) {
    DLOG(INFO) << "[FlexDbg] ViewCI::onCustomLayout SKIP tag=" << getTag()
              << " children=0, cachedSize=0x0";
    return;
  }

  auto* nodeApi = NativeNodeApi::getInstance();
  auto containerHandle = m_customNode->getArkUINodeHandle();

  DLOG(INFO) << "[FlexDbg] ViewCI::onCustomLayout tag=" << getTag()
            << " wrap=" << static_cast<int>(m_flexCtx.flexWrap)
            << " children=" << m_flexCtx.children.size()
            << " cachedSize=" << m_flexCtx.cachedWidth << "x" << m_flexCtx.cachedHeight;

  // FlexLayout uses the measurement results already stored in m_flexCtx
  FlexLayout(m_flexCtx, nodeApi, containerHandle);

  // After FlexLayout, update each child's m_layoutMetrics so that
  // borderRadius/transform resolve correctly (they depend on non-zero size).
  // FlexChildInfo stores sizes in px; convert to dp for m_layoutMetrics.
  float sf = m_flexCtx.scaleFactor;
  if (sf <= 0) sf = 1.0f;
  bool isHoriz = IsHorizontal(m_flexCtx.flexDirection);

  for (size_t i = 0; i < m_flexCtx.children.size() && i < m_children.size(); i++) {
    auto& childInfo = m_flexCtx.children[i];
    if (childInfo.isAbsolute) continue; // absolute children get metrics from setLayout

    float widthPx, heightPx;
    if (isHoriz) {
      widthPx = childInfo.finalMainSize;
      heightPx = childInfo.finalCrossSize;
    } else {
      widthPx = childInfo.finalCrossSize;
      heightPx = childInfo.finalMainSize;
    }

    // Convert from px to dp
    facebook::react::Size childSizeDp = {widthPx / sf, heightPx / sf};
    m_children[i]->updateLayoutMetricsSizeOnly(childSizeDp, sf);

    // Update origin (position relative to parent) for touch hit-testing.
    // Without this, computeChildPoint uses origin=(0,0) and containsPoint
    // fails for children not at the top-left corner.
    facebook::react::Point originDp = {
        childInfo.layoutXPx / sf, childInfo.layoutYPx / sf};
    m_children[i]->updateLayoutMetricsOrigin(originDp);

    DLOG(INFO) << "[FlexDbg]   Layout tag=" << getTag() << " child[" << i << "]"
              << " pos=(" << childInfo.layoutXPx << "," << childInfo.layoutYPx << ")"
              << " size=" << widthPx << "x" << heightPx
              << " dp=(" << childSizeDp.width << "x" << childSizeDp.height << ")";
  }
}

float ViewComponentInstance::resolveScaleFactor() const {
  // m_layoutMetrics.pointScaleFactor defaults to 1.0 and may not yet
  // reflect the real device density if called before onLayoutChanged.
  // Walk up the parent chain to find a valid value (>1.0).
  float sf = m_layoutMetrics.pointScaleFactor;
  if (sf <= 1.0f) {
    auto p = getParent().lock();
    while (p) {
      float parentSf = p->getLayoutMetrics().pointScaleFactor;
      if (parentSf > 1.0f) {
        sf = parentSf;
        break;
      }
      p = p->getParent().lock();
    }
  }
  if (sf <= 0) sf = 1.0f;  // ultimate fallback
  return sf;
}

} // namespace rnoh

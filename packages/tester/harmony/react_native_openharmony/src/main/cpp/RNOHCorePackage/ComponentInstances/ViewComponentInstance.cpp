/**
 * Copyright (c) 2024 Huawei Technologies Co., Ltd.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include "ViewComponentInstance.h"
#include "conversions.h"
#include "RNOH/DirectNodeLayoutHelper.h"
#include <glog/logging.h>

namespace rnoh {

// ============================================================================
// FlexNode-First Strategy:
// View components now default to FlexNode instead of CustomNode.
// CustomNode code is preserved for potential future optimizations.
// ============================================================================

bool ViewComponentInstance::shouldUseFlexNode(
    const facebook::react::ViewProps& props) {
  // FlexNode-First: Always return true
  (void)props;
  return true;
  
  /* === Original logic (preserved) ===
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
    // DirectBinding 模式：使用 FlexNode（已有实现，不改）
    m_flexNode = std::make_unique<FlexNode>(m_arkUINodeCtx);
    m_flexNode->setFlexNodeDelegate(this);
    m_useFlexNode = true;
    m_nodeInitialized = true;
  } else {
    // 非 DirectBinding 模式：始终使用 CustomNode，永不使用 FlexNode
    m_customNode = std::make_unique<CustomNode>(m_arkUINodeCtx);
    m_customNode->setCustomNodeDelegate(this);
    m_useFlexNode = false;
    m_nodeInitialized = true;
  }
  
  LOG(INFO) << "[ViewCI] Created with "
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
    LOG(ERROR) << "[ViewCI] upgradeToFlexNode: m_customNode is null, tag=" << getTag();
    return;
  }

  LOG(INFO) << "[ViewCI] tag=" << getTag() << " upgradeToFlexNode, children=" << m_children.size();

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
    }
    if (hasPercentHeight) {
      arkNode.setHeightPercent(heightDim.value().unwrap());
    }
  } else if (hasFlex || hasFlexGrow) {
    arkNode.setWidthPercent(1.0f);
    arkNode.setHeightPercent(1.0f);
    float flexValue = hasFlex ? flex.unwrap() : flexGrow.unwrap();
    arkNode.setFlexGrow(flexValue);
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

  LOG(INFO) << "[ViewCI] tag=" << getTag() << " reapplyLayoutToCurrentNode done";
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
    // 非 DirectBinding：始终需要 setLayoutRect（Yoga 绝对定位）
    return true;
  }

  // 以下为 DirectBinding 已有逻辑，不改
  if (!m_useFlexNode || !m_flexNode) {
    // CustomNode has no layout engine, needs setLayoutRect for positioning
    return true;
  }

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
}

void ViewComponentInstance::onLayoutChanged(
    const facebook::react::LayoutMetrics& layoutMetrics) {
  auto maybeLocalRoot = maybeGetLocalRoot();
  if (!maybeLocalRoot) {
    return;
  }
  auto& localRoot = *maybeLocalRoot;

  // Apply layout rect only when needed (absolute positioning or CustomNode)
  if (shouldApplyLayoutRect()) {
    localRoot.setLayoutRect(
        layoutMetrics.frame.origin,
        layoutMetrics.frame.size,
        layoutMetrics.pointScaleFactor);
  } else {
    // For FlexNode with relative positioning:
    // Only apply size, let FlexNode's layout engine handle position
    localRoot.setSize({
        static_cast<float>(layoutMetrics.frame.size.width),
        static_cast<float>(layoutMetrics.frame.size.height)
    });
  }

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

} // namespace rnoh

/**
 * Copyright (c) 2024 Huawei Technologies Co., Ltd.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include "ViewComponentInstance.h"
#include "conversions.h"
#include <glog/logging.h>

namespace rnoh {

bool ViewComponentInstance::shouldUseFlexNode(
    const facebook::react::ViewProps& props) {
  const auto& yogaStyle = props.yogaStyle;

  // Condition 1: flexWrap is not 'nowrap'
  // CustomNode's setFlexWrap is a no-op, so wrap requires FlexNode
  auto flexWrap = yogaStyle.flexWrap();
  if (flexWrap == facebook::yoga::Wrap::Wrap ||
      flexWrap == facebook::yoga::Wrap::WrapReverse) {
    LOG(INFO) << "[ViewComponentInstance] shouldUseFlexNode: flexWrap="
              << static_cast<int>(flexWrap) << " -> true";
    return true;
  }

  // Condition 2: flexDirection is not 'column'
  // CustomNode's setFlexDirection actually sets NODE_DIRECTION (text direction),
  // not flex direction, so row/row-reverse/column-reverse need FlexNode
  auto flexDirection = yogaStyle.flexDirection();
  if (flexDirection != facebook::yoga::FlexDirection::Column) {
    LOG(INFO) << "[ViewComponentInstance] shouldUseFlexNode: flexDirection="
              << static_cast<int>(flexDirection) << " -> true";
    return true;
  }

  // Condition 3: justifyContent is space-between/space-around/space-evenly
  // Stack's NODE_STACK_ALIGN_CONTENT only supports 9-grid alignment,
  // cannot handle space distribution
  auto justifyContent = yogaStyle.justifyContent();
  if (justifyContent == facebook::yoga::Justify::SpaceBetween ||
      justifyContent == facebook::yoga::Justify::SpaceAround ||
      justifyContent == facebook::yoga::Justify::SpaceEvenly) {
    LOG(INFO) << "[ViewComponentInstance] shouldUseFlexNode: justifyContent="
              << static_cast<int>(justifyContent) << " -> true";
    return true;
  }

  // Condition 4: Non-default justifyContent/alignItems combination
  // Stack will stack children on top of each other, not arrange them
  // To be safe, use FlexNode if not default values
  auto alignItems = yogaStyle.alignItems();
  if (justifyContent != facebook::yoga::Justify::FlexStart ||
      (alignItems != facebook::yoga::Align::Stretch &&
       alignItems != facebook::yoga::Align::Auto)) {
    LOG(INFO) << "[ViewComponentInstance] shouldUseFlexNode: non-default "
              << "justify/align -> true";
    return true;
  }

  return false;
}

ViewComponentInstance::ViewComponentInstance(Context context)
    : CppComponentInstance(std::move(context)) {
  // Default: create CustomNode, may switch to FlexNode later in onPropsChanged
  m_customNode = std::make_unique<CustomNode>(m_arkUINodeCtx);
  m_customNode->setCustomNodeDelegate(this);
  m_useFlexNode = false;
  m_nodeInitialized = false;

  LOG(INFO) << "[ViewComponentInstance] Constructor, tag=" << getTag()
            << ", using CustomNode (default)"
            << ", handle="
            << reinterpret_cast<uintptr_t>(m_customNode->getArkUINodeHandle());
}

void ViewComponentInstance::initializeNode(
    const facebook::react::ViewProps* props) {
  if (!props) {
    return;
  }

  bool needFlexNode = shouldUseFlexNode(*props);

  // Only switch on first initialization to avoid losing children
  if (!m_nodeInitialized) {
    m_nodeInitialized = true;

    if (needFlexNode) {
      LOG(INFO) << "[ViewComponentInstance] Initializing with FlexNode, tag="
                << getTag();

      m_flexNode = std::make_unique<FlexNode>(m_arkUINodeCtx);
      m_flexNode->setFlexNodeDelegate(this);
      m_customNode.reset();
      m_useFlexNode = true;
    } else {
      LOG(INFO) << "[ViewComponentInstance] Initializing with CustomNode, tag="
                << getTag();
      // Already using CustomNode from constructor
    }
  } else if (needFlexNode != m_useFlexNode) {
    // Log warning if props change would require different node type
    LOG(WARNING) << "[ViewComponentInstance] Props changed would require "
                 << "different node type (current: "
                 << (m_useFlexNode ? "FlexNode" : "CustomNode")
                 << ", needed: " << (needFlexNode ? "FlexNode" : "CustomNode")
                 << "), but not switching to avoid losing children. tag="
                 << getTag();
  }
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
    LOG(INFO) << "[ViewComponentInstance] childNeedsFlexNode: child tag="
              << child->getTag()
              << " has alignSelf=" << static_cast<int>(alignSelf)
              << " -> need FlexNode";
    return true;
  }

  // Optional: check other flex item properties that need Flex container
  // e.g., flexGrow, flexShrink, flexBasis in certain scenarios
  // For now, only check alignSelf

  return false;
}

void ViewComponentInstance::upgradeToFlexNode() {
  // Pre-check
  if (m_useFlexNode) {
    LOG(INFO) << "[ViewComponentInstance] upgradeToFlexNode: already using "
              << "FlexNode, tag=" << getTag();
    return;
  }

  if (!m_customNode) {
    LOG(ERROR) << "[ViewComponentInstance] upgradeToFlexNode: m_customNode "
               << "is null, tag=" << getTag();
    return;
  }

  LOG(INFO) << "[ViewComponentInstance] upgradeToFlexNode: starting upgrade, "
            << "tag=" << getTag() << ", children count=" << m_children.size();

  // 1. Collect all current child nodes' ArkUINode references
  std::vector<ArkUINode*> childNodes;
  childNodes.reserve(m_children.size());

  for (const auto& child : m_children) {
    childNodes.push_back(&child->getLocalRootArkUINode());
  }

  // 2. Remove all children from CustomNode
  for (auto* childNode : childNodes) {
    m_customNode->removeChild(*childNode);
  }

  // 3. Create new FlexNode
  m_flexNode = std::make_unique<FlexNode>(m_arkUINodeCtx);
  m_flexNode->setFlexNodeDelegate(this);

  LOG(INFO) << "[ViewComponentInstance] upgradeToFlexNode: FlexNode created, "
            << "handle="
            << reinterpret_cast<uintptr_t>(m_flexNode->getArkUINodeHandle());

  // 4. Migrate children to FlexNode (preserve original order)
  for (size_t i = 0; i < childNodes.size(); i++) {
    m_flexNode->insertChild(*childNodes[i], i);
  }

  // 5. Release CustomNode
  m_customNode.reset();

  // 6. Update state flags
  m_useFlexNode = true;

  LOG(INFO) << "[ViewComponentInstance] upgradeToFlexNode: completed, tag="
            << getTag() << ", migrated " << childNodes.size() << " children";
}

void ViewComponentInstance::onChildInserted(
    ComponentInstance::Shared const& childComponentInstance,
    std::size_t index) {
  // Dynamic upgrade check: before inserting the child,
  // check if we need to upgrade from CustomNode to FlexNode
  if (!m_useFlexNode && childNeedsFlexNode(childComponentInstance)) {
    upgradeToFlexNode();
  }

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

} // namespace rnoh

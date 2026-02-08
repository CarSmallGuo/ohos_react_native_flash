/**
 * Copyright (c) 2024 Huawei Technologies Co., Ltd.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include "RootViewComponentInstance.h"
#include "conversions.h"
#include <glog/logging.h>

namespace rnoh {
RootViewComponentInstance::RootViewComponentInstance(Context context)
    : CppComponentInstance(std::move(context)), m_flexNode(m_arkUINodeCtx) {
  LOG(INFO) << "[RootViewComponentInstance] Constructor, tag=" << getTag()
            << ", FlexNode handle=" << reinterpret_cast<uintptr_t>(m_flexNode.getArkUINodeHandle());
  m_flexNode.setFlexNodeDelegate(this);
}

void RootViewComponentInstance::onChildInserted(
    ComponentInstance::Shared const& childComponentInstance,
    std::size_t index) {
  CppComponentInstance::onChildInserted(childComponentInstance, index);
  m_flexNode.insertChild(
      childComponentInstance->getLocalRootArkUINode(), index);
}

void RootViewComponentInstance::onChildRemoved(
    ComponentInstance::Shared const& childComponentInstance) {
  CppComponentInstance::onChildRemoved(childComponentInstance);
  m_flexNode.removeChild(childComponentInstance->getLocalRootArkUINode());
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

FlexNode& RootViewComponentInstance::getLocalRootArkUINode() {
  return m_flexNode;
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
} // namespace rnoh

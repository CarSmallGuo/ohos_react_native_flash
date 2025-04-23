/**
 * Copyright (c) 2024 Huawei Technologies Co., Ltd.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include "SafeAreaViewComponentInstance.h"
#include "RNOHCorePackage/TurboModules/SafeAreaTurboModule.h"
#include "conversions.h"

namespace rnoh {
SafeAreaViewComponentInstance::SafeAreaViewComponentInstance(Context context)
    : CppComponentInstance(std::move(context)),
      ArkTSMessageHub::Observer(m_deps->arkTSMessageHub) {
  m_customNode.setCustomNodeDelegate(this);
  updateWindowSize();
  updateSafeAreaInsets(nullptr);
}

void SafeAreaViewComponentInstance::onChildInserted(
    ComponentInstance::Shared const& childComponentInstance,
    std::size_t index) {
  CppComponentInstance::onChildInserted(childComponentInstance, index);
  m_customNode.insertChild(
      childComponentInstance->getLocalRootArkUINode(), index);
}

void SafeAreaViewComponentInstance::onChildRemoved(
    ComponentInstance::Shared const& childComponentInstance) {
  CppComponentInstance::onChildRemoved(childComponentInstance);
  m_customNode.removeChild(childComponentInstance->getLocalRootArkUINode());
};

void SafeAreaViewComponentInstance::onAreaChange(ArkUIArea newArea) {
  EdgeInsets padding{};
  auto positionX = newArea.position.x;
  auto positionY = newArea.position.y;
  auto pageX = newArea.globalPosition.x;
  auto pageY = newArea.globalPosition.y;
  auto parent = m_parent.lock();
  if (parent == nullptr) {
    return;
  }
  auto parentSize = parent->getBoundingBox().size;
  auto maxInsetsBottom = std::max<float>(
      m_safeAreaInsets.bottom - parentSize.height + positionY + newArea.height,
      0);
  auto maxInsetsRight = std::max<float>(
      m_safeAreaInsets.right - parentSize.width + positionX + newArea.width, 0);
  auto oldPadding = m_state->getData().padding;
  /**
   * SafeAreaView's paddingTop behavior:
   * - Gradually reduces as SafeAreaView moves downward from screen top.
   * - Drops to 0 once SafeAreaView exits top safe area completely.
   * - Explicitly set to 0 when positionY >= m_safeAreaInsets.top.
   */
  auto maybeTop =
      positionY < m_safeAreaInsets.top ? m_safeAreaInsets.top - pageY : 0;
  auto maybeLeft =
      positionX < m_safeAreaInsets.left ? m_safeAreaInsets.left - pageX : 0;
  padding.top = maybeTop > m_safeAreaInsets.top ? m_safeAreaInsets.top
      : maybeTop > 0                            ? maybeTop
                                                : 0;
  padding.left = maybeLeft > m_safeAreaInsets.left ? m_safeAreaInsets.left
      : maybeLeft > 0                              ? maybeLeft
                                                   : 0;
  /**
   * For SafeAreaView's paddingBottom:
   * - It returns 0 when either:
   *   1. The SafeAreaView's bottom edge is above the bottom safe area boundary,
   * OR
   *   2. There's sufficient content below the SafeAreaView to fill the safe
   * area margin
   * - Otherwise, it equals:
   *   m_safeAreaInsets.bottom - (Height of other bottom content)
   * These behaviors are most noticeable when used within a ScrollView.
   */
  auto epsilon = 0.005f;
  auto isAboveBottom = pageY + newArea.height - oldPadding.bottom + epsilon <
      m_windowSize.height - m_safeAreaInsets.bottom;
  auto isInsideRight = pageX + newArea.width - oldPadding.right + epsilon <
      m_windowSize.width - m_safeAreaInsets.right;
  auto maybeBottom = isAboveBottom ? 0 : maxInsetsBottom;
  auto maybeRight = isInsideRight ? 0 : maxInsetsRight;
  // Recalculate to prevent incorrect results in flexible layouts.
  isAboveBottom = pageY + newArea.height - maybeBottom + epsilon <
      m_windowSize.height - m_safeAreaInsets.bottom;
  isInsideRight = pageX + newArea.width - maybeRight + epsilon <
      m_windowSize.width - m_safeAreaInsets.right;
  padding.bottom = isAboveBottom ? 0 : maxInsetsBottom;
  padding.right = isInsideRight ? 0 : maxInsetsRight;
  m_lastArea = newArea;
  updatePadding(padding);
}

CustomNode& SafeAreaViewComponentInstance::getLocalRootArkUINode() {
  return m_customNode;
}

void SafeAreaViewComponentInstance::updateSafeAreaInsets(
    folly::dynamic insets) {
  if (insets == nullptr) {
    auto instance = m_deps->rnInstance.lock();
    if (instance == nullptr) {
      return;
    }
    auto safeAreaTurboModule =
        instance->getTurboModule<SafeAreaTurboModule>("SafeAreaTurboModule");
    if (safeAreaTurboModule != nullptr) {
      insets = safeAreaTurboModule->callSync("getInitialInsets", {});
    }
  }
  if (insets.isObject()) {
    m_safeAreaInsets.top = insets.at("top").asDouble();
    m_safeAreaInsets.left = insets.at("left").asDouble();
    m_safeAreaInsets.right = insets.at("right").asDouble();
    m_safeAreaInsets.bottom = insets.at("bottom").asDouble();
  }
  onAreaChange(m_lastArea);
}

void SafeAreaViewComponentInstance::updateWindowSize() {
  auto displayMetrics = m_deps->displayMetricsManager->getDisplayMetrics();
  auto windowMetrics = displayMetrics.windowPhysicalPixels;
  auto width = windowMetrics.width;
  auto height = windowMetrics.height;
  auto scale = windowMetrics.scale;
  m_windowSize.width = width / scale;
  m_windowSize.height = height / scale;
}

void SafeAreaViewComponentInstance::updatePadding(EdgeInsets newPadding) {
  auto oldPadding = m_state->getData().padding;
  auto deltaPadding = newPadding - oldPadding;
  auto threshold = 0.5;
  if (std::abs(deltaPadding.left) < threshold &&
      std::abs(deltaPadding.top) < threshold &&
      std::abs(deltaPadding.right) < threshold &&
      std::abs(deltaPadding.bottom) < threshold) {
    return;
  }
  DLOG(INFO) << "SafeAreaViewComponentInstance::updatePadding";
  m_state->updateState({newPadding});
}

void SafeAreaViewComponentInstance::onMessageReceived(
    ArkTSMessage const& message) {
  if (message.name == "WINDOW_SIZE_CHANGE") {
    updateWindowSize();
  }
  if (message.name == "SAFE_AREA_INSETS_CHANGE") {
    updateSafeAreaInsets(message.payload);
  }
}
} // namespace rnoh

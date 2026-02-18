/**
 * Copyright (c) 2024 Huawei Technologies Co., Ltd.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#pragma once
#include <react/renderer/components/root/RootShadowNode.h>
#include "RNOH/CppComponentInstance.h"
#include "RNOH/arkui/CustomNode.h"
#include "RNOH/arkui/FlexNode.h"  // 保留 include，便于回退
#include "RNOH/arkui/CustomFlexLayout.h"

namespace rnoh {
class RootViewComponentInstance
    : public CppComponentInstance<facebook::react::RootShadowNode>,
      public CustomNodeDelegate {
      /* === 原 FlexNodeDelegate 继承（保留，不删除）===
      public FlexNodeDelegate {
      */
 private:
  CustomNode m_customNode;
  /* === 原 FlexNode 成员（保留，不删除）===
  FlexNode m_flexNode;
  */

  // Self-implemented Flex layout context
  FlexContainerContext m_flexCtx;

 public:
  RootViewComponentInstance(Context context);

  void onChildInserted(
      ComponentInstance::Shared const& childComponentInstance,
      std::size_t index) override;
  void onChildRemoved(
      ComponentInstance::Shared const& childComponentInstance) override;

  void onLayoutChanged(
      const facebook::react::LayoutMetrics& layoutMetrics) override;

  void onClick() override;
  void onHoverIn() override;
  void onHoverOut() override;
  CustomNode& getLocalRootArkUINode() override;
  /* === 原 FlexNode 返回类型（保留，不删除）===
  FlexNode& getLocalRootArkUINode() override;
  */

  // CustomNodeDelegate overrides for self-implemented Flex layout
  void onCustomMeasure(ArkUI_NodeCustomEvent* event) override;
  void onCustomLayout(ArkUI_NodeCustomEvent* event) override;

  bool canHandleTouch() const override {
    return false;
  }

  std::weak_ptr<UIInputEventHandler> getUIInputEventHandler() override {
    auto rnInstance = m_deps->rnInstance.lock();
    if (!rnInstance) {
      return {};
    }
    auto maybeWeakSurface = rnInstance->getSurfaceByRootTag(m_tag);
    if (!maybeWeakSurface.has_value()) {
      return {};
    }
    auto surface = maybeWeakSurface.value().lock();
    if (surface == nullptr) {
      return {};
    }
    return surface->getUIInputEventHandler();
  }
};
} // namespace rnoh

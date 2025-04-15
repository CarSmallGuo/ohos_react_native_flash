/**
 * Copyright (c) 2024 Huawei Technologies Co., Ltd.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#pragma once
#include <react/renderer/components/safeareaview/SafeAreaViewShadowNode.h>
#include "RNOH/CppComponentInstance.h"
#include "RNOH/arkui/CustomNode.h"


namespace rnoh {
using EdgeInsets = facebook::react::EdgeInsets;
using Size = facebook::react::Size;

class SafeAreaViewComponentInstance
    : public CppComponentInstance<facebook::react::SafeAreaViewShadowNode>,
      public CustomNodeDelegate,
      public ArkTSMessageHub::Observer {
 private:
  CustomNode m_customNode;
  EdgeInsets m_safeAreaInsets {};
  Size m_windowSize {};
  ArkUIArea m_lastArea;
  
  void updateWindowSize();
  void updateSafeAreaInsets(folly::dynamic insets);
  void updatePadding(EdgeInsets newPadding);

 public:
  SafeAreaViewComponentInstance(Context context);

  void onChildInserted(
      ComponentInstance::Shared const& childComponentInstance,
      std::size_t index) override;
  void onChildRemoved(
      ComponentInstance::Shared const& childComponentInstance) override;

  void onAreaChange(ArkUIArea newArea) override;

  CustomNode& getLocalRootArkUINode() override;

  // ArkTSMessageHub::Observer
  void onMessageReceived(ArkTSMessage const& message) override;
};
} // namespace rnoh
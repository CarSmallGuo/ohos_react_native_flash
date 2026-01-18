/**
 * Copyright (c) 2024 Huawei Technologies Co., Ltd.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#pragma once

#include <functional>
#include <glog/logging.h>

#include <react/renderer/components/modal/ModalHostViewState.h>
#include <react/renderer/components/root/RootShadowNode.h>
#include <react/renderer/core/LayoutableShadowNode.h>
#include <react/renderer/core/RawProps.h>
#include <react/renderer/core/ReactPrimitives.h>
#include <react/renderer/mounting/MountingCoordinator.h>
#include <react/renderer/mounting/TelemetryController.h>

#include "RNOH/MountingManager.h"
#include "RNOH/MutationsToNapiConverter.h"
#include "RNOH/ShadowViewRegistry.h"
#include "RNOH/TaskExecutor/TaskExecutor.h"

namespace rnoh {

/**
 * @Thread: MAIN
 *
 * MountingManagerArkTS is responsible for relaying the UI mutations to ArkTS
 * side
 *
 */
class MountingManagerArkTS final : public MountingManager {
 public:
  using TriggerUICallback = std::function<void(
      facebook::react::ShadowViewMutationList const& mutations)>;
  using CommandDispatcher = std::function<void(
      facebook::react::Tag tag,
      std::string const& commandName,
      folly::dynamic const args)>;
  using Shared = std::shared_ptr<MountingManagerArkTS>;

  MountingManagerArkTS(
      ShadowViewRegistry::Shared shadowViewRegistry,
      TriggerUICallback triggerUICallback,
      CommandDispatcher commandDispatcher,
      ArkTSChannel::Shared arkTSChannel)
      : shadowViewRegistry(std::move(shadowViewRegistry)),
        triggerUICallback(std::move(triggerUICallback)),
        commandDispatcher(std::move(commandDispatcher)),
        m_arkTSChannel(std::move(arkTSChannel)) {
    // 🔥 构造函数日志：验证 shadowViewRegistry 是否有效
    if (this->shadowViewRegistry) {
      LOG(INFO) << "[MountingManagerArkTS] Constructor: shadowViewRegistry is VALID ("
                << this->shadowViewRegistry.get() << ")";
    } else {
      LOG(ERROR) << "[MountingManagerArkTS] Constructor: shadowViewRegistry is NULL! "
                 << "This will cause crashes in doMount!";
    }
  }

  void willMount(MutationList const& mutations) override;

  void doMount(MutationList const& mutations) override;

  void didMount(MutationList const& mutations) override;

  void dispatchCommand(
      const facebook::react::ShadowView& shadowView,
      const std::string& commandName,
      folly::dynamic const& args) override;

  void setIsJsResponder(
      const facebook::react::ShadowView& shadowView,
      bool isJsResponder,
      bool blockNativeResponder) override;

  void updateView(
      facebook::react::Tag tag,
      folly::dynamic props,
      facebook::react::ComponentDescriptor const& componentDescriptor) override;

  void clearPreallocatedViews();

 private:
  ShadowViewRegistry::Shared shadowViewRegistry;
  TriggerUICallback triggerUICallback;
  CommandDispatcher commandDispatcher;
  ArkTSChannel::Shared m_arkTSChannel;
};

} // namespace rnoh
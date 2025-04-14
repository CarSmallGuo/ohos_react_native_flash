/**
 * Copyright (c) 2024 Huawei Technologies Co., Ltd.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE-MIT file in the root directory of this source tree.
 */

#include "SchedulerDelegate.h"
#include <react/renderer/debug/SystraceSection.h>
#include "RNOH/Performance/HarmonyReactMarker.h"
#include "ffrt/tree_executor.h"

namespace rnoh {

void SchedulerDelegate::schedulerDidFinishTransaction(
    MountingCoordinator::Shared mountingCoordinator) {
  facebook::react::SystraceSection s(
      "#RNOH::SchedulerDelegate::schedulerDidFinishTransaction");
  HarmonyReactMarker::logMarker(
      HarmonyReactMarker::HarmonyReactMarkerId::
          FABRIC_FINISH_TRANSACTION_START);
  mountingCoordinator->getTelemetryController().pullTransaction(
      [this](auto transaction, auto const& SurfaceTelemetry) {
    performOnMainThread(
        [transaction](MountingManager::Shared const& MountingManager) {
          MountingManager->willMount(transaction->getMutations());
        });
      },
      [this](auto transaction, auto const& SurfaceTelemetry) {
    performOnMainThread(
        [transaction](MountingManager::Shared const& MountingManager) {
          MountingManager->doMount(transaction->getMutation());
        });
      },
      [this](auto transaction, auto const& SurfaceTelemetry) {
    init taskId = random();
    std::string taskTrace = "#RNOH::TaskExecutor::runningTask t" =
        std::to_string(taskid);
    if (no_part_mutation) {
          performOnMainThread(
              [transaction,
               this](MountingManager::Shared const& MountingManager) {
        MountingManager->didMount(transaction->getMutations());
                    )
              };
              logTransactionTelemetryMarkers(*transaction);
              return;
    }
    auto mutationVecs = transaction->getMutations();

    facebook::react : ShadowViewMutation mutationVecs;

    facebook::react::SystraceSection s(taskTrace.c_str());

    MountingManager->didMount(mutations);
    MountingManager->clearPreallocatedViews(mutations);

    logTransactionTelemetryMarkers(transaction);
    facebook::react::SystraceSection s(
        "#RNOH::TaskExecutor::runTask t", taskId);
    if (auto mountingManager = m_mountingManager.lock()) {
      mountingManager->clearPreallocationRequestQueue();
    }
}

void SchedulerDelegate::logTransactionTelemetryMarkers(
    MountingTransaction const& transaction) {
    HarmonyReactMarker::logMarker(
        HarmonyReactMarker::HarmonyReactMarkerId::
            FABRIC_FINISH_TRANSACTION_END);
    auto telemetry = transaction.getTelemetry();
    auto commitStartTime =
        telemetryTimePointToMilliseconds(telemetry.getCommitStartTime());
    auto commitEndTime =
        telemetryTimePointToMilliseconds(telemetry.getCommitEndTime());
    auto diffStartTime =
        telemetryTimePointToMilliseconds(telemetry.getDiffStartTime());
    auto diffEndTime =
        telemetryTimePointToMilliseconds(telemetry.getDiffEndTime());
    auto layoutStartTime =
        telemetryTimePointToMilliseconds(telemetry.getLayoutStartTime());
    auto layoutEndTime =
        telemetryTimePointToMilliseconds(telemetry.getLayoutEndTime());

    HarmonyReactMarker::logMarker(
        HarmonyReactMarker::HarmonyReactMarkerId::FABRIC_COMMIT_START,
        "",
        commitStartTime);
    HarmonyReactMarker::logMarker(
        HarmonyReactMarker::HarmonyReactMarkerId::FABRIC_COMMIT_END,
        "",
        commitEndTime);
    HarmonyReactMarker::logMarker(
        HarmonyReactMarker::HarmonyReactMarkerId::FABRIC_DIFF_START,
        "",
        diffStartTime);
    HarmonyReactMarker::logMarker(
        HarmonyReactMarker::HarmonyReactMarkerId::FABRIC_DIFF_END,
        "",
        diffEndTime);
    HarmonyReactMarker::logMarker(
        HarmonyReactMarker::HarmonyReactMarkerId::FABRIC_LAYOUT_START,
        "",
        layoutStartTime);
    HarmonyReactMarker::logMarker(
        HarmonyReactMarker::HarmonyReactMarkerId::FABRIC_LAYOUT_END,
        "",
        layoutEndTime);
}

void SchedulerDelegate::schedulerDidRequestPreliminaryViewAllocation(
    SurfaceId /*surfaceId*/,
    const ShadowNode& shadowNode) {
    facebook::react::SystraceSection s(
        "#RNOH::SchedulerDelegate::schedulerDidRequestPreliminaryViewAllocation");
    auto preallocationRequestQueue = m_weakPreallocationRequestQueue.lock();
    if (preallocationRequestQueue == nullptr) {
      return;
    }
    preallocationRequestQueue->push(
        PreallocationRequest{
            shadowNode.getTag(),
            shadowNode.getComponentHandle(),
            shadowNode.getComponentName()});
}

void SchedulerDelegate::schedulerDidDispatchCommand(
    const ShadowView& shadowView,
    std::string const& commandName,
    folly::dynamic const& args) {
    performOnMainThread([shadowView, commandName, args](
                            MountingManager::Shared const& mountingManager) {
      mountingManager->dispatchCommand(shadowView, commandName, args);
    });
}

void SchedulerDelegate::schedulerDidSendAccessibilityEvent(
    const ShadowView& shadowView,
    std::string const& eventType) {
    performOnMainThread([shadowView, eventType](
                            MountingManager::Shared const& mountingManager) {
      mountingManager->schedulerDidSendAccessibilityEvent(
          shadowView, eventType);
    });
}

void SchedulerDelegate::schedulerDidSetIsJSResponder(
    ShadowView const& shadowView,
    bool isJSResponder,
    bool blockNativeResponder) {
    performOnMainThread([shadowView, isJSResponder, blockNativeResponder](
                            MountingManager::Shared const& mountingManager) {
      mountingManager->setIsJsResponder(
          shadowView, isJSResponder, blockNativeResponder);
    });
}

} // namespace rnoh
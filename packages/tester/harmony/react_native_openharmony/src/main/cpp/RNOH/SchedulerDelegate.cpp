/**
 * Copyright (c) 2024 Huawei Technologies Co., Ltd.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include "SchedulerDelegate.h"
#include <cxxreact/SystraceSection.h>
#include "MountingManager.h"
#include "RNOH/Performance/RNOHMarker.h"

namespace rnoh {
// Temporarily disabled for compilation
static bool IsParallelizationEnabled() {
  return false;
}

SchedulerDelegate::~SchedulerDelegate() {
  DLOG(INFO) << "~SchedulerDelegate";
}

void SchedulerDelegate::schedulerDidFinishTransaction(
    const std::shared_ptr<const MountingCoordinator>& /*mountingCoordinator*/) {
  // no-op, we will flush the transaction from schedulerShouldRenderTransactions
}

void logTransactionTelemetryMarkers(MountingTransaction const& transaction) {
  RNOHMarker::logMarker(
      RNOHMarker::RNOHMarkerId::FABRIC_FINISH_TRANSACTION_END);
  const auto& telemetry = transaction.getTelemetry();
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

  RNOHMarker::logMarker(
      RNOHMarker::RNOHMarkerId::FABRIC_COMMIT_START, "", commitStartTime);
  RNOHMarker::logMarker(
      RNOHMarker::RNOHMarkerId::FABRIC_COMMIT_END, "", commitEndTime);
  RNOHMarker::logMarker(
      RNOHMarker::RNOHMarkerId::FABRIC_DIFF_START, "", diffStartTime);
  RNOHMarker::logMarker(
      RNOHMarker::RNOHMarkerId::FABRIC_DIFF_END, "", diffEndTime);
  RNOHMarker::logMarker(
      RNOHMarker::RNOHMarkerId::FABRIC_LAYOUT_START, "", layoutStartTime);
  RNOHMarker::logMarker(
      RNOHMarker::RNOHMarkerId::FABRIC_LAYOUT_END, "", layoutEndTime);
}

void SchedulerDelegate::reportMount(
    const facebook::react::ShadowViewMutationList& mutations) {
  const auto& scheduler = m_scheduler.lock();
  if (!scheduler) {
    return;
  }
  std::unordered_set<SurfaceId> mountedSurfaceIds;
  for (const auto& mutation : mutations) {
    mountedSurfaceIds.insert(mutation.newChildShadowView.surfaceId);
  }
  if (!mountedSurfaceIds.empty()) {
    for (SurfaceId surfaceId : mountedSurfaceIds) {
      scheduler->reportMount(surfaceId);
    }
  }
}

void SchedulerDelegate::schedulerDidRequestPreliminaryViewAllocation(
    const ShadowNode& shadowNode) {
  facebook::react::SystraceSection s(
      "#RNOH::SchedulerDelegate::schedulerDidRequestPreliminaryViewAllocation");

  // 🔥 优先使用 DirectNodeManager（如果启用）
  auto directNodeManager = m_weakDirectNodeManager.lock();

  // 🔥 Direct Binding 状态检查日志（仅在首次调用时输出）
  static bool loggedOnce = false;
  if (!loggedOnce) {
    loggedOnce = true;
    if (directNodeManager) {
      LOG(INFO) << "[DirectBinding] SchedulerDelegate has DirectNodeManager, isEnabled="
                << (directNodeManager->isEnabled() ? "TRUE" : "FALSE");
    } else {
      LOG(INFO) << "[DirectBinding] SchedulerDelegate has NO DirectNodeManager (weak_ptr is null)";
    }
  }

  if (directNodeManager && directNodeManager->isEnabled()) {
    // DirectNodeManager 模式：直接推送预创建请求
    directNodeManager->pushPreallocationRequest(
        shadowNode.getTag(),
        shadowNode.getSurfaceId(),
        std::string(shadowNode.getComponentName()),
        shadowNode.getComponentHandle());
    
    DLOG(INFO) << "SchedulerDelegate: pushed preallocation to DirectNodeManager"
               << " tag=" << shadowNode.getTag()
               << " component=" << shadowNode.getComponentName();
    return;
  }
  
  // 原架构模式：使用 PreallocationRequestQueue
  auto preallocationRequestQueue = m_weakPreallocationRequestQueue.lock();
  if (preallocationRequestQueue == nullptr) {
    return;
  }
  preallocationRequestQueue->push({
      shadowNode.getTag(),
      shadowNode.getComponentHandle(),
      shadowNode.getComponentName(),
  });
}

void SchedulerDelegate::schedulerDidDispatchCommand(
    const ShadowView& shadowView,
    std::string const& commandName,
    folly::dynamic const& args) {
  facebook::react::SystraceSection s(
      "#RNOH::SchedulerDelegate::schedulerDidDispatchCommand");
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
    mountingManager->schedulerDidSendAccessibilityEvent(shadowView, eventType);
  });
}

void SchedulerDelegate::schedulerDidSetIsJSResponder(
    ShadowView const& shadowView,
    bool isJSResponder,
    bool blockNativeResponder) {
  facebook::react::SystraceSection s(
      "#RNOH::SchedulerDelegate::schedulerDidSetIsJSResponder");
  performOnMainThread([shadowView, isJSResponder, blockNativeResponder](
                          MountingManager::Shared const& mountingManager) {
    mountingManager->setIsJsResponder(
        shadowView, isJSResponder, blockNativeResponder);
  });
}

void SchedulerDelegate::performTransaction(
    const std::shared_ptr<const MountingCoordinator>& mountingCoordinator) {
  facebook::react::SystraceSection s(
      "#RNOH::SchedulerDelegate::performTransaction");
  // RNOH patch: DirectNodeManager 验证日志
  DLOG(INFO) << "[DirectNodeManager-Check] SchedulerDelegate::performTransaction called! "
            << "This should NOT happen in DirectNodeManager mode";
  RNOHMarker::logMarker(
      RNOHMarker::RNOHMarkerId::FABRIC_FINISH_TRANSACTION_START);
  mountingCoordinator->getTelemetryController().pullTransaction(
      [](const MountingTransaction& /*transaction*/, const facebook::react::SurfaceTelemetry& /*surfaceTelemetry*/) {},
      [this](const MountingTransaction& transaction, const facebook::react::SurfaceTelemetry& /*surfaceTelemetry*/) {
        // 🔥 修复：按值捕获 mutations，避免悬空引用
        auto mutations = transaction.getMutations();  // ⭐ 复制 mutations
        DLOG(INFO) << "[SchedulerDelegate] doMount phase: captured " << mutations.size() << " mutations";

        performOnMainThread(
            [mutations = std::move(mutations)](MountingManager::Shared const& mountingManager) {  // ⭐ 移动捕获
              DLOG(INFO) << "[SchedulerDelegate] doMount executing: " << mutations.size() << " mutations";
              mountingManager->doMount(mutations);
            });
      },
      [this](const MountingTransaction& transaction, const facebook::react::SurfaceTelemetry& /*surfaceTelemetry*/) {
        int taskId = random();
        std::string taskTrace =
            "#RNOH::TaskExecutor::runningTask t" + std::to_string(taskId);
        if (IsParallelizationEnabled()) {
          // 🔥 修复：按值捕获 mutations，避免悬空引用
          auto mutations = transaction.getMutations();  // ⭐ 复制 mutations
          DLOG(INFO) << "[SchedulerDelegate] didMount phase: captured " << mutations.size() << " mutations";

          performOnMainThread(
              [mutations = std::move(mutations),  // ⭐ 移动捕获
               this](MountingManager::Shared const& mountingManager) {
                DLOG(INFO) << "[SchedulerDelegate] didMount executing: " << mutations.size() << " mutations";
                mountingManager->didMount(mutations);
                this->reportMount(mutations);
              });
          logTransactionTelemetryMarkers(transaction);
          return;
        }
        auto allMutations = transaction.getMutations();
        facebook::react::ShadowViewMutationList sliceableMutations;
        facebook::react::ShadowViewMutationList otherMutations;
        // The reason for using 70 here is that the average time for each
        // mutation creation is about 60 microseconds,and the time for 70 is 4.2
        // milliseconds which corresponds to the length of half a frame
        size_t maxSliceSize = 70;
        std::vector<facebook::react::ShadowViewMutationList> slicesOfMutations;
        auto it = allMutations.begin();
        while (it != allMutations.end()) {
          if (it->type == facebook::react::ShadowViewMutation::Create) {
            sliceableMutations.push_back(*it);
          } else {
            otherMutations.push_back(*it);
          }
          ++it;
        }
        size_t sliceableMutationsSize = sliceableMutations.size();
        if (sliceableMutationsSize > 0) {
          slicesOfMutations.reserve(
              (sliceableMutationsSize + maxSliceSize - 1) / maxSliceSize);
          for (size_t i = 0; i < sliceableMutationsSize; i += maxSliceSize) {
            slicesOfMutations.emplace_back(
                sliceableMutations.begin() + i,
                sliceableMutations.begin() +
                    std::min(sliceableMutationsSize, i + maxSliceSize));
          }
          for (const auto& mutations : slicesOfMutations) {
            performOnMainThread(
                [mutations, this, taskTrace](
                    MountingManager::Shared const& mountingManager) {
                  facebook::react::SystraceSection s(taskTrace.c_str());
                  mountingManager->didMount(mutations);
                  this->reportMount(mutations);
                });
          }
        }
        performOnMainThread(
            [otherMutations, this, taskTrace](
                MountingManager::Shared const& mountingManager) {
              facebook::react::SystraceSection s(taskTrace.c_str());
              mountingManager->didMount(otherMutations);
              this->reportMount(otherMutations);
              mountingManager->clearPreallocatedViews();
            });
        logTransactionTelemetryMarkers(transaction);
        facebook::react::SystraceSection s(
            ("#RNOH::TaskExecutor::runTask t" + std::to_string(taskId))
                .c_str());
      });
}

void SchedulerDelegate::schedulerShouldRenderTransactions(
    const std::shared_ptr<const MountingCoordinator>& mountingCoordinator) {
  facebook::react::SystraceSection s(
      "#RNOH::SchedulerDelegate::schedulerShouldRenderTransactions");
  if (m_transactionState->transactionInFlight) {
    m_transactionState->followUpTransactionRequired = true;
    return;
  }

  do {
    m_transactionState->followUpTransactionRequired = false;
    m_transactionState->transactionInFlight = true;
    performTransaction(mountingCoordinator);
    m_transactionState->transactionInFlight = false;
  } while (m_transactionState->followUpTransactionRequired);
}

void SchedulerDelegate::setScheduler(
    std::shared_ptr<facebook::react::Scheduler> const& scheduler) {
  m_scheduler = scheduler;
}

} // namespace rnoh

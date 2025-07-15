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
#include "TextConversions.h"

namespace rnoh {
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

void SchedulerDelegate::schedulerDidRequestPreliminaryMeasurementAllocation(
    const ParagraphShadowNode& shadowNode) {
  facebook::react::SystraceSection s(
      "#RNOH::SchedulerDelegate::schedulerDidRequestPreliminaryMeasurementAllocation");
  const auto& concreteProps = shadowNode.getConcreteProps();
  if (concreteProps.paragraphAttributes.adjustsFontSizeToFit) {
    return;
  }
  m_taskExecutor->runTask(
      TaskThread::MAIN,
      [tag = shadowNode.getTag(),
       paragraphAttributes = concreteProps.paragraphAttributes,
       textAttributes = concreteProps.textAttributes,
       direction = shadowNode.getYGDirection(),
       weakPreMeasurer = m_weakPreMeasurer]() {
        if (auto preMeasurer = weakPreMeasurer.lock()) {
          preMeasurer->emplaceBuilder(
              tag, textAttributes, direction, paragraphAttributes);
        }
      });
}

void SchedulerDelegate::schedulerDidRequestPreliminaryMeasurementUpdate(
    const ParagraphShadowNode& parentShadowNode,
    const ShadowNode& childShadowNode) {
  facebook::react::SystraceSection s(
      "#RNOH::SchedulerDelegate::schedulerDidRequestPreliminaryMeasurementUpdate");
  Fragments rawFragments;
  try {
    TextConversions::getAttributedStringFragments(
        childShadowNode, {}, parentShadowNode, rawFragments);
  } catch (PreMeasureTerminated e) {
    m_taskExecutor->runTask(
        TaskThread::MAIN,
        [tag = parentShadowNode.getTag(),
         weakPreMeasurer = m_weakPreMeasurer]() {
          if (auto preMeasurer = weakPreMeasurer.lock()) {
            preMeasurer->eraseBuilder(tag);
          }
        });
    return;
  }
  m_taskExecutor->runTask(
      TaskThread::MAIN,
      [tag = parentShadowNode.getTag(),
       rawFragments = std::move(rawFragments),
       weakPreMeasurer = m_weakPreMeasurer]() {
        if (auto preMeasurer = weakPreMeasurer.lock()) {
          preMeasurer->updateBuilder(tag, rawFragments);
        }
      });
}

void SchedulerDelegate::schedulerDidRequestPreliminaryMeasurementFinalization(
    const ParagraphShadowNode& shadowNode) {
  facebook::react::SystraceSection s(
      "#RNOH::SchedulerDelegate::schedulerDidRequestPreliminaryMeasurementFinalization");
  m_taskExecutor->runTask(
      TaskThread::MAIN,
      [tag = shadowNode.getTag(), weakPreMeasurer = m_weakPreMeasurer]() {
        if (auto preMeasurer = weakPreMeasurer.lock()) {
          preMeasurer->completeBuilder(tag);
        }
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
  RNOHMarker::logMarker(
      RNOHMarker::RNOHMarkerId::FABRIC_FINISH_TRANSACTION_START);
  mountingCoordinator->getTelemetryController().pullTransaction(
      [](auto const& transaction, auto const& /*surfaceTelemetry*/) {},
      [this](auto const& transaction, auto const& surfaceTelemetry) {
        m_taskExecutor->runTask(
            TaskThread::MAIN,
            [weakMountingManager = m_mountingManager, transaction] {
              if (auto mountingManager = weakMountingManager.lock()) {
                mountingManager->doMount(transaction.getMutations());
              }
            });
      },
      [this](auto const& transaction, auto const& surfaceTelemetry) {
        int taskId = random();
        std::string taskTrace =
            "#RNOH::TaskExecutor::runningTask t" + std::to_string(taskId);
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
            m_taskExecutor->runTask(
                TaskThread::MAIN,
                [weakMountingManager = m_mountingManager,
                 mutations,
                 this,
                 taskTrace] {
                  if (auto mountingManager = weakMountingManager.lock()) {
                    facebook::react::SystraceSection s(taskTrace.c_str());
                    mountingManager->didMount(mutations);
                    this->reportMount(mutations);
                  }
                });
          }
        }
        m_taskExecutor->runTask(
            TaskThread::MAIN,
            [weakMountingManager = m_mountingManager,
             otherMutations,
             this,
             taskTrace] {
              if (auto mountingManager = weakMountingManager.lock()) {
                facebook::react::SystraceSection s(taskTrace.c_str());
                mountingManager->didMount(otherMutations);
                this->reportMount(otherMutations);
                mountingManager->clearPreallocatedViews();
              }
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
  if (auto preMeasurer = m_weakPreMeasurer.lock()) {
    preMeasurer->clear();
  }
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

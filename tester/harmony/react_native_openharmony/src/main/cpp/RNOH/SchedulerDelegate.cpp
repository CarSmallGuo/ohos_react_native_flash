/**
 * Copyright (c) 2024 Huawei Technologies Co., Ltd.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE-MIT file in the root directory of this source tree.
 */

#include "SchedulerDelegate.h"
#include <react/renderer/debug/SystraceSection.h>
#include "RNOH/Performance/HarmonyReactMarker.h"
#include <react/renderer/components/text/BaseTextShadowNode.cpp>
#include <react/renderer/components/text/ParagraphShadowNode.h>
#include <react/renderer/components/text/RawTextShadowNode.h>
#include <react/renderer/components/text/TextShadowNode.h>
#include <react/renderer/core/TraitCast.h>


namespace rnoh {

void SchedulerDelegate::schedulerDidFinishTransaction(
    MountingCoordinator::Shared mountingCoordinator) {
  facebook::react::SystraceSection s(
      "#RNOH::SchedulerDelegate::schedulerDidFinishTransaction");
  HarmonyReactMarker::logMarker(HarmonyReactMarker::HarmonyReactMarkerId::
                                    FABRIC_FINISH_TRANSACTION_START);
  mountingCoordinator->getTelemetryController().pullTransaction(
      [](auto const& transaction, auto const& surfaceTelemetry) {},
      [this](auto const& transaction, auto const& surfaceTelemetry) {
        performOnMainThread(
            [transaction](MountingManager::Shared const& mountingManager) {
              mountingManager->doMount(transaction.getMutations());
            });
      },
      [this](auto const& transaction, auto const& surfaceTelemetry) {
        int taskId = random();
        std::string taskTrace =
            "#RNOH::TaskExecutor::runningTask t" + std::to_string(taskId);
        auto mutationVecs = transaction.getMutations();
        facebook::react::ShadowViewMutationList mutationVec;
        facebook::react::ShadowViewMutationList otherMutation;
        // The reason for using 70 here is that the average time for each mutation 
        // creation is about 60 microseconds,and the time for 70 is 4.2 milliseconds, 
        // which corresponds to the length of half a frame
        size_t fragmentSize = 70;
        std::vector<facebook::react::ShadowViewMutationList> destVec;
        auto it = mutationVecs.begin();
        while (it != mutationVecs.end() ) {
            if( it->type == facebook::react::ShadowViewMutation::Create ){
                    mutationVec.push_back(*it);
               }else {
                    otherMutation.push_back(*it);
               }
            ++it;
        }
        size_t mutationSize = mutationVec.size();
        if( mutationSize > 0 ){
            destVec.reserve((mutationSize + fragmentSize - 1) / fragmentSize);
            for (size_t i = 0; i < mutationSize; i += fragmentSize) {
                    destVec.emplace_back(
                        mutationVec.begin() + i,
                        mutationVec.begin() +
                            std::min(mutationSize, i + fragmentSize));
            }
            for (const auto& mutations : destVec) {
                performOnMainThread(
                    [mutations, taskTrace](
                        MountingManager::Shared const &mountingManager) {
                    facebook::react::SystraceSection s(taskTrace.c_str());
                    mountingManager->didMount(mutations);
                });
            }
        }
        performOnMainThread(
            [otherMutation, mutationVecs, taskTrace, this](
                MountingManager::Shared const &mountingManager) {
            facebook::react::SystraceSection s(taskTrace.c_str());
            mountingManager->didMount(otherMutation);
            mountingManager->finalizeMutationUpdates(mutationVecs);
        });
        performOnMainThread(
            [otherMutation, mutationVecs, this](
                MountingManager::Shared const& mountingManager) {
                mountingManager->clearPreallocatedViews();
            });
        logTransactionTelemetryMarkers(transaction);
        facebook::react::SystraceSection s(
            "#RNOH::TaskExecutor::runTask t", taskId);
      });
        if (auto mountingManager = m_mountingManager.lock()) {
            mountingManager->clearPreallocationRequestQueue();
        }
}

void SchedulerDelegate::logTransactionTelemetryMarkers(
    MountingTransaction const& transaction) {
  HarmonyReactMarker::logMarker(
      HarmonyReactMarker::HarmonyReactMarkerId::FABRIC_FINISH_TRANSACTION_END);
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
    SurfaceId surfaceId,
    const ShadowNode& shadowNode) {
  facebook::react::SystraceSection s(
      "#RNOH::SchedulerDelegate::schedulerDidRequestPreliminaryViewAllocation");
  if (enablePreliminaryMeasurement && std::string(shadowNode.getComponentName()) == ParagraphComponentName) {
    auto paragraphShadowNode = traitCast<ParagraphShadowNode const *>(&shadowNode);
    performOnMainThread([
        weakTextMeasurer = m_weakTextMeasurer,
        surfaceId = surfaceId,
        tag = shadowNode.getTag(),
        concreteProps = paragraphShadowNode->getConcreteProps()]
          (MountingManager::Shared const& mountingManager) {
      if (auto textMeasurer = weakTextMeasurer.lock()) {
        textMeasurer->createParagraphContentPreliminarily(surfaceId, tag, concreteProps);
      }
    });
  }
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

void SchedulerDelegate::schedulerDidRequestPreliminaryFragmentAppending(
    const ShadowNode &parentShadowNode,
    const ShadowNode &childShadowNode) {
  facebook::react::SystraceSection s(
      "#RNOH::SchedulerDelegate::schedulerDidRequestPreliminaryFragmentAppending");

  if (enablePreliminaryMeasurement && std::string(parentShadowNode.getComponentName()) == ParagraphComponentName) {
    buildAttributedStringPreliminarily(parentShadowNode, childShadowNode);
  }
  if (enablePreliminaryMeasurement && std::string(childShadowNode.getComponentName()) == ParagraphComponentName) {
    performOnMainThread([
        weakTextMeasurer = m_weakTextMeasurer,
        surfaceId = childShadowNode.getSurfaceId(),
        tag = childShadowNode.getTag()]
          (MountingManager::Shared const& mountingManager) {
      if (auto textMeasurer = weakTextMeasurer.lock()) {
        textMeasurer->layoutTypographyPreliminarily(surfaceId, tag);
      }
    });
  }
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
      mountingManager->schedulerDidSendAccessibilityEvent(shadowView, eventType);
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

void SchedulerDelegate::buildAttributedStringPreliminarily(
    const ShadowNode &parentShadowNode,
    const ShadowNode &childShadowNode,
    const TextAttributes &mask) {
    auto paragraphShadowNode = traitCast<ParagraphShadowNode const *>(&parentShadowNode);
    // BaseTextShadowNode::buildAttributedString

    // RawShadowNode
    if (std::string(childShadowNode.getComponentName()) == RawTextComponentName) {
      auto rawTextShadowNode =
        traitCast<RawTextShadowNode const *>(&childShadowNode);
      performOnMainThread([
          weakTextMeasurer = m_weakTextMeasurer,
          surfaceId = parentShadowNode.getSurfaceId(),
          parentTag = parentShadowNode.getTag(),
          paragraphShadowView = shadowViewFromShadowNode(*paragraphShadowNode),
          text = rawTextShadowNode->getConcreteProps().text,
          mask = mask]
            (MountingManager::Shared const& mountingManager) {
        if (auto textMeasurer = weakTextMeasurer.lock()) {
          textMeasurer->appendFragmentPreliminarily(surfaceId, parentTag, text, paragraphShadowView, mask);
        }
      });
      return;
    }

    // TextShadowNode
    if (std::string(childShadowNode.getComponentName()) == TextComponentName) {
      auto textShadowNode =
        traitCast<TextShadowNode const *>(&childShadowNode);
      auto localMask = mask;
      localMask.apply(textShadowNode->getConcreteProps().textAttributes);
      for (auto const &childNode : textShadowNode->getChildren()) {
        buildAttributedStringPreliminarily(parentShadowNode, *childNode, localMask);
      }
      return;
    }

    // Any *other* kind of ShadowNode
    performOnMainThread([
        weakTextMeasurer = m_weakTextMeasurer,
        surfaceId = parentShadowNode.getSurfaceId(),
        parentTag = parentShadowNode.getTag(),
        shadowView = shadowViewFromShadowNode(childShadowNode),
        text = AttributedString::Fragment::AttachmentCharacter(),
        mask = mask]
          (MountingManager::Shared const& mountingManager) {
      if (auto textMeasurer = weakTextMeasurer.lock()) {
        textMeasurer->appendFragmentPreliminarily(surfaceId, parentTag, text, shadowView, mask);
      }
    });
}

} // namespace rnoh
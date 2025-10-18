// SchedulerDelegate.cpp  ——  delete/remove 优先 + insert&update 合批（防闪烁）+ 每父每批限流

#include "SchedulerDelegate.h"
#include <react/renderer/debug/SystraceSection.h>
#include "RNOH/Performance/HarmonyReactMarker.h"
#include "extras/ApiVersionCheck.h"

#include <thread>
#include <chrono>
#include <unordered_map>
#include <unordered_set>
#include <deque>

namespace rnoh {

using facebook::react::ShadowViewMutation;
using facebook::react::ShadowViewMutationList;

// 固定分片（给 create 用）
static inline std::vector<ShadowViewMutationList>
splitIntoBatchesFixed(const ShadowViewMutationList& src, size_t fragmentSize) {
  std::vector<ShadowViewMutationList> out;
  const size_t n = src.size();
  if (n == 0) return out;
  out.reserve((n + fragmentSize - 1) / fragmentSize);
  for (size_t i = 0; i < n; i += fragmentSize) {
    ShadowViewMutationList batch;
    batch.reserve(std::min(fragmentSize, n - i));
    for (size_t j = i; j < std::min(n, i + fragmentSize); ++j) {
      batch.push_back(src[j]);
    }
    out.emplace_back(std::move(batch));
  }
  return out;
}

/**
 * other（非 Create）分批策略：
 *  - 合批：Insert(child) 尽量“吞”其后紧邻、同 tag 的 Update 一起进同一批；
 *  - 每父每批限流：perParentInsertCap（默认 1）；
 *  - 就绪约束：Update 仅在“已 attach 或本批将 attach”时进入批；（Delete/Remove 不再做就绪门槛）
 *  - 批内排序：Delete/Remove -> Insert -> 其余(Update/Command)（减少“半成品可见”，旧视图先消失）
 *  - Delete 每批上限：deleteCapPerBatch（默认 50，按需调整或设很大）
 *  - 不改变全局顺序，只会把超出限额/不满足就绪的项延后到后续批
 */
static inline std::vector<ShadowViewMutationList>
buildOtherBatchesSmart(const ShadowViewMutationList& other,
                       size_t cap,
                       int perParentInsertCap = 1,
                       int deleteCapPerBatch = 50) {
  std::vector<ShadowViewMutationList> batches;
  const size_t n = other.size();
  if (n == 0 || cap == 0) return batches;

  std::vector<char> consumed(n, 0);
  size_t remaining = n;

  // 跨批记录：此前批已 attach 的节点
  std::unordered_set<int64_t> attachedNodes;

  auto flush = [&](ShadowViewMutationList& cur) {
    if (cur.empty()) return;

    // 批内稳定排序：Delete/Remove -> Insert -> 其它（都保持相对顺序）
    ShadowViewMutationList dels, inserts, rest;
    dels.reserve(cur.size());
    inserts.reserve(cur.size());
    rest.reserve(cur.size());

    for (auto const& m : cur) {
      if (m.type == ShadowViewMutation::Insert) inserts.push_back(m);
      else if (m.type == ShadowViewMutation::Delete || m.type == ShadowViewMutation::Remove) dels.push_back(m);
      else rest.push_back(m);
    }

    ShadowViewMutationList ordered; ordered.reserve(cur.size());
    for (auto& m : dels)    ordered.push_back(m);
    for (auto& m : inserts) ordered.push_back(m);
    for (auto& m : rest)    ordered.push_back(m);

    // 本批完成后，标记本批 insert 的 child 为已 attach
    for (auto const& m : inserts) {
      attachedNodes.insert(m.newChildShadowView.tag);
    }

    batches.emplace_back(std::move(ordered));
    cur.clear();
  };

  while (remaining > 0) {
    ShadowViewMutationList cur;
    cur.reserve(cap);

    // 批内状态
    std::unordered_map<int64_t, int> perParentCount;
    std::unordered_set<int64_t> willAttachThisBatch;
    int deleteCount = 0;

    // 顺序扫描，挑选能进当前批的
    for (size_t i = 0; i < n && cur.size() < cap; ++i) {
      if (consumed[i]) continue;
      const auto& m = other[i];

      if (m.type == ShadowViewMutation::Insert) {
        // 每父每批限流
        int64_t parentTag = m.parentShadowView.tag;
        
//        if (parentTag != 0 && attachedNodes.count(parentTag) == 0) {
//          continue; // 延后到父 attach 的下一批
//        }
        
        auto cnt = perParentCount[parentTag];
        if (cnt >= perParentInsertCap) {
          continue; // 推迟到后批
        }
        // 收下 insert
        cur.push_back(m);
        consumed[i] = 1; --remaining;
        perParentCount[parentTag] = cnt + 1;
        willAttachThisBatch.insert(m.newChildShadowView.tag);

        // 合并紧邻同 tag 的 Update
        const auto childTag = m.newChildShadowView.tag;
        for (size_t j = i + 1; j < n && cur.size() < cap; ++j) {
          if (consumed[j]) continue;
          const auto& u = other[j];
          if (u.type == ShadowViewMutation::Update && u.newChildShadowView.tag == childTag) {
            cur.push_back(u);
            consumed[j] = 1; --remaining;
          } else {
            break; // 只吞紧邻的
          }
        }
        continue;
      }

      if (m.type == ShadowViewMutation::Update) {
        // 仅在已 attach 或本批将 attach 时允许
        int64_t tag = m.newChildShadowView.tag;
        if (attachedNodes.count(tag) == 0 && willAttachThisBatch.count(tag) == 0) {
          continue; // 等它的 Insert 进批后再执行
        }
        cur.push_back(m);
        consumed[i] = 1; --remaining;
        continue;
      }

      if (m.type == ShadowViewMutation::Delete || m.type == ShadowViewMutation::Remove) {
        // 允许立即执行（不做已 attach 门槛），但做个每批上限以免小峰值
        if (deleteCount >= deleteCapPerBatch) {
          continue;
        }
        cur.push_back(m);
        consumed[i] = 1; --remaining;
        ++deleteCount;
        continue;
      }

      // 命令/其它：需要目标已 attach 或本批将 attach
      {
        int64_t tag = m.newChildShadowView.tag;
        if (attachedNodes.count(tag) == 0 && willAttachThisBatch.count(tag) == 0) {
          continue;
        }
        cur.push_back(m);
        consumed[i] = 1; --remaining;
      }
    }

    if (cur.empty()) {
      // 兜底：避免卡死——放宽约束，直接顺序塞满一批
      for (size_t i = 0; i < n && cur.size() < cap; ++i) {
        if (consumed[i]) continue;
        cur.push_back(other[i]);
        consumed[i] = 1; --remaining;
      }
    }

    flush(cur);
  }

  return batches;
}

// --------------------- 主流程 ---------------------

void SchedulerDelegate::schedulerDidFinishTransaction(MountingCoordinator::Shared mountingCoordinator) {
  facebook::react::SystraceSection s("#RNOH::SchedulerDelegate::schedulerDidFinishTransaction");
  HarmonyReactMarker::logMarker(HarmonyReactMarker::HarmonyReactMarkerId::FABRIC_FINISH_TRANSACTION_START);

  mountingCoordinator->getTelemetryController().pullTransaction(
    [](auto /*transaction*/, auto const& /*surfaceTelemetry*/) {},
    [this](auto transaction, auto const& /*surfaceTelemetry*/) {
      performOnMainThread([transaction](MountingManager::Shared const &mountingManager) {
        mountingManager->doMount(transaction->getMutations());
      });
    },
    [this](auto transaction, auto const& /*surfaceTelemetry*/) {
      int taskId = random();
//      std::string taskTrace = "#RNOH::TaskExecutor::runningTask t" + std::to_string(taskId);
      std::string taskTrace = "#RNOH::TaskExecutor::runningTask";

      auto mutationVecs = transaction->getMutations();
      ShadowViewMutationList createMutations;
      ShadowViewMutationList otherMutations;
      for (auto it = mutationVecs.begin(); it != mutationVecs.end(); ++it) {
        if (it->type == ShadowViewMutation::Create) createMutations.push_back(*it);
        else otherMutations.push_back(*it);
      }

      if (IsAtLeastApi20()) {
        facebook::react::SystraceSection s("#RNOH::SchedulerDelegate::didCreateMount");

        // 1) CREATE 分批
        const size_t createFragment = 300;
        auto createBatches = splitIntoBatchesFixed(createMutations, createFragment);
        for (const auto &mutations : createBatches) {
          performOnMainThread([mutations, taskTrace](MountingManager::Shared const &mountingManager) {
            facebook::react::SystraceSection s("SchedulerDelegate exec create ", taskTrace.c_str());
            mountingManager->didMount(mutations);
            mountingManager->clearPreallocatedViews(mutations);
          });
          std::this_thread::sleep_for(std::chrono::milliseconds(6)); // 可按需去掉
        }

        // 2) OTHER 分批（400/批 + 合并 + 限流 + 就绪 + delete 优先）
        if (!otherMutations.empty()) {
          const size_t otherFragment = 400;
          const int perParentCap = 1;       // 如需要更快铺满，可调成 2~3
          const int deleteCapPerBatch = 200; // 让旧页面更快消失；过大可能引起小峰值
          auto otherBatches = buildOtherBatchesSmart(otherMutations, otherFragment, perParentCap, deleteCapPerBatch);
          for (const auto& batch : otherBatches) {
            performOnMainThread([batch, taskTrace](MountingManager::Shared const &mountingManager) {
              facebook::react::SystraceSection s("SchedulerDelegate exec other batch ", taskTrace.c_str());
              mountingManager->didMount(batch);
            });
          }
        }

        // 3) 收尾
        performOnMainThread([mutationVecs, taskTrace, this](MountingManager::Shared const &mountingManager) {
          facebook::react::SystraceSection s("SchedulerDelegate exec finalize ", taskTrace.c_str());
          mountingManager->finalizeMutationUpdates(mutationVecs);
        });
        performOnMainThread([this](MountingManager::Shared const &mountingManager) {
          mountingManager->clearPreallocatedViews();
        });

        logTransactionTelemetryMarkers(*transaction);
      } else {
        // < API 20：保守
        const size_t createFragment = 70;
        auto createBatches = splitIntoBatchesFixed(createMutations, createFragment);
        for (const auto &mutations : createBatches) {
          performOnMainThread([mutations, taskTrace](MountingManager::Shared const &mountingManager) {
            facebook::react::SystraceSection s("SchedulerDelegate exec create ", taskTrace.c_str());
            mountingManager->didMount(mutations);
            mountingManager->clearPreallocatedViews(mutations);
          });
        }

        if (!otherMutations.empty()) {
          const size_t otherFragment = 400;
          const int perParentCap = 1;
          const int deleteCapPerBatch = 200;
          auto otherBatches = buildOtherBatchesSmart(otherMutations, otherFragment, perParentCap, deleteCapPerBatch);
          for (const auto& batch : otherBatches) {
            performOnMainThread([batch, taskTrace](MountingManager::Shared const &mountingManager) {
              facebook::react::SystraceSection s("SchedulerDelegate exec other batch", taskTrace.c_str());
              mountingManager->didMount(batch);
            });
          }
        }

        performOnMainThread([mutationVecs, taskTrace, this](MountingManager::Shared const &mountingManager) {
          facebook::react::SystraceSection s("SchedulerDelegate exec finalize ", taskTrace.c_str());
          mountingManager->finalizeMutationUpdates(mutationVecs);
        });
        performOnMainThread([this](MountingManager::Shared const &mountingManager) {
          mountingManager->clearPreallocatedViews();
        });

        logTransactionTelemetryMarkers(*transaction);
      }
    });

  if (auto mountingManager = m_mountingManager.lock()) {
    mountingManager->clearPreallocationRequestQueue();
  }
}

void SchedulerDelegate::logTransactionTelemetryMarkers(MountingTransaction const &transaction) {
  HarmonyReactMarker::logMarker(HarmonyReactMarker::HarmonyReactMarkerId::FABRIC_FINISH_TRANSACTION_END);
  auto telemetry = transaction.getTelemetry();
  auto commitStartTime = telemetryTimePointToMilliseconds(telemetry.getCommitStartTime());
  auto commitEndTime = telemetryTimePointToMilliseconds(telemetry.getCommitEndTime());
  auto diffStartTime = telemetryTimePointToMilliseconds(telemetry.getDiffStartTime());
  auto diffEndTime = telemetryTimePointToMilliseconds(telemetry.getDiffEndTime());
  auto layoutStartTime = telemetryTimePointToMilliseconds(telemetry.getLayoutStartTime());
  auto layoutEndTime = telemetryTimePointToMilliseconds(telemetry.getLayoutEndTime());

  HarmonyReactMarker::logMarker(HarmonyReactMarker::HarmonyReactMarkerId::FABRIC_COMMIT_START, "", commitStartTime);
  HarmonyReactMarker::logMarker(HarmonyReactMarker::HarmonyReactMarkerId::FABRIC_COMMIT_END, "", commitEndTime);
  HarmonyReactMarker::logMarker(HarmonyReactMarker::HarmonyReactMarkerId::FABRIC_DIFF_START, "", diffStartTime);
  HarmonyReactMarker::logMarker(HarmonyReactMarker::HarmonyReactMarkerId::FABRIC_DIFF_END, "", diffEndTime);
  HarmonyReactMarker::logMarker(HarmonyReactMarker::HarmonyReactMarkerId::FABRIC_LAYOUT_START, "", layoutStartTime);
  HarmonyReactMarker::logMarker(HarmonyReactMarker::HarmonyReactMarkerId::FABRIC_LAYOUT_END, "", layoutEndTime);
}

void SchedulerDelegate::schedulerDidRequestPreliminaryViewAllocation(SurfaceId /*surfaceId*/,
                                                                     const ShadowNode &shadowNode) {
  auto preallocationRequestQueue = m_weakPreallocationRequestQueue.lock();
  if (preallocationRequestQueue == nullptr) {
    return;
  }
  preallocationRequestQueue->push(PreallocationRequest{shadowNode.getTag(), shadowNode.getComponentHandle(),
                                                       shadowNode.getComponentName(), shadowNode.getProps()});
}

void SchedulerDelegate::schedulerDidDispatchCommand(const ShadowView &shadowView, std::string const &commandName,
                                                    folly::dynamic const &args) {
  performOnMainThread([shadowView, commandName, args](MountingManager::Shared const &mountingManager) {
    mountingManager->dispatchCommand(shadowView, commandName, args);
  });
}

void SchedulerDelegate::schedulerDidSendAccessibilityEvent(const ShadowView &shadowView, std::string const &eventType) {
  performOnMainThread([shadowView, eventType](MountingManager::Shared const &mountingManager) {
    mountingManager->schedulerDidSendAccessibilityEvent(shadowView, eventType);
  });
}

void SchedulerDelegate::schedulerDidSetIsJSResponder(ShadowView const &shadowView, bool isJSResponder,
                                                     bool blockNativeResponder) {
  performOnMainThread(
      [shadowView, isJSResponder, blockNativeResponder](MountingManager::Shared const &mountingManager) {
        mountingManager->setIsJsResponder(shadowView, isJSResponder, blockNativeResponder);
      });
}

} // namespace rnoh
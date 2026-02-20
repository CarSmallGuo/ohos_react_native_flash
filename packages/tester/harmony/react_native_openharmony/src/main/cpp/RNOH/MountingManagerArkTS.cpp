/**
 * Copyright (c) 2024 Huawei Technologies Co., Ltd.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include "RNOH/MountingManagerArkTS.h"

#include <glog/logging.h>
#include "MountingManagerArkTS.h"
#include <react/renderer/components/scrollview/ScrollViewShadowNode.h>
#include <react/renderer/components/scrollview/ScrollViewProps.h>

namespace rnoh {

using namespace facebook;

// 🔥 辅助函数：打印 ScrollView Props 详细信息
static void logScrollViewProps(const react::ShadowView& shadowView) {
  // 尝试获取 ScrollViewProps
  auto props = std::dynamic_pointer_cast<const react::ScrollViewProps>(shadowView.props);
  if (!props) {
    LOG(WARNING) << "[ScrollView-Props] Failed to cast props for tag=" << shadowView.tag;
    return;
  }

  DLOG(INFO) << "[ScrollView-Props] ========== ScrollView Props Details ==========";
  DLOG(INFO) << "[ScrollView-Props] tag=" << shadowView.tag;
  DLOG(INFO) << "[ScrollView-Props] componentName=" << shadowView.componentName;

  // 滚动配置
  DLOG(INFO) << "[ScrollView-Props] scrollEnabled=" << props->scrollEnabled;
  DLOG(INFO) << "[ScrollView-Props] horizontal=" << props->horizontal;
  DLOG(INFO) << "[ScrollView-Props] pagingEnabled=" << props->pagingEnabled;

  // 弹性和减速
  DLOG(INFO) << "[ScrollView-Props] bounces=" << props->bounces;
  DLOG(INFO) << "[ScrollView-Props] alwaysBounceHorizontal=" << props->alwaysBounceHorizontal;
  DLOG(INFO) << "[ScrollView-Props] alwaysBounceVertical=" << props->alwaysBounceVertical;
  DLOG(INFO) << "[ScrollView-Props] decelerationRate=" << props->decelerationRate;

  // 内容偏移和插入
  DLOG(INFO) << "[ScrollView-Props] contentOffset=[x=" << props->contentOffset.x
            << ", y=" << props->contentOffset.y << "]";
  DLOG(INFO) << "[ScrollView-Props] contentInset=[top=" << props->contentInset.top
            << ", left=" << props->contentInset.left
            << ", bottom=" << props->contentInset.bottom
            << ", right=" << props->contentInset.right << "]";

  // 滚动指示器
  DLOG(INFO) << "[ScrollView-Props] showsHorizontalScrollIndicator=" << props->showsHorizontalScrollIndicator;
  DLOG(INFO) << "[ScrollView-Props] showsVerticalScrollIndicator=" << props->showsVerticalScrollIndicator;
  DLOG(INFO) << "[ScrollView-Props] persistentScrollbar=" << props->persistentScrollbar;

  // 滚动事件和节流
  DLOG(INFO) << "[ScrollView-Props] scrollEventThrottle=" << props->scrollEventThrottle;

  // Snap 相关
  DLOG(INFO) << "[ScrollView-Props] snapToInterval=" << props->snapToInterval;
  DLOG(INFO) << "[ScrollView-Props] snapToStart=" << props->snapToStart;
  DLOG(INFO) << "[ScrollView-Props] snapToEnd=" << props->snapToEnd;
  DLOG(INFO) << "[ScrollView-Props] disableIntervalMomentum=" << props->disableIntervalMomentum;
  if (!props->snapToOffsets.empty()) {
    std::string offsetsStr;
    for (size_t i = 0; i < props->snapToOffsets.size(); i++) {
      offsetsStr += std::to_string(props->snapToOffsets[i]);
      if (i < props->snapToOffsets.size() - 1) offsetsStr += ", ";
    }
    DLOG(INFO) << "[ScrollView-Props] snapToOffsets=[" << offsetsStr << "]";
  }

  // 缩放
  DLOG(INFO) << "[ScrollView-Props] zoomScale=" << props->zoomScale;
  DLOG(INFO) << "[ScrollView-Props] minimumZoomScale=" << props->minimumZoomScale;
  DLOG(INFO) << "[ScrollView-Props] maximumZoomScale=" << props->maximumZoomScale;
  DLOG(INFO) << "[ScrollView-Props] pinchGestureEnabled=" << props->pinchGestureEnabled;

  // 其他配置
  DLOG(INFO) << "[ScrollView-Props] scrollsToTop=" << props->scrollsToTop;
  DLOG(INFO) << "[ScrollView-Props] directionalLockEnabled=" << props->directionalLockEnabled;
  DLOG(INFO) << "[ScrollView-Props] scrollToOverflowEnabled=" << props->scrollToOverflowEnabled;
  DLOG(INFO) << "[ScrollView-Props] isInvertedVirtualizedList=" << props->isInvertedVirtualizedList;

  // 布局信息
  auto& layoutMetrics = shadowView.layoutMetrics;
  DLOG(INFO) << "[ScrollView-Props] layoutMetrics.frame=[x=" << layoutMetrics.frame.origin.x
            << ", y=" << layoutMetrics.frame.origin.y
            << ", width=" << layoutMetrics.frame.size.width
            << ", height=" << layoutMetrics.frame.size.height << "]";
  DLOG(INFO) << "[ScrollView-Props] ==========================================";
}

void MountingManagerArkTS::willMount(MutationList const& mutations) {}

void MountingManagerArkTS::doMount(MutationList const& mutations) {
  // 🔥 防御性检查：shadowViewRegistry 是否为空
  if (!shadowViewRegistry) {
    LOG(ERROR) << "[MountingManagerArkTS] CRITICAL: shadowViewRegistry is nullptr! "
               << "Cannot process " << mutations.size() << " mutations";
    return;
  }

  DLOG(INFO) << "[MountingManagerArkTS] doMount: processing " << mutations.size() << " mutations";

  for (size_t i = 0; i < mutations.size(); i++) {
    auto& mutation = mutations[i];

    // 🔥 记录每个 mutation 的类型
    const char* mutationType = "Unknown";
    switch (mutation.type) {
      case react::ShadowViewMutation::Create:
        mutationType = "Create";
        break;
      case react::ShadowViewMutation::Delete:
        mutationType = "Delete";
        break;
      case react::ShadowViewMutation::Insert:
        mutationType = "Insert";
        break;
      case react::ShadowViewMutation::Remove:
        mutationType = "Remove";
        break;
      case react::ShadowViewMutation::Update:
        mutationType = "Update";
        break;
    }

    DLOG(INFO) << "[MountingManagerArkTS] Mutation[" << i << "/" << mutations.size()
              << "] type=" << mutationType;

    switch (mutation.type) {
      case react::ShadowViewMutation::Create: {
        const auto& newChild = mutation.newChildShadowView;
        DLOG(INFO) << "[MountingManagerArkTS] Create: tag=" << newChild.tag
                  << ", componentName=" << newChild.componentName;

        // 🔥 ScrollView 特殊打印：详细参数
        if (newChild.componentName == "ScrollView") {
          logScrollViewProps(newChild);
        }

        // 🔥 再次检查指针（双重保险）
        if (shadowViewRegistry) {
          shadowViewRegistry->setShadowView(newChild.tag, newChild);
          DLOG(INFO) << "[MountingManagerArkTS] Create: tag=" << newChild.tag << " - SUCCESS";
        } else {
          LOG(ERROR) << "[MountingManagerArkTS] Create: shadowViewRegistry became nullptr!";
        }
        break;
      }
      case react::ShadowViewMutation::Delete: {
        const auto& oldChild = mutation.oldChildShadowView;
        DLOG(INFO) << "[MountingManagerArkTS] Delete: tag=" << oldChild.tag
                  << ", componentName=" << oldChild.componentName;

        if (shadowViewRegistry) {
          shadowViewRegistry->clearShadowView(oldChild.tag);
          DLOG(INFO) << "[MountingManagerArkTS] Delete: tag=" << oldChild.tag << " - SUCCESS";
        } else {
          LOG(ERROR) << "[MountingManagerArkTS] Delete: shadowViewRegistry became nullptr!";
        }
        break;
      }
      case react::ShadowViewMutation::Insert: {
        DLOG(INFO) << "[MountingManagerArkTS] Insert: (no-op)";
        break;
      }
      case react::ShadowViewMutation::Remove: {
        DLOG(INFO) << "[MountingManagerArkTS] Remove: (no-op)";
        break;
      }
      case react::ShadowViewMutation::Update: {
        const auto& newChild = mutation.newChildShadowView;
        DLOG(INFO) << "[MountingManagerArkTS] Update: tag=" << newChild.tag
                  << ", componentName=" << newChild.componentName;

        // 🔥 ScrollView 特殊打印：详细参数
        if (newChild.componentName == "ScrollView") {
          logScrollViewProps(newChild);
        }

        if (shadowViewRegistry) {
          shadowViewRegistry->setShadowView(newChild.tag, newChild);
          DLOG(INFO) << "[MountingManagerArkTS] Update: tag=" << newChild.tag << " - SUCCESS";
        } else {
          LOG(ERROR) << "[MountingManagerArkTS] Update: shadowViewRegistry became nullptr!";
        }
        break;
      }
    }
  }

  DLOG(INFO) << "[MountingManagerArkTS] doMount: completed " << mutations.size() << " mutations";
}

void MountingManagerArkTS::didMount(MutationList const& mutations) {
  this->triggerUICallback(mutations);
}

void MountingManagerArkTS::dispatchCommand(
    const facebook::react::ShadowView& shadowView,
    const std::string& commandName,
    folly::dynamic const& args) {
  this->commandDispatcher(shadowView.tag, commandName, args);
}

void MountingManagerArkTS::setIsJsResponder(
    const facebook::react::ShadowView& shadowView,
    bool isJsResponder,
    bool blockNativeResponder) {
  folly::dynamic payload = folly::dynamic::object;
  payload["tag"] = shadowView.tag;
  payload["isJSResponder"] = isJsResponder;
  payload["blockNativeResponder"] = blockNativeResponder;
  m_arkTSChannel->postMessage("SCHEDULER_DID_SET_IS_JS_RESPONDER", payload);
}

void MountingManagerArkTS::updateView(
    facebook::react::Tag /*tag*/,
    folly::dynamic /*props*/,
    facebook::react::ComponentDescriptor const& /*componentDescriptor*/) {
  throw RNOHError("updateView is not implemented in ArkTS architecture.");
}

void MountingManagerArkTS::clearPreallocatedViews() {
  throw RNOHError("Preallocation is not implemented in ArkTS architecture.");
}

} // namespace rnoh
/**
 * Copyright (c) 2024 Huawei Technologies Co., Ltd.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include "MountingManagerCAPI.h"
#include <cxxreact/SystraceSection.h>
#include "RNOH/Performance/RNOHMarker.h"
#include <react/renderer/components/scrollview/ScrollViewShadowNode.h>
#include <react/renderer/components/scrollview/ScrollViewProps.h>

namespace rnoh {

// 🔥 辅助函数：打印 ScrollView Props 详细信息
static void logScrollViewProps(const facebook::react::ShadowView& shadowView) {
  // 尝试获取 ScrollViewProps
  auto props = std::dynamic_pointer_cast<const facebook::react::ScrollViewProps>(shadowView.props);
  if (!props) {
    LOG(WARNING) << "[CAPI-ScrollView-Props] Failed to cast props for tag=" << shadowView.tag;
    return;
  }

  DLOG(INFO) << "[CAPI-ScrollView-Props] ========== ScrollView Props Details ==========";
  DLOG(INFO) << "[CAPI-ScrollView-Props] tag=" << shadowView.tag;
  DLOG(INFO) << "[CAPI-ScrollView-Props] componentName=" << shadowView.componentName;

  // 滚动配置
  DLOG(INFO) << "[CAPI-ScrollView-Props] scrollEnabled=" << props->scrollEnabled;
  DLOG(INFO) << "[CAPI-ScrollView-Props] horizontal=" << props->horizontal;
  DLOG(INFO) << "[CAPI-ScrollView-Props] pagingEnabled=" << props->pagingEnabled;

  // 弹性和减速
  DLOG(INFO) << "[CAPI-ScrollView-Props] bounces=" << props->bounces;
  DLOG(INFO) << "[CAPI-ScrollView-Props] alwaysBounceHorizontal=" << props->alwaysBounceHorizontal;
  DLOG(INFO) << "[CAPI-ScrollView-Props] alwaysBounceVertical=" << props->alwaysBounceVertical;
  DLOG(INFO) << "[CAPI-ScrollView-Props] decelerationRate=" << props->decelerationRate;

  // 内容偏移和插入
  DLOG(INFO) << "[CAPI-ScrollView-Props] contentOffset=[x=" << props->contentOffset.x
            << ", y=" << props->contentOffset.y << "]";
  DLOG(INFO) << "[CAPI-ScrollView-Props] contentInset=[top=" << props->contentInset.top
            << ", left=" << props->contentInset.left
            << ", bottom=" << props->contentInset.bottom
            << ", right=" << props->contentInset.right << "]";

  // 滚动指示器
  DLOG(INFO) << "[CAPI-ScrollView-Props] showsHorizontalScrollIndicator=" << props->showsHorizontalScrollIndicator;
  DLOG(INFO) << "[CAPI-ScrollView-Props] showsVerticalScrollIndicator=" << props->showsVerticalScrollIndicator;
  DLOG(INFO) << "[CAPI-ScrollView-Props] persistentScrollbar=" << props->persistentScrollbar;

  // 滚动事件和节流
  DLOG(INFO) << "[CAPI-ScrollView-Props] scrollEventThrottle=" << props->scrollEventThrottle;

  // Snap 相关
  DLOG(INFO) << "[CAPI-ScrollView-Props] snapToInterval=" << props->snapToInterval;
  DLOG(INFO) << "[CAPI-ScrollView-Props] snapToStart=" << props->snapToStart;
  DLOG(INFO) << "[CAPI-ScrollView-Props] snapToEnd=" << props->snapToEnd;
  DLOG(INFO) << "[CAPI-ScrollView-Props] disableIntervalMomentum=" << props->disableIntervalMomentum;
  if (!props->snapToOffsets.empty()) {
    std::string offsetsStr;
    for (size_t i = 0; i < props->snapToOffsets.size(); i++) {
      offsetsStr += std::to_string(props->snapToOffsets[i]);
      if (i < props->snapToOffsets.size() - 1) offsetsStr += ", ";
    }
    DLOG(INFO) << "[CAPI-ScrollView-Props] snapToOffsets=[" << offsetsStr << "]";
  }

  // 缩放
  DLOG(INFO) << "[CAPI-ScrollView-Props] zoomScale=" << props->zoomScale;
  DLOG(INFO) << "[CAPI-ScrollView-Props] minimumZoomScale=" << props->minimumZoomScale;
  DLOG(INFO) << "[CAPI-ScrollView-Props] maximumZoomScale=" << props->maximumZoomScale;
  DLOG(INFO) << "[CAPI-ScrollView-Props] pinchGestureEnabled=" << props->pinchGestureEnabled;

  // 其他配置
  DLOG(INFO) << "[CAPI-ScrollView-Props] scrollsToTop=" << props->scrollsToTop;
  DLOG(INFO) << "[CAPI-ScrollView-Props] directionalLockEnabled=" << props->directionalLockEnabled;
  DLOG(INFO) << "[CAPI-ScrollView-Props] scrollToOverflowEnabled=" << props->scrollToOverflowEnabled;
  DLOG(INFO) << "[CAPI-ScrollView-Props] isInvertedVirtualizedList=" << props->isInvertedVirtualizedList;

  // 布局信息
  auto& layoutMetrics = shadowView.layoutMetrics;
  DLOG(INFO) << "[CAPI-ScrollView-Props] layoutMetrics.frame=[x=" << layoutMetrics.frame.origin.x
            << ", y=" << layoutMetrics.frame.origin.y
            << ", width=" << layoutMetrics.frame.size.width
            << ", height=" << layoutMetrics.frame.size.height << "]";
  DLOG(INFO) << "[CAPI-ScrollView-Props] ==========================================";
}

std::string_view getMutationNameFromType(
    facebook::react::ShadowViewMutation::Type mutationType) {
  switch (mutationType) {
    case facebook::react::ShadowViewMutation::Create:
      return "CREATE";
    case facebook::react::ShadowViewMutation::Delete:
      return "DELETE";
    case facebook::react::ShadowViewMutation::Update:
      return "UPDATE";
    case facebook::react::ShadowViewMutation::Insert:
      return "INSERT";
    case facebook::react::ShadowViewMutation::Remove:
      return "REMOVE";
    default:
      return "UNKNOWN";
  }
}

std::optional<facebook::react::SurfaceId> findSurfaceIdForComponentInstance(
    ComponentInstance::Shared componentInstance) {
  auto parentInstance = componentInstance->getParent().lock();
  while (parentInstance != nullptr) {
    componentInstance = std::move(parentInstance);
    parentInstance = componentInstance->getParent().lock();
  }
  auto rootComponentTag = componentInstance->getTag();

  // Fabric reserves numbers equal 1 mod 10 for SurfaceIds
  if (rootComponentTag % 10 == 1) {
    return static_cast<facebook::react::SurfaceId>(rootComponentTag);
  }

  return std::nullopt;
}

void MountingManagerCAPI::willMount(MutationList const& /*mutations*/) {}

void MountingManagerCAPI::doMount(MutationList const& mutations) {
  facebook::react::SystraceSection s("#RNOH::MountingManager::doMount");
  m_arkTSMountingManager->doMount(mutations);
}

void MountingManagerCAPI::didMount(MutationList const& mutations) {
  facebook::react::SystraceSection s(
      ("#RNOH::MountingManager::didMount " + std::to_string(mutations.size()))
          .c_str());
  if (!m_featureFlagRegistry->isFeatureFlagOn(
          "PARTIAL_SYNC_OF_DESCRIPTOR_REGISTRY")) {
    m_arkTSMountingManager->didMount(mutations);
  } else {
    m_arkTSMountingManager->didMount(getArkTSMutations(mutations));
  }

  RNOHMarker::logMarker(RNOHMarker::RNOHMarkerId::FABRIC_BATCH_EXECUTION_START);
  m_componentInstanceProvider->clearPreallocationRequestQueue();
  for (auto const& mutation : mutations) {
    try {
      this->handleMutation(mutation);
    } catch (std::exception const& e) {
      LOG(ERROR) << "Mutation " << getMutationNameFromType(mutation.type)
                 << " failed: " << e.what();
    }
  }
  this->finalizeMutationUpdates(mutations);
  RNOHMarker::logMarker(RNOHMarker::RNOHMarkerId::FABRIC_BATCH_EXECUTION_END);
}

void MountingManagerCAPI::dispatchCommand(
    const facebook::react::ShadowView& shadowView,
    const std::string& commandName,
    folly::dynamic const& args) {
  facebook::react::SystraceSection s(
      "#RNOH::MountingManager::dispatchCommand ", shadowView.tag, commandName);
  if (m_arkTSComponentNames.count(shadowView.componentName)) {
    m_arkTSMountingManager->dispatchCommand(shadowView, commandName, args);
  }
  auto componentInstance =
      m_componentInstanceRegistry->findByTag(shadowView.tag);
  if (componentInstance) {
    componentInstance->handleCommand(commandName, args);
  }
}

void MountingManagerCAPI::setIsJsResponder(
    const facebook::react::ShadowView& shadowView,
    bool isJsResponder,
    bool blockNativeResponder) {
  if (m_arkTSComponentNames.count(shadowView.componentName)) {
    m_arkTSMountingManager->setIsJsResponder(
        shadowView, isJsResponder, blockNativeResponder);
  }

  auto componentInstance =
      m_componentInstanceRegistry->findByTag(shadowView.tag);
  if (componentInstance == nullptr) {
    return;
  }
  componentInstance->setIsJSResponder(isJsResponder);
  while (componentInstance != nullptr) {
    componentInstance->setNativeResponderBlocked(blockNativeResponder);
    componentInstance = componentInstance->getParent().lock();
  }
}

void MountingManagerCAPI::updateView(
    facebook::react::Tag tag,
    folly::dynamic props,
    facebook::react::ComponentDescriptor const& componentDescriptor) {
  facebook::react::SystraceSection s("RNOH::MountingManagerCAPI::updateView");
  auto componentInstance = m_componentInstanceRegistry->findByTag(tag);
  if (componentInstance == nullptr) {
    return;
  }

  auto surfaceId = findSurfaceIdForComponentInstance(componentInstance);
  if (!surfaceId.has_value()) {
    return;
  }

  std::unordered_set<std::string> propKeys =
      componentInstance->getIgnoredPropKeys();
  for (const auto& key : props.keys()) {
    propKeys.insert(key.getString());
  }

  auto oldProps = componentInstance->getProps();
  auto newProps = componentDescriptor.cloneProps(
      facebook::react::PropsParserContext{
          surfaceId.value(), *m_contextContainer},
      oldProps,
      RawProps(props));

  componentInstance->setIgnoredPropKeys({});
  componentInstance->setProps(newProps);
  componentInstance->finalizeUpdates();
  componentInstance->setIgnoredPropKeys(std::move(propKeys));
}

void MountingManagerCAPI::updateComponentWithShadowView(
    ComponentInstance::Shared const& componentInstance,
    facebook::react::ShadowView const& shadowView) {
  // NOTE: updating tag by id must happen before updating props
  m_componentInstanceRegistry->updateTagById(
      shadowView.tag, shadowView.props->nativeId, componentInstance->getId());
  componentInstance->setShadowView(shadowView);
  componentInstance->setLayout(shadowView.layoutMetrics);
  componentInstance->setEventEmitter(shadowView.eventEmitter);
  componentInstance->setState(shadowView.state);
  componentInstance->setProps(shadowView.props);
}

void MountingManagerCAPI::handleMutation(Mutation const& mutation) {
  // RNOH patch: DirectNodeManager 验证日志
  DLOG(INFO) << "[DirectNodeManager-Check] MountingManagerCAPI::handleMutation called! "
            << "type=" << getMutationNameFromType(mutation.type)
            << " component=" << (mutation.newChildShadowView.componentName != nullptr
                   ? mutation.newChildShadowView.componentName : "null")
            << " tag=" << mutation.newChildShadowView.tag
            << " - This should NOT happen in DirectNodeManager mode";

  DVLOG(1) << "Mutation (type:" << getMutationNameFromType(mutation.type)
           << "; componentName: "
           << (mutation.newChildShadowView.componentName != nullptr
                   ? mutation.newChildShadowView.componentName
                   : "null")
           << "; newTag: " << mutation.newChildShadowView.tag
           << "; oldTag: " << mutation.oldChildShadowView.tag
           << "; parentTag: " << mutation.parentShadowView.tag << ")";

  switch (mutation.type) {
    case facebook::react::ShadowViewMutation::Create: {
      const auto& newChild = mutation.newChildShadowView;

      // 🔥 ScrollView 特殊打印：详细参数
      if (newChild.componentName != nullptr && std::string(newChild.componentName) == "ScrollView") {
        logScrollViewProps(newChild);
      }

      auto componentInstance =
          m_componentInstanceProvider->getComponentInstance(
              newChild.tag, newChild.componentHandle, newChild.componentName);

      if (componentInstance == nullptr) {
        componentInstance = m_componentInstanceProvider->createArkTSComponent(
            newChild.tag, newChild.componentHandle, newChild.componentName);
      }

      if (componentInstance == nullptr) {
        LOG(ERROR) << "Couldn't create CppComponentInstance for: "
                   << newChild.componentName;
        return;
      }
      m_componentInstanceRegistry->insert(componentInstance);
      this->updateComponentWithShadowView(componentInstance, newChild);
      break;
    }
    case facebook::react::ShadowViewMutation::Delete: {
      const auto& oldChild = mutation.oldChildShadowView;
      m_componentInstanceRegistry->deleteByTag(oldChild.tag);
      break;
    }
    case facebook::react::ShadowViewMutation::Insert: {
      const auto& parentComponentInstance =
          m_componentInstanceRegistry->findByTag(mutation.parentShadowView.tag);
      const auto& newChildComponentInstance =
          m_componentInstanceRegistry->findByTag(
              mutation.newChildShadowView.tag);

      if (parentComponentInstance != nullptr &&
          newChildComponentInstance != nullptr) {
        parentComponentInstance->insertChild(
            newChildComponentInstance, mutation.index);
      }
      break;
    }
    case facebook::react::ShadowViewMutation::Remove: {
      const auto& parentComponentInstance =
          m_componentInstanceRegistry->findByTag(mutation.parentShadowView.tag);
      if (parentComponentInstance) {
        const auto& childComponentInstance =
            m_componentInstanceRegistry->findByTag(
                mutation.oldChildShadowView.tag);
        parentComponentInstance->removeChild(childComponentInstance);
      }

      break;
    }
    case facebook::react::ShadowViewMutation::Update: {
      const auto& newChild = mutation.newChildShadowView;

      // 🔥 ScrollView 特殊打印：详细参数
      if (newChild.componentName != nullptr && std::string(newChild.componentName) == "ScrollView") {
        logScrollViewProps(newChild);
      }

      const auto& componentInstance = m_componentInstanceRegistry->findByTag(
          newChild.tag);
      if (componentInstance != nullptr) {
        this->updateComponentWithShadowView(
            componentInstance, newChild);
      }
      break;
    }
  }
}

void MountingManagerCAPI::finalizeMutationUpdates(
    MutationList const& mutations) {
  facebook::react::SystraceSection s(
      "RNOH::MountingManagerCAPI::finalizeMutationUpdates");
  std::unordered_set<ComponentInstance::Shared> componentInstancesToFinalize;
  for (const auto& mutation : mutations) {
    std::shared_ptr<ComponentInstance> componentInstance = nullptr;
    switch (mutation.type) {
      case facebook::react::ShadowViewMutation::Create: {
        componentInstance = m_componentInstanceRegistry->findByTag(
            mutation.newChildShadowView.tag);
        break;
      }
      case facebook::react::ShadowViewMutation::Delete: {
        break;
      }
      case facebook::react::ShadowViewMutation::Insert: {
        componentInstance = m_componentInstanceRegistry->findByTag(
            mutation.parentShadowView.tag);
        break;
      }
      case facebook::react::ShadowViewMutation::Remove: {
        componentInstance = m_componentInstanceRegistry->findByTag(
            mutation.parentShadowView.tag);
        break;
      }
      case facebook::react::ShadowViewMutation::Update: {
        componentInstance = m_componentInstanceRegistry->findByTag(
            mutation.newChildShadowView.tag);
        break;
      }
    }
    if (componentInstance != nullptr) {
      componentInstancesToFinalize.insert(componentInstance);
    }
  }
  for (const auto& componentInstance : componentInstancesToFinalize) {
    componentInstance->finalizeUpdates();
  }
}

auto MountingManagerCAPI::getArkTSMutations(MutationList const& mutations)
    -> MutationList {
  MutationList arkTSMutations{};
  for (auto const& mutation : mutations) {
    bool isArkTSMutation = false;
    switch (mutation.type) {
      case facebook::react::ShadowViewMutation::Create:
        isArkTSMutation = !isCAPIComponent(mutation.newChildShadowView);
        break;
      case facebook::react::ShadowViewMutation::Update:
        isArkTSMutation = !isCAPIComponent(mutation.newChildShadowView);
        break;
      case facebook::react::ShadowViewMutation::Delete:
        isArkTSMutation = !isCAPIComponent(mutation.oldChildShadowView);
        break;
      case facebook::react::ShadowViewMutation::Insert:
        isArkTSMutation = !isCAPIComponent(mutation.parentShadowView) ||
            !isCAPIComponent(mutation.newChildShadowView);
        break;
      case facebook::react::ShadowViewMutation::Remove:
        isArkTSMutation = !isCAPIComponent(mutation.parentShadowView) ||
            !isCAPIComponent(mutation.oldChildShadowView);
        break;
    }
    if (isArkTSMutation) {
      auto copyMutation = mutation;
      copyMutation.newChildShadowView.layoutMetrics.frame.origin = {0, 0};
      arkTSMutations.push_back(copyMutation);
    }
  }
  return arkTSMutations;
}

bool MountingManagerCAPI::isCAPIComponent(
    facebook::react::ShadowView const& shadowView) {
  std::string componentName = shadowView.componentName;
  if (m_cApiComponentNames.count(componentName) > 0) {
    return true;
  }
  if (m_arkTSComponentNames.count(componentName) > 0) {
    return false;
  }
  auto componentInstance = m_componentInstanceProvider->getComponentInstance(
      shadowView.tag, shadowView.componentHandle, componentName);
  if (componentInstance) {
    m_cApiComponentNames.insert(std::move(componentName));
    return true;
  }
  m_arkTSComponentNames.insert(std::move(componentName));
  return false;
}

void MountingManagerCAPI::schedulerDidSendAccessibilityEvent(
    const facebook::react::ShadowView& shadowView,
    std::string const& eventType) {
  facebook::react::SystraceSection s(
      "#RNOH::MountingManager::schedulerDidSendAccessibilityEvent");
  auto componentInstance =
      m_componentInstanceRegistry->findByTag(shadowView.tag);
  folly::dynamic payload = folly::dynamic::object("type", eventType)(
      "targetId", componentInstance->getLocalRootArkUINode().getId());
  m_arkTSChannel->postMessage(
      "RNOH::schedulerDidSendAccessibilityEvent", payload);
};

void MountingManagerCAPI::clearPreallocatedViews() {
  m_componentInstanceProvider->clearPreallocatedViews();
}


} // namespace rnoh

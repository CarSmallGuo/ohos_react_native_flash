/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include "UIManager.h"

#include <cxxreact/JSExecutor.h>
#include <cxxreact/SystraceSection.h>
#include <react/debug/react_native_assert.h>
#include <react/featureflags/ReactNativeFeatureFlags.h>
#include <react/renderer/core/DynamicPropsUtilities.h>
#include <react/renderer/core/PropsParserContext.h>
#include <react/renderer/core/ShadowNodeFragment.h>
#include <react/renderer/uimanager/SurfaceRegistryBinding.h>
#include <react/renderer/uimanager/UIManagerBinding.h>
#include <react/renderer/uimanager/UIManagerCommitHook.h>
#include <react/renderer/uimanager/UIManagerMountHook.h>
#include <react/renderer/components/scrollview/ScrollViewShadowNode.h>
#include <react/renderer/components/scrollview/ScrollViewProps.h>

#include <glog/logging.h>

#include <utility>
#include <cstring>

namespace {
// 🔥 辅助函数：打印 ScrollView Props 详细信息（UIManager 层）
void logScrollViewPropsInUIManager(const facebook::react::ShadowNode& shadowNode) {
  // 打印基本信息（所有组件都打印）
  LOG(INFO) << "[UIManager-ShadowNode] ========== ShadowNode Created/Updated ==========";
  LOG(INFO) << "[UIManager-ShadowNode] tag=" << shadowNode.getTag();
  LOG(INFO) << "[UIManager-ShadowNode] componentName=" << shadowNode.getComponentName();
  LOG(INFO) << "[UIManager-ShadowNode] surfaceId=" << shadowNode.getSurfaceId();

  // 使用 componentName 判断是否为 ScrollView 组件
  if (std::strcmp(shadowNode.getComponentName(), "ScrollView") != 0) {
    LOG(INFO) << "[UIManager-ShadowNode] Not a ScrollView component, skipping detailed props";
    LOG(INFO) << "[UIManager-ShadowNode] ================================================================";
    return;
  }

  // 尝试获取 ScrollViewProps
  auto props = std::dynamic_pointer_cast<const facebook::react::ScrollViewProps>(shadowNode.getProps());
  if (!props) {
    LOG(WARNING) << "[UIManager-ShadowNode] Component name is 'ScrollView' but failed to cast to ScrollViewProps!";
    LOG(INFO) << "[UIManager-ShadowNode] ================================================================";
    return;
  }

  LOG(INFO) << "[UIManager-ScrollView] >>> This is a ScrollView, printing detailed props:";

  // 滚动配置
  LOG(INFO) << "[UIManager-ScrollView] scrollEnabled=" << props->scrollEnabled;
  LOG(INFO) << "[UIManager-ScrollView] horizontal=" << props->horizontal;
  LOG(INFO) << "[UIManager-ScrollView] pagingEnabled=" << props->pagingEnabled;

  // 弹性和减速
  LOG(INFO) << "[UIManager-ScrollView] bounces=" << props->bounces;
  LOG(INFO) << "[UIManager-ScrollView] alwaysBounceHorizontal=" << props->alwaysBounceHorizontal;
  LOG(INFO) << "[UIManager-ScrollView] alwaysBounceVertical=" << props->alwaysBounceVertical;
  LOG(INFO) << "[UIManager-ScrollView] decelerationRate=" << props->decelerationRate;

  // 内容偏移和插入
  LOG(INFO) << "[UIManager-ScrollView] contentOffset=[x=" << props->contentOffset.x
            << ", y=" << props->contentOffset.y << "]";
  LOG(INFO) << "[UIManager-ScrollView] contentInset=[top=" << props->contentInset.top
            << ", left=" << props->contentInset.left
            << ", bottom=" << props->contentInset.bottom
            << ", right=" << props->contentInset.right << "]";

  // 滚动指示器
  LOG(INFO) << "[UIManager-ScrollView] showsHorizontalScrollIndicator=" << props->showsHorizontalScrollIndicator;
  LOG(INFO) << "[UIManager-ScrollView] showsVerticalScrollIndicator=" << props->showsVerticalScrollIndicator;
  LOG(INFO) << "[UIManager-ScrollView] persistentScrollbar=" << props->persistentScrollbar;

  // 滚动事件和节流
  LOG(INFO) << "[UIManager-ScrollView] scrollEventThrottle=" << props->scrollEventThrottle;

  // Snap 相关
  LOG(INFO) << "[UIManager-ScrollView] snapToInterval=" << props->snapToInterval;
  LOG(INFO) << "[UIManager-ScrollView] snapToStart=" << props->snapToStart;
  LOG(INFO) << "[UIManager-ScrollView] snapToEnd=" << props->snapToEnd;
  LOG(INFO) << "[UIManager-ScrollView] disableIntervalMomentum=" << props->disableIntervalMomentum;
  if (!props->snapToOffsets.empty()) {
    std::string offsetsStr;
    for (size_t i = 0; i < props->snapToOffsets.size(); i++) {
      offsetsStr += std::to_string(props->snapToOffsets[i]);
      if (i < props->snapToOffsets.size() - 1) offsetsStr += ", ";
    }
    LOG(INFO) << "[UIManager-ScrollView] snapToOffsets=[" << offsetsStr << "]";
  }

  // 缩放
  LOG(INFO) << "[UIManager-ScrollView] zoomScale=" << props->zoomScale;
  LOG(INFO) << "[UIManager-ScrollView] minimumZoomScale=" << props->minimumZoomScale;
  LOG(INFO) << "[UIManager-ScrollView] maximumZoomScale=" << props->maximumZoomScale;
  LOG(INFO) << "[UIManager-ScrollView] pinchGestureEnabled=" << props->pinchGestureEnabled;

  // 其他配置
  LOG(INFO) << "[UIManager-ScrollView] scrollsToTop=" << props->scrollsToTop;
  LOG(INFO) << "[UIManager-ScrollView] directionalLockEnabled=" << props->directionalLockEnabled;
  LOG(INFO) << "[UIManager-ScrollView] scrollToOverflowEnabled=" << props->scrollToOverflowEnabled;
  LOG(INFO) << "[UIManager-ScrollView] isInvertedVirtualizedList=" << props->isInvertedVirtualizedList;

  LOG(INFO) << "[UIManager-ScrollView] ================================================================";
}

// 🔥 辅助函数：简化版打印（用于 appendChild 等场景）
void logShadowNodeBrief(const facebook::react::ShadowNode& shadowNode, const std::string& operation) {
  LOG(INFO) << "[UIManager-" << operation << "] componentName=" << shadowNode.getComponentName()
            << ", tag=" << shadowNode.getTag();

  // 使用 componentName 判断是否为 ScrollView 组件
  if (std::strcmp(shadowNode.getComponentName(), "ScrollView") != 0) {
    return;
  }

  // 如果是 ScrollView，打印详细参数
  auto props = std::dynamic_pointer_cast<const facebook::react::ScrollViewProps>(shadowNode.getProps());
  if (!props) {
    LOG(WARNING) << "[UIManager-" << operation << "] Component name is 'ScrollView' but failed to cast to ScrollViewProps!";
    return;
  }

  LOG(INFO) << "[UIManager-" << operation << "-ScrollView] >>> Detailed ScrollView props:";

  // 滚动配置
  LOG(INFO) << "[UIManager-" << operation << "-ScrollView] scrollEnabled=" << props->scrollEnabled
            << ", horizontal=" << props->horizontal
            << ", pagingEnabled=" << props->pagingEnabled;

  // 内容偏移和插入
  LOG(INFO) << "[UIManager-" << operation << "-ScrollView] contentOffset=[x=" << props->contentOffset.x
            << ", y=" << props->contentOffset.y << "]";
  LOG(INFO) << "[UIManager-" << operation << "-ScrollView] contentInset=[top=" << props->contentInset.top
            << ", left=" << props->contentInset.left
            << ", bottom=" << props->contentInset.bottom
            << ", right=" << props->contentInset.right << "]";

  // 弹性和减速
  LOG(INFO) << "[UIManager-" << operation << "-ScrollView] bounces=" << props->bounces
            << ", alwaysBounceHorizontal=" << props->alwaysBounceHorizontal
            << ", alwaysBounceVertical=" << props->alwaysBounceVertical;
  LOG(INFO) << "[UIManager-" << operation << "-ScrollView] decelerationRate=" << props->decelerationRate;

  // 滚动指示器
  LOG(INFO) << "[UIManager-" << operation << "-ScrollView] showsHorizontalScrollIndicator=" << props->showsHorizontalScrollIndicator
            << ", showsVerticalScrollIndicator=" << props->showsVerticalScrollIndicator
            << ", persistentScrollbar=" << props->persistentScrollbar;

  // 滚动事件
  LOG(INFO) << "[UIManager-" << operation << "-ScrollView] scrollEventThrottle=" << props->scrollEventThrottle;

  // Snap 相关
  if (props->snapToInterval > 0 || !props->snapToOffsets.empty()) {
    LOG(INFO) << "[UIManager-" << operation << "-ScrollView] snapToInterval=" << props->snapToInterval
              << ", snapToStart=" << props->snapToStart
              << ", snapToEnd=" << props->snapToEnd;
    if (!props->snapToOffsets.empty()) {
      std::string offsetsStr;
      for (size_t i = 0; i < props->snapToOffsets.size(); i++) {
        offsetsStr += std::to_string(props->snapToOffsets[i]);
        if (i < props->snapToOffsets.size() - 1) offsetsStr += ", ";
      }
      LOG(INFO) << "[UIManager-" << operation << "-ScrollView] snapToOffsets=[" << offsetsStr << "]";
    }
  }

  // 缩放
  if (props->minimumZoomScale != 1.0f || props->maximumZoomScale != 1.0f || props->zoomScale != 1.0f) {
    LOG(INFO) << "[UIManager-" << operation << "-ScrollView] zoomScale=" << props->zoomScale
              << ", minimumZoomScale=" << props->minimumZoomScale
              << ", maximumZoomScale=" << props->maximumZoomScale
              << ", pinchGestureEnabled=" << props->pinchGestureEnabled;
  }

  // 其他重要配置
  LOG(INFO) << "[UIManager-" << operation << "-ScrollView] scrollsToTop=" << props->scrollsToTop
            << ", directionalLockEnabled=" << props->directionalLockEnabled
            << ", scrollToOverflowEnabled=" << props->scrollToOverflowEnabled
            << ", isInvertedVirtualizedList=" << props->isInvertedVirtualizedList;
}

std::unique_ptr<facebook::react::LeakChecker> constructLeakCheckerIfNeeded(
    const facebook::react::RuntimeExecutor& runtimeExecutor) {
#ifdef REACT_NATIVE_DEBUG
  return std::make_unique<facebook::react::LeakChecker>(runtimeExecutor);
#else
  return {};
#endif
}
} // namespace

namespace facebook::react {

// Explicitly define destructors here, as they have to exist in order to act as
// a "key function" for the ShadowNodeWrapper class -- this allows for RTTI to
// work properly across dynamic library boundaries (i.e. dynamic_cast that is
// used by getNativeState method)
ShadowNodeListWrapper::~ShadowNodeListWrapper() = default;

UIManager::UIManager(
    const RuntimeExecutor& runtimeExecutor,
    ContextContainer::Shared contextContainer)
    : runtimeExecutor_(runtimeExecutor),
      shadowTreeRegistry_(),
      contextContainer_(std::move(contextContainer)),
      leakChecker_(constructLeakCheckerIfNeeded(runtimeExecutor)),
      lazyShadowTreeRevisionConsistencyManager_(
          ReactNativeFeatureFlags::enableUIConsistency()
              ? std::make_unique<LazyShadowTreeRevisionConsistencyManager>(
                    shadowTreeRegistry_)
              : nullptr),
      latestShadowTreeRevisionProvider_(
          ReactNativeFeatureFlags::enableUIConsistency()
              ? nullptr
              : std::make_unique<LatestShadowTreeRevisionProvider>(
                    shadowTreeRegistry_)) {}

UIManager::~UIManager() {
  LOG(WARNING) << "UIManager::~UIManager() was called (address: " << this
               << ").";
}

std::shared_ptr<ShadowNode> UIManager::createNode(
    Tag tag,
    const std::string& name,
    SurfaceId surfaceId,
    RawProps rawProps,
    InstanceHandle::Shared instanceHandle) const {
  SystraceSection s("UIManager::createNode", "componentName", name);

  auto& componentDescriptor = componentDescriptorRegistry_->at(name);
  auto fallbackDescriptor =
      componentDescriptorRegistry_->getFallbackComponentDescriptor();

  PropsParserContext propsParserContext{surfaceId, *contextContainer_.get()};

  auto family = componentDescriptor.createFamily(
      {tag, surfaceId, std::move(instanceHandle)});
  const auto props = componentDescriptor.cloneProps(
      propsParserContext, nullptr, std::move(rawProps));
  const auto state = componentDescriptor.createInitialState(props, family);

  auto shadowNode = componentDescriptor.createShadowNode(
      ShadowNodeFragment{
          .props = fallbackDescriptor != nullptr &&
                  fallbackDescriptor->getComponentHandle() ==
                      componentDescriptor.getComponentHandle()
              ? componentDescriptor.cloneProps(
                    propsParserContext,
                    props,
                    RawProps(folly::dynamic::object("name", name)))
              : props,
          .children = ShadowNodeFragment::childrenPlaceholder(),
          .state = state,
      },
      family);

  // 🔥 ScrollView 特殊打印：在 JSI -> C++ 创建 ShadowNode 时打印详细参数
  logScrollViewPropsInUIManager(*shadowNode);

  if (delegate_ != nullptr) {
    delegate_->uiManagerDidCreateShadowNode(*shadowNode);
  }
  if (leakChecker_) {
    leakChecker_->uiManagerDidCreateShadowNodeFamily(family);
  }

  return shadowNode;
}

std::shared_ptr<ShadowNode> UIManager::cloneNode(
    const ShadowNode& shadowNode,
    const ShadowNode::SharedListOfShared& children,
    RawProps rawProps) const {
  SystraceSection s(
      "UIManager::cloneNode", "componentName", shadowNode.getComponentName());

  // 🔥 入口打印：记录 cloneNode 调用
  LOG(INFO) << "[UIManager::cloneNode] componentName=" << shadowNode.getComponentName()
            << ", tag=" << shadowNode.getTag()
            << ", hasRawProps=" << (!rawProps.isEmpty());

  PropsParserContext propsParserContext{
      shadowNode.getFamily().getSurfaceId(), *contextContainer_.get()};

  auto& componentDescriptor = shadowNode.getComponentDescriptor();
  auto& family = shadowNode.getFamily();
  auto props = ShadowNodeFragment::propsPlaceholder();

  if (!rawProps.isEmpty()) {
    if (family.nativeProps_DEPRECATED != nullptr) {
      // 1. update the nativeProps_DEPRECATED props.
      //
      // In this step, we want the most recent value for the props
      // managed by setNativeProps.
      // Values in `rawProps` patch (take precedence over)
      // `nativeProps_DEPRECATED`. For example, if both
      // `nativeProps_DEPRECATED` and `rawProps` contain key 'A'.
      // Value from `rawProps` overrides what was previously in
      // `nativeProps_DEPRECATED`. Notice that the `nativeProps_DEPRECATED`
      // patch will not get more props from `rawProps`: if the key is not
      // present in `nativeProps_DEPRECATED`, it will not be added.
      //
      // The result of this operation is the new `nativeProps_DEPRECATED`.
      family.nativeProps_DEPRECATED =
          std::make_unique<folly::dynamic>(mergeDynamicProps(
              *family.nativeProps_DEPRECATED, // source
              (folly::dynamic)rawProps, // patch
              NullValueStrategy::Ignore));

      // 2. Compute the final set of props.
      //
      // This step takes the new props handled by `setNativeProps` and
      // merges them in the `rawProps` managed by React.
      // The new props handled by `nativeProps` now takes precedence
      // on the props handled by React, as we want to make sure that
      // all the props are applied to the component.
      // We use these finalProps as source of truth for the component.
      auto finalProps = mergeDynamicProps(
          (folly::dynamic)rawProps, // source
          *family.nativeProps_DEPRECATED, // patch
          NullValueStrategy::Override);

      // 3. Clone the props by using finalProps.
      props = componentDescriptor.cloneProps(
          propsParserContext, shadowNode.getProps(), RawProps(finalProps));
    } else {
      props = componentDescriptor.cloneProps(
          propsParserContext, shadowNode.getProps(), std::move(rawProps));
    }
  }

  auto clonedShadowNode = componentDescriptor.cloneShadowNode(
      shadowNode,
      {
          .props = props,
          .children = children,
          .runtimeShadowNodeReference = false,
      });

  // 🔥 ScrollView 特殊打印：在 JSI -> C++ 更新 ShadowNode 时打印
  // 所有组件都打印名字，ScrollView 打印详细参数
  if (!rawProps.isEmpty()) {
    logShadowNodeBrief(*clonedShadowNode, "cloneNode");
  }

  return clonedShadowNode;
}

void UIManager::appendChild(
    const ShadowNode::Shared& parentShadowNode,
    const ShadowNode::Shared& childShadowNode) const {
  SystraceSection s("UIManager::appendChild");

  // 🔥 入口打印：记录 appendChild 调用
  LOG(INFO) << "[UIManager::appendChild] parent=" << parentShadowNode->getComponentName()
            << "(tag=" << parentShadowNode->getTag() << ")"
            << ", child=" << childShadowNode->getComponentName()
            << "(tag=" << childShadowNode->getTag() << ")";

  // 如果子节点是 ScrollView，打印详细信息
  if (std::strcmp(childShadowNode->getComponentName(), "ScrollView") == 0) {
    logShadowNodeBrief(*childShadowNode, "appendChild-child");
  }

  auto& componentDescriptor = parentShadowNode->getComponentDescriptor();
  componentDescriptor.appendChild(parentShadowNode, childShadowNode);
}

void UIManager::completeSurface(
    SurfaceId surfaceId,
    const ShadowNode::UnsharedListOfShared& rootChildren,
    ShadowTree::CommitOptions commitOptions) {
  SystraceSection s("UIManager::completeSurface", "surfaceId", surfaceId);
  // RNOH patch: DirectNodeManager 验证日志
  LOG(INFO) << "[DirectNodeManager-Check] UIManager::completeSurface called! "
            << "surfaceId=" << surfaceId
            << " rootChildrenCount=" << (rootChildren ? rootChildren->size() : 0);

  shadowTreeRegistry_.visit(surfaceId, [&](const ShadowTree& shadowTree) {
    auto result = shadowTree.commit(
        [&](const RootShadowNode& oldRootShadowNode) {
          return std::make_shared<RootShadowNode>(
              oldRootShadowNode,
              ShadowNodeFragment{
                  .props = ShadowNodeFragment::propsPlaceholder(),
                  .children = rootChildren,
              });
        },
        commitOptions);

    if (result == ShadowTree::CommitStatus::Succeeded &&
        lazyShadowTreeRevisionConsistencyManager_ != nullptr) {
      // It's safe to update the visible revision of the shadow tree immediately
      // after we commit a specific one.
      lazyShadowTreeRevisionConsistencyManager_->updateCurrentRevision(
          surfaceId, shadowTree.getCurrentRevision().rootShadowNode);
    }
  });
}

void UIManager::setIsJSResponder(
    const ShadowNode::Shared& shadowNode,
    bool isJSResponder,
    bool blockNativeResponder) const {
  if (delegate_ != nullptr) {
    delegate_->uiManagerDidSetIsJSResponder(
        shadowNode, isJSResponder, blockNativeResponder);
  }
}

void UIManager::startSurface(
    ShadowTree::Unique&& shadowTree,
    const std::string& moduleName,
    const folly::dynamic& props,
    DisplayMode displayMode) const {
  SystraceSection s("UIManager::startSurface");

  auto surfaceId = shadowTree->getSurfaceId();
  shadowTreeRegistry_.add(std::move(shadowTree));

  runtimeExecutor_([=](jsi::Runtime& runtime) {
    SystraceSection s("UIManager::startSurface::onRuntime");
    SurfaceRegistryBinding::startSurface(
        runtime, surfaceId, moduleName, props, displayMode);
  });
}

void UIManager::setSurfaceProps(
    SurfaceId surfaceId,
    const std::string& moduleName,
    const folly::dynamic& props,
    DisplayMode displayMode) const {
  SystraceSection s("UIManager::setSurfaceProps");

  runtimeExecutor_([=](jsi::Runtime& runtime) {
    SurfaceRegistryBinding::setSurfaceProps(
        runtime, surfaceId, moduleName, props, displayMode);
  });
}

ShadowTree::Unique UIManager::stopSurface(SurfaceId surfaceId) const {
  SystraceSection s("UIManager::stopSurface");

  // Stop any ongoing animations.
  stopSurfaceForAnimationDelegate(surfaceId);

  // Waiting for all concurrent commits to be finished and unregistering the
  // `ShadowTree`.
  auto shadowTree = getShadowTreeRegistry().remove(surfaceId);
  if (shadowTree) {
    // We execute JavaScript/React part of the process at the very end to
    // minimize any visible side-effects of stopping the Surface. Any possible
    // commits from the JavaScript side will not be able to reference a
    // `ShadowTree` and will fail silently.
    runtimeExecutor_([=](jsi::Runtime& runtime) {
      SurfaceRegistryBinding::stopSurface(runtime, surfaceId);
    });

    if (leakChecker_) {
      leakChecker_->stopSurface(surfaceId);
    }
  }
  return shadowTree;
}

ShadowNode::Shared UIManager::getNewestCloneOfShadowNode(
    const ShadowNode& shadowNode) const {
  auto ancestorShadowNode = ShadowNode::Shared{};
  shadowTreeRegistry_.visit(
      shadowNode.getSurfaceId(), [&](const ShadowTree& shadowTree) {
        ancestorShadowNode = shadowTree.getCurrentRevision().rootShadowNode;
      });
  return getShadowNodeInSubtree(shadowNode, ancestorShadowNode);
}

ShadowNode::Shared UIManager::getShadowNodeInSubtree(
    const ShadowNode& shadowNode,
    const ShadowNode::Shared& ancestorShadowNode) const {
  if (!ancestorShadowNode) {
    return nullptr;
  }

  // If the given shadow node is of the same family as the root shadow node,
  // return the latest root shadow node
  if (ShadowNode::sameFamily(*ancestorShadowNode, shadowNode)) {
    return ancestorShadowNode;
  }

  auto ancestors = shadowNode.getFamily().getAncestors(*ancestorShadowNode);

  if (ancestors.empty()) {
    return nullptr;
  }

  auto pair = ancestors.rbegin();
  return pair->first.get().getChildren().at(pair->second);
}

ShadowTreeRevisionConsistencyManager*
UIManager::getShadowTreeRevisionConsistencyManager() {
  return lazyShadowTreeRevisionConsistencyManager_.get();
}

ShadowTreeRevisionProvider* UIManager::getShadowTreeRevisionProvider() {
  if (lazyShadowTreeRevisionConsistencyManager_ != nullptr) {
    return lazyShadowTreeRevisionConsistencyManager_.get();
  } else if (latestShadowTreeRevisionProvider_ != nullptr) {
    return latestShadowTreeRevisionProvider_.get();
  }

  LOG(ERROR) << "Unexpected state found in UIManager where both "
             << "lazyShadowTreeRevisionConsistencyManager_ and "
             << "latestShadowTreeRevisionProvider_ were null";
  return nullptr;
}

ShadowNode::Shared UIManager::findNodeAtPoint(
    const ShadowNode::Shared& node,
    Point point) const {
  return LayoutableShadowNode::findNodeAtPoint(
      getNewestCloneOfShadowNode(*node), point);
}

LayoutMetrics UIManager::getRelativeLayoutMetrics(
    const ShadowNode& shadowNode,
    const ShadowNode* ancestorShadowNode,
    LayoutableShadowNode::LayoutInspectingPolicy policy) const {
  SystraceSection s("UIManager::getRelativeLayoutMetrics");

  // We might store here an owning pointer to `ancestorShadowNode` to ensure
  // that the node is not deallocated during method execution lifetime.
  auto owningAncestorShadowNode = ShadowNode::Shared{};

  if (ancestorShadowNode == nullptr) {
    shadowTreeRegistry_.visit(
        shadowNode.getSurfaceId(), [&](const ShadowTree& shadowTree) {
          owningAncestorShadowNode =
              shadowTree.getCurrentRevision().rootShadowNode;
          ancestorShadowNode = owningAncestorShadowNode.get();
        });
  } else {
    // It is possible for JavaScript (or other callers) to have a reference
    // to a previous version of ShadowNodes, but we enforce that
    // metrics are only calculated on most recently committed versions.
    owningAncestorShadowNode = getNewestCloneOfShadowNode(*ancestorShadowNode);
    ancestorShadowNode = owningAncestorShadowNode.get();
  }

  auto layoutableAncestorShadowNode =
      dynamic_cast<const LayoutableShadowNode*>(ancestorShadowNode);

  if (layoutableAncestorShadowNode == nullptr) {
    return EmptyLayoutMetrics;
  }

  return LayoutableShadowNode::computeRelativeLayoutMetrics(
      shadowNode.getFamily(), *layoutableAncestorShadowNode, policy);
}

void UIManager::updateState(const StateUpdate& stateUpdate) const {
  SystraceSection s(
      "UIManager::updateState",
      "componentName",
      stateUpdate.family->getComponentName());
  auto& callback = stateUpdate.callback;
  auto& family = stateUpdate.family;
  auto& componentDescriptor = family->getComponentDescriptor();

  shadowTreeRegistry_.visit(
      family->getSurfaceId(), [&](const ShadowTree& shadowTree) {
        shadowTree.commit(
            [&](const RootShadowNode& oldRootShadowNode) {
              auto isValid = true;

              auto rootNode = oldRootShadowNode.cloneTree(
                  *family, [&](const ShadowNode& oldShadowNode) {
                    auto newData =
                        callback(oldShadowNode.getState()->getDataPointer());

                    if (!newData) {
                      isValid = false;
                      // Just return something, we will discard it anyway.
                      return oldShadowNode.clone({});
                    }

                    auto newState =
                        componentDescriptor.createState(*family, newData);

                    return oldShadowNode.clone(
                        {.props = ShadowNodeFragment::propsPlaceholder(),
                         .children = ShadowNodeFragment::childrenPlaceholder(),
                         .state = newState});
                  });

              return isValid
                  ? std::static_pointer_cast<RootShadowNode>(rootNode)
                  : nullptr;
            },
            {/* default commit options */});
      });
}

void UIManager::dispatchCommand(
    const ShadowNode::Shared& shadowNode,
    const std::string& commandName,
    const folly::dynamic& args) const {
  if (delegate_ != nullptr) {
    delegate_->uiManagerDidDispatchCommand(shadowNode, commandName, args);
  }
}

void UIManager::setNativeProps_DEPRECATED(
    const ShadowNode::Shared& shadowNode,
    RawProps rawProps) const {
  auto& family = shadowNode->getFamily();
  if (family.nativeProps_DEPRECATED) {
    // Values in `rawProps` patch (take precedence over)
    // `nativeProps_DEPRECATED`. For example, if both `nativeProps_DEPRECATED`
    // and `rawProps` contain key 'A'. Value from `rawProps` overrides what was
    // previously in `nativeProps_DEPRECATED`.
    family.nativeProps_DEPRECATED =
        std::make_unique<folly::dynamic>(mergeDynamicProps(
            *family.nativeProps_DEPRECATED,
            (folly::dynamic)rawProps,
            NullValueStrategy::Override));
  } else {
    family.nativeProps_DEPRECATED =
        std::make_unique<folly::dynamic>((folly::dynamic)rawProps);
  }

  shadowTreeRegistry_.visit(
      family.getSurfaceId(), [&](const ShadowTree& shadowTree) {
        // The lambda passed to `commit` may be executed multiple times.
        // We need to create fresh copy of the `RawProps` object each time.
        auto ancestorShadowNode =
            shadowTree.getCurrentRevision().rootShadowNode;
        shadowTree.commit(
            [&](const RootShadowNode& oldRootShadowNode) {
              auto rootNode = oldRootShadowNode.cloneTree(
                  family, [&](const ShadowNode& oldShadowNode) {
                    auto& componentDescriptor =
                        componentDescriptorRegistry_->at(
                            shadowNode->getComponentHandle());
                    PropsParserContext propsParserContext{
                        family.getSurfaceId(), *contextContainer_.get()};
                    auto props = componentDescriptor.cloneProps(
                        propsParserContext,
                        getShadowNodeInSubtree(*shadowNode, ancestorShadowNode)
                            ->getProps(),
                        RawProps(rawProps));

                    return oldShadowNode.clone({/* .props = */ props});
                  });

              return std::static_pointer_cast<RootShadowNode>(rootNode);
            },
            {/* default commit options */});
      });
}

void UIManager::sendAccessibilityEvent(
    const ShadowNode::Shared& shadowNode,
    const std::string& eventType) {
  if (delegate_ != nullptr) {
    delegate_->uiManagerDidSendAccessibilityEvent(shadowNode, eventType);
  }
}

void UIManager::configureNextLayoutAnimation(
    jsi::Runtime& runtime,
    const RawValue& config,
    const jsi::Value& successCallback,
    const jsi::Value& failureCallback) const {
  if (animationDelegate_ != nullptr) {
    animationDelegate_->uiManagerDidConfigureNextLayoutAnimation(
        runtime,
        config,
        std::move(successCallback),
        std::move(failureCallback));
  }
}

static ShadowNode::Shared findShadowNodeByTagRecursively(
    ShadowNode::Shared parentShadowNode,
    Tag tag) {
  if (parentShadowNode->getTag() == tag) {
    return parentShadowNode;
  }

  for (const ShadowNode::Shared& shadowNode : parentShadowNode->getChildren()) {
    auto result = findShadowNodeByTagRecursively(shadowNode, tag);
    if (result) {
      return result;
    }
  }

  return nullptr;
}

ShadowNode::Shared UIManager::findShadowNodeByTag_DEPRECATED(Tag tag) const {
  auto shadowNode = ShadowNode::Shared{};

  shadowTreeRegistry_.enumerate([&](const ShadowTree& shadowTree, bool& stop) {
    const RootShadowNode* rootShadowNode;
    // The public interface of `ShadowTree` discourages accessing a stored
    // pointer to a root node because of the possible data race.
    // To work around this, we ask for a commit and immediately cancel it
    // returning `nullptr` instead of a new shadow tree.
    // We don't want to add a way to access a stored pointer to a root node
    // because this `findShadowNodeByTag` is deprecated. It is only added
    // to make migration to the new architecture easier.
    shadowTree.tryCommit(
        [&](const RootShadowNode& oldRootShadowNode) {
          rootShadowNode = &oldRootShadowNode;
          return nullptr;
        },
        {/* default commit options */});

    if (rootShadowNode != nullptr) {
      const auto& children = rootShadowNode->getChildren();
      if (!children.empty()) {
        const auto& child = children.front();
        shadowNode = findShadowNodeByTagRecursively(child, tag);
        if (shadowNode) {
          stop = true;
        }
      }
    }
  });

  return shadowNode;
}

void UIManager::setComponentDescriptorRegistry(
    const SharedComponentDescriptorRegistry& componentDescriptorRegistry) {
  componentDescriptorRegistry_ = componentDescriptorRegistry;
}

void UIManager::setDelegate(UIManagerDelegate* delegate) {
  delegate_ = delegate;
}

UIManagerDelegate* UIManager::getDelegate() {
  return delegate_;
}

void UIManager::visitBinding(
    const std::function<void(const UIManagerBinding& uiManagerBinding)>&
        callback,
    jsi::Runtime& runtime) const {
  auto uiManagerBinding = UIManagerBinding::getBinding(runtime);
  if (uiManagerBinding) {
    callback(*uiManagerBinding);
  }
}

const ShadowTreeRegistry& UIManager::getShadowTreeRegistry() const {
  return shadowTreeRegistry_;
}

void UIManager::registerCommitHook(UIManagerCommitHook& commitHook) {
  std::unique_lock lock(commitHookMutex_);
  react_native_assert(
      std::find(commitHooks_.begin(), commitHooks_.end(), &commitHook) ==
      commitHooks_.end());
  commitHook.commitHookWasRegistered(*this);
  commitHooks_.push_back(&commitHook);
}

void UIManager::unregisterCommitHook(UIManagerCommitHook& commitHook) {
  std::unique_lock lock(commitHookMutex_);
  auto iterator =
      std::find(commitHooks_.begin(), commitHooks_.end(), &commitHook);
  react_native_assert(iterator != commitHooks_.end());
  commitHooks_.erase(iterator);
  commitHook.commitHookWasUnregistered(*this);
}

void UIManager::registerMountHook(UIManagerMountHook& mountHook) {
  std::unique_lock lock(mountHookMutex_);
  react_native_assert(
      std::find(mountHooks_.begin(), mountHooks_.end(), &mountHook) ==
      mountHooks_.end());
  mountHooks_.push_back(&mountHook);
}

void UIManager::unregisterMountHook(UIManagerMountHook& mountHook) {
  std::unique_lock lock(mountHookMutex_);
  auto iterator = std::find(mountHooks_.begin(), mountHooks_.end(), &mountHook);
  react_native_assert(iterator != mountHooks_.end());
  mountHooks_.erase(iterator);
}

#pragma mark - ShadowTreeDelegate

RootShadowNode::Unshared UIManager::shadowTreeWillCommit(
    const ShadowTree& shadowTree,
    const RootShadowNode::Shared& oldRootShadowNode,
    const RootShadowNode::Unshared& newRootShadowNode) const {
  SystraceSection s("UIManager::shadowTreeWillCommit");

  std::shared_lock lock(commitHookMutex_);

  auto resultRootShadowNode = newRootShadowNode;
  for (auto* commitHook : commitHooks_) {
    resultRootShadowNode = commitHook->shadowTreeWillCommit(
        shadowTree, oldRootShadowNode, resultRootShadowNode);
  }

  return resultRootShadowNode;
}

void UIManager::shadowTreeDidFinishTransaction(
    std::shared_ptr<const MountingCoordinator> mountingCoordinator,
    bool mountSynchronously) const {
  SystraceSection s("UIManager::shadowTreeDidFinishTransaction");

  if (delegate_ != nullptr) {
    delegate_->uiManagerDidFinishTransaction(
        std::move(mountingCoordinator), mountSynchronously);
  }
}

void UIManager::reportMount(SurfaceId surfaceId) const {
  SystraceSection s("UIManager::reportMount");

  auto time = JSExecutor::performanceNow();

  auto rootShadowNode = RootShadowNode::Shared{};
  shadowTreeRegistry_.visit(surfaceId, [&](const ShadowTree& shadowTree) {
    rootShadowNode =
        shadowTree.getMountingCoordinator()->getBaseRevision().rootShadowNode;
  });

  {
    std::shared_lock lock(mountHookMutex_);

    for (auto* mountHook : mountHooks_) {
      if (rootShadowNode) {
        mountHook->shadowTreeDidMount(rootShadowNode, time);
      } else {
        mountHook->shadowTreeDidUnmount(surfaceId, time);
      }
    }
  }
}

#pragma mark - UIManagerAnimationDelegate

void UIManager::setAnimationDelegate(UIManagerAnimationDelegate* delegate) {
  animationDelegate_ = delegate;
}

void UIManager::stopSurfaceForAnimationDelegate(SurfaceId surfaceId) const {
  if (animationDelegate_ != nullptr) {
    animationDelegate_->stopSurface(surfaceId);
  }
}

void UIManager::animationTick() const {
  if (animationDelegate_ != nullptr &&
      animationDelegate_->shouldAnimateFrame()) {
    shadowTreeRegistry_.enumerate([](const ShadowTree& shadowTree, bool&) {
      shadowTree.notifyDelegatesOfUpdates();
    });
  }
}

} // namespace facebook::react

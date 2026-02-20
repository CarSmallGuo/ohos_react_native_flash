/**
 * Copyright (c) 2024 Huawei Technologies Co., Ltd.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include "ArkUISurface.h"
#include <cxxreact/SystraceSection.h>
#include <glog/logging.h>
#include <react/renderer/components/root/RootComponentDescriptor.h>
#include "NativeNodeApi.h"
#include "RNOH/Assert.h"
#include "RNOH/Performance/RNOHMarker.h"
#include "TouchEventDispatcher.h"
#include "UIInputEventHandler.h"

namespace rnoh {

using facebook::react::Scheduler;
using facebook::react::SurfaceHandler;
using facebook::react::SurfaceId;

class SurfaceTouchEventHandler : public UIInputEventHandler,
                                 public ArkTSMessageHub::Observer {
 private:
  ComponentInstance::Shared m_rootView;
  TouchEventDispatcher m_touchEventDispatcher;
  size_t m_rnInstanceId;

 public:
  SurfaceTouchEventHandler(
      ComponentInstance::Shared rootView,
      ArkTSMessageHub::Shared arkTSMessageHub,
      size_t rnInstanceId)
      : UIInputEventHandler(rootView->getLocalRootArkUINode()),
        ArkTSMessageHub::Observer(arkTSMessageHub),
        m_rootView(std::move(rootView)),
        m_rnInstanceId(rnInstanceId) {}
  SurfaceTouchEventHandler(SurfaceTouchEventHandler const& other) = delete;
  SurfaceTouchEventHandler& operator=(SurfaceTouchEventHandler const& other) =
      delete;

  SurfaceTouchEventHandler(SurfaceTouchEventHandler&& other) noexcept = delete;
  SurfaceTouchEventHandler& operator=(
      SurfaceTouchEventHandler&& other) noexcept = delete;

  ~SurfaceTouchEventHandler() override = default;

  void onTouchEvent(ArkUI_UIInputEvent* event) override {
    auto action = OH_ArkUI_UIInputEvent_GetAction(event);
    auto actionName = "UNKNOWN";
    switch (action) {
      case UI_TOUCH_EVENT_ACTION_UP:
        actionName = "UP";
        break;
      case UI_TOUCH_EVENT_ACTION_CANCEL:
        actionName = "CANCEL";
        break;
      case UI_TOUCH_EVENT_ACTION_MOVE:
        actionName = "MOVE";
        break;
      case UI_TOUCH_EVENT_ACTION_DOWN:
        actionName = "DOWN";
        break;
    }
    DLOG(INFO) << "[TouchDiag] onTouchEvent received, action=" << actionName;
    facebook::react::SystraceSection s(
        (std::string("#RNOH::ArkUISurface::onTouchEvent::") + actionName)
            .c_str());
    m_touchEventDispatcher.dispatchTouchEvent(event, m_rootView);
  }

  void onMessageReceived(ArkTSMessage const& message) override {
    DLOG(INFO) << "onMessageReceived: " << message.name;
    if (message.name == "CANCEL_TOUCHES" &&
        message.payload["rnInstanceId"].asInt() == m_rnInstanceId) {
      m_touchEventDispatcher.cancelActiveTouches();
    }
  }
};

ArkUISurface::ArkUISurface(
    TaskExecutor::Shared taskExecutor,
    std::shared_ptr<Scheduler> scheduler,
    ComponentInstanceRegistry::Shared componentInstanceRegistry,
    ComponentInstanceFactory::Shared const& componentInstanceFactory,
    ArkTSMessageHub::Shared arkTSMessageHub,
    ArkTSChannel::Shared arkTSChannel,
    DisplayMetricsManager::Shared displayMetricsManager,
    SurfaceId surfaceId,
    size_t rnInstanceId,
    std::string const& appKey,
    DirectNodeManagerInterface::Shared directNodeManager)
    : m_surfaceId(surfaceId),
      m_scheduler(std::move(scheduler)),
      m_componentInstanceRegistry(std::move(componentInstanceRegistry)),
      m_surfaceHandler(SurfaceHandler(appKey, surfaceId)),
      m_arkTSChannel(std::move(arkTSChannel)),
      m_displayMetricsManager(std::move(displayMetricsManager)),
      m_directNodeManager(std::move(directNodeManager)),
      m_rnInstanceId(rnInstanceId) {
  m_scheduler->registerSurface(m_surfaceHandler);
  m_taskExecutor = taskExecutor;
  m_rootView = componentInstanceFactory->create(
      surfaceId, facebook::react::RootShadowNode::Handle(), "RootView");
  if (m_rootView == nullptr) {
    LOG(ERROR) << "Couldn't create rootInstanceComponent for surface with id: "
               << surfaceId;
    return;
  }
  m_componentInstanceRegistry->insert(m_rootView);
  RNOH_ASSERT(arkTSMessageHub != nullptr);
  m_touchEventHandler = std::make_shared<SurfaceTouchEventHandler>(
      m_rootView, std::move(arkTSMessageHub), rnInstanceId);
}

ArkUISurface::ArkUISurface(ArkUISurface&& other) noexcept
    : m_surfaceId(other.m_surfaceId),
      m_scheduler(std::move(other.m_scheduler)),
      m_taskExecutor(std::move(other.m_taskExecutor)),
      m_nodeContentHandle(std::move(other.m_nodeContentHandle)),
      m_rootView(std::move(other.m_rootView)),
      m_componentInstanceRegistry(std::move(other.m_componentInstanceRegistry)),
      m_surfaceHandler(std::move(other.m_surfaceHandler)),
      m_touchEventHandler(std::move(other.m_touchEventHandler)),
      m_arkTSChannel(std::move(other.m_arkTSChannel)),
      m_directNodeManager(std::move(other.m_directNodeManager)) {
  m_threadGuard.assertThread();
  other.m_nodeContentHandle.reset();
}

ArkUISurface& ArkUISurface::operator=(ArkUISurface&& other) noexcept {
  m_threadGuard.assertThread();
  std::swap(m_taskExecutor, other.m_taskExecutor);
  std::swap(m_surfaceId, other.m_surfaceId);
  std::swap(m_scheduler, other.m_scheduler);
  std::swap(m_nodeContentHandle, other.m_nodeContentHandle);
  std::swap(m_rootView, other.m_rootView);
  std::swap(m_componentInstanceRegistry, other.m_componentInstanceRegistry);
  std::swap(m_surfaceHandler, other.m_surfaceHandler);
  std::swap(m_touchEventHandler, other.m_touchEventHandler);
  std::swap(m_arkTSChannel, other.m_arkTSChannel);
  std::swap(m_directNodeManager, other.m_directNodeManager);
  return *this;
}

ArkUISurface::~ArkUISurface() noexcept {
  m_threadGuard.assertThread();
  if (m_surfaceHandler.getStatus() == SurfaceHandler::Status::Running) {
    LOG(WARNING) << "Tried to unregister a running surface with id "
                 << m_surfaceId;
    m_surfaceHandler.stop();
  }
  m_scheduler->unregisterSurface(m_surfaceHandler);
  if (m_componentInstanceRegistry != nullptr && m_rootView != nullptr) {
    // NOTE: we don't detach the view from NodeContent here,
    // since the Surface must already be `.stop()`ed before it's `unregistered`
    m_componentInstanceRegistry->deleteByTag(m_rootView->getTag());
  }
}

void ArkUISurface::attachToNodeContent(NodeContentHandle nodeContentHandle) {
  m_threadGuard.assertThread();
  if (m_nodeContentHandle.has_value()) {
    throw RNOHError(
        "ArkUISurface: calling attachToNodeContent on an already attached Surface");
  }
  m_nodeContentHandle = nodeContentHandle;
  m_nodeContentHandle.value().addNode(m_rootView->getLocalRootArkUINode());
  RNOHMarker::logMarker(
      RNOHMarker::RNOHMarkerId::CONTENT_APPEARED, m_rnInstanceId);
}

void ArkUISurface::detachFromNodeContent() {
  if (!m_nodeContentHandle.has_value()) {
    throw RNOHError(
        "ArkUISurface: calling detachFromNodeContent on an already detached Surface");
  }
  m_nodeContentHandle.value().removeNode(m_rootView->getLocalRootArkUINode());
  m_nodeContentHandle.reset();
}

void ArkUISurface::updateConstraints(
    float minWidth,
    float minHeight,
    float maxWidth,
    float maxHeight,
    float viewportOffsetX,
    float viewportOffsetY,
    float pixelRatio,
    bool isRTL) {
  m_threadGuard.assertThread();

  // Direct Binding 模式：跳过 ShadowTree commit，让 ArkUI 自己计算布局
  if (m_directNodeManager && m_directNodeManager->isEnabled()) {
    DLOG(INFO) << "[DirectBinding] ArkUISurface::updateConstraints - using Direct Binding mode"
              << " surfaceId=" << m_surfaceId
              << " size=" << maxWidth << "x" << maxHeight;

    m_directNodeManager->onConstraintsChanged(
        m_surfaceId,
        minWidth,
        minHeight,
        maxWidth,
        maxHeight,
        viewportOffsetX,
        viewportOffsetY,
        pixelRatio,
        isRTL);

    // Direct Binding 模式下，需要手动通知 ArkTS 端更新 rootComponentSize
    // 因为跳过了 ShadowTree commit，RootViewComponentInstance::onLayoutChanged 不会被调用
    if (m_arkTSChannel) {
      folly::dynamic payload = folly::dynamic::object("surfaceId", m_surfaceId)(
          "width", maxWidth)("height", maxHeight);
      m_arkTSChannel->postMessage(
          "RNOH::ROOT_COMPONENT_DIMENSIONS_CHANGED", payload);
      DLOG(INFO) << "[DirectBinding] Posted ROOT_COMPONENT_DIMENSIONS_CHANGED"
                << " surfaceId=" << m_surfaceId
                << " width=" << maxWidth << " height=" << maxHeight;
    }

    return;
  }

  // 原有模式：走 ShadowTree commit 流程
  auto layoutConstraints = m_surfaceHandler.getLayoutConstraints();
  layoutConstraints.layoutDirection = isRTL
      ? facebook::react::LayoutDirection::RightToLeft
      : facebook::react::LayoutDirection::LeftToRight;

  layoutConstraints.maximumSize = {.width = maxWidth, .height = maxHeight};
  layoutConstraints.minimumSize = {.width = minWidth, .height = minHeight};
  auto layoutContext = m_surfaceHandler.getLayoutContext();
  layoutContext.viewportOffset = {viewportOffsetX, viewportOffsetY};
  layoutContext.pointScaleFactor = pixelRatio;
  m_surfaceHandler.constraintLayout(layoutConstraints, layoutContext);
}

facebook::react::Size ArkUISurface::measure(
    float minWidth,
    float minHeight,
    float maxWidth,
    float maxHeight,
    float viewportOffsetX,
    float viewportOffsetY,
    float pixelRatio,
    bool isRTL) {
  m_threadGuard.assertThread();

  // Direct Binding 模式：直接返回传入的约束尺寸
  // 因为在 Direct Binding 模式下，updateConstraints() 跳过了 ShadowTree commit，
  // 所以 m_surfaceHandler.measure() 返回的是旧的/过时的尺寸。
  // 我们应该直接返回传入的约束尺寸，让 ArkUI 负责实际的布局计算。
  if (m_directNodeManager && m_directNodeManager->isEnabled()) {
    DLOG(INFO) << "[DirectBinding] ArkUISurface::measure - returning constraint size directly"
              << " size=" << maxWidth << "x" << maxHeight;
    return {maxWidth, maxHeight};
  }

  // 原有模式：通过 ShadowTree 计算布局
  auto layoutConstraints = m_surfaceHandler.getLayoutConstraints();
  layoutConstraints.layoutDirection = isRTL
      ? facebook::react::LayoutDirection::RightToLeft
      : facebook::react::LayoutDirection::LeftToRight;

  layoutConstraints.maximumSize = {.width = maxWidth, .height = maxHeight};
  layoutConstraints.minimumSize = {.width = minWidth, .height = minHeight};
  auto layoutContext = m_surfaceHandler.getLayoutContext();
  layoutContext.viewportOffset = {viewportOffsetX, viewportOffsetY};
  layoutContext.pointScaleFactor = pixelRatio;
  return m_surfaceHandler.measure(layoutConstraints, layoutContext);
}

void ArkUISurface::start(
    float minWidth,
    float minHeight,
    float maxWidth,
    float maxHeight,
    float viewportOffsetX,
    float viewportOffsetY,
    float pixelRatio,
    bool isRTL,
    folly::dynamic const& initialProps,
    std::shared_ptr<facebook::react::LayoutAnimationDriver> const&
        animationDriver) {
  m_threadGuard.assertThread();
  this->setProps(initialProps);
  this->updateConstraints(
      minWidth,
      minHeight,
      maxWidth,
      maxHeight,
      viewportOffsetX,
      viewportOffsetY,
      pixelRatio,
      isRTL);
  m_surfaceHandler.start();
  auto mountingCoordinator = m_surfaceHandler.getMountingCoordinator();
  mountingCoordinator->setMountingOverrideDelegate(animationDriver);
}

void ArkUISurface::setProps(folly::dynamic const& props) {
  m_threadGuard.assertThread();
  m_surfaceHandler.setProps(props);
}

void ArkUISurface::stop(std::function<void()> onStop) {
  m_threadGuard.assertThread();
  m_taskExecutor->runTask(
      TaskThread::JS,
      [weakSelf = weak_from_this(),
       taskExecutor = m_taskExecutor,
       onStop = std::move(onStop)]() mutable {
        // mark as mutable, so that params are not treated as const, otherwise
        // subsequent std::move(onStop) will call copy ctor
        auto self = weakSelf.lock();
        if (self != nullptr &&
            self->m_surfaceHandler.getStatus() ==
                SurfaceHandler::Status::Running) {
          self->m_surfaceHandler.stop();
        }
        taskExecutor->runTask(
            TaskThread::MAIN,
            [onStop = std::move(onStop),
             // moving self here releases ArkUISurface on the main thread
             self = std::move(self)

        ] { onStop(); });
      });
}

void ArkUISurface::setDisplayMode(facebook::react::DisplayMode displayMode) {
  m_threadGuard.assertThread();
  m_surfaceHandler.setDisplayMode(displayMode);
}

Surface::LayoutContext ArkUISurface::getLayoutContext() {
  m_threadGuard.assertThread();
  return Surface::LayoutContext::from(m_surfaceHandler.getLayoutContext());
}

DisplayMetrics ArkUISurface::getDisplayMetrics() {
  DisplayMetrics result;

  m_taskExecutor->runSyncTask(TaskThread::MAIN, [this, &result] {
    result = m_displayMetricsManager->getDisplayMetrics();
  });
  return result;
}

std::weak_ptr<UIInputEventHandler> ArkUISurface::getUIInputEventHandler() {
  return m_touchEventHandler;
};

void ArkUISurface::setDirectNodeManager(DirectNodeManagerInterface::Shared directNodeManager) {
  m_directNodeManager = std::move(directNodeManager);
}

} // namespace rnoh

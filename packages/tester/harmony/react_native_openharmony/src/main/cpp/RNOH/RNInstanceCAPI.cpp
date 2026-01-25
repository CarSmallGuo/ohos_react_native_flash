/**
 * Copyright (c) 2024 Huawei Technologies Co., Ltd.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include "RNInstanceCAPI.h"

#include <react/renderer/componentregistry/native/NativeComponentRegistryBinding.h>
#include <react/renderer/runtimescheduler/RuntimeSchedulerCallInvoker.h>
#include <react/renderer/uimanager/UIManagerBinding.h>
#include <react/runtime/nativeviewconfig/LegacyUIManagerConstantsProviderBinding.h>
#include <memory>
#include "Assert.h"
#include "DirectNodeManager.h"
#include "DirectNodeManagerInterface.h"
#include "DisplayMetricsManager.h"
#include "NativeLogger.h"
#include "Performance/NativeTracing.h"
#include "RNInstance.h"
#include "RNOH/Assert.h"
#include "RNOH/Performance/RNOHMarker.h"
#include "RNOHError.h"
#include "TaskExecutor/TaskExecutor.h"

using namespace facebook;
namespace rnoh {

RNInstanceCAPI::~RNInstanceCAPI() noexcept {
  DLOG(INFO) << "~RNInstanceCAPI::start";
  if (m_unsubscribeUITickListener != nullptr) {
    m_unsubscribeUITickListener();
  }
  // clear non-thread-safe objects on the main thread
  // by moving them into a task
  // NOTE: we need to run this synchronously, because we need to make sure the
  // SchedulerDelegate is destroyed after the Scheduler, which itself must be
  // destroyed after the Surfaces.
  m_taskExecutor->runSyncTask(
      TaskThread::MAIN,
      [mountingManager = std::move(m_mountingManager),
       componentInstanceRegistry = std::move(m_componentInstanceRegistry),
       componentInstanceFactory = std::move(m_componentInstanceFactory),
       // NOTE: `ArkUISurface` is not copyable, but `std::function` is, so
       // we need to move the map into a shared_ptr first in order to capture it
       surfaces = std::make_shared<decltype(m_surfaceById)>(
           std::move(m_surfaceById))] {
        DLOG(INFO) << "~RNInstanceCAPI::MAIN";
        if (!surfaces->empty()) {
          LOG(WARNING)
              << "Not all React Native surfaces were destroyed before the Instance they are running in.";
        }
      });
  DLOG(INFO) << "~RNInstanceCAPI::stop";
}

size_t RNInstanceCAPI::getId() {
  return m_id;
}

void RNInstanceCAPI::synchronouslyUpdateViewOnUIThread(
    facebook::react::Tag tag,
    folly::dynamic props) {
  facebook::react::SystraceSection s(
      "#RNOH::RNInstanceCAPI::synchronouslyUpdateViewOnUIThread");
  VLOG(2) << "RNInstanceCAPI::synchronouslyUpdateViewOnUIThread";
  RNOH_ASSERT(m_taskExecutor->getCurrentTaskThread() == TaskThread::MAIN);

  auto componentInstance = m_componentInstanceRegistry->findByTag(tag);
  if (componentInstance == nullptr) {
    return;
  }

  auto componentHandle = componentInstance->getComponentHandle();
  auto componentDescriptor =
      m_scheduler->findComponentDescriptorByHandle_DO_NOT_USE_THIS_IS_BROKEN(
          componentHandle);
  if (componentDescriptor == nullptr) {
    LOG(ERROR)
        << "RNInstanceCAPI::synchronouslyUpdateViewOnUIThread: could not find componentDescriptor for tag: "
        << tag;
    return;
  }

  RNOHMarker::logMarker(
      RNOHMarker::RNOHMarkerId::FABRIC_UPDATE_UI_MAIN_THREAD_START, tag);
  m_mountingManager->updateView(tag, std::move(props), *componentDescriptor);
  RNOHMarker::logMarker(
      RNOHMarker::RNOHMarkerId::FABRIC_UPDATE_UI_MAIN_THREAD_END, tag);
}

void RNInstanceCAPI::attachRootView(
    NodeContentHandle nodeContentHandle,
    facebook::react::Tag surfaceId) {
  DLOG(INFO) << "RNInstanceCAPI::registerNodeContentHandle";
  auto it = m_surfaceById.find(surfaceId);
  if (it == m_surfaceById.end()) {
    LOG(ERROR) << "Surface with id: " << surfaceId << " not found";
    return;
  }
  it->second->attachToNodeContent(std::move(nodeContentHandle));
}

void RNInstanceCAPI::detachRootView(facebook::react::Tag surfaceId) {
  DLOG(INFO) << "RNInstanceCAPI::registerNodeContentHandle";
  auto it = m_surfaceById.find(surfaceId);
  if (it == m_surfaceById.end()) {
    LOG(ERROR) << "Surface with id: " << surfaceId << " not found";
    return;
  }
  it->second->detachFromNodeContent();
}

void RNInstanceCAPI::createSurface(
    facebook::react::Tag surfaceId,
    std::string const& moduleName) {
  DLOG(INFO) << "RNInstanceCAPI::createSurface";
  auto surface = std::make_shared<ArkUISurface>(
      m_taskExecutor,
      m_scheduler,
      m_componentInstanceRegistry,
      m_componentInstanceFactory,
      m_arkTSMessageHub,
      m_arkTSChannel,
      m_arkTSBridge,
      surfaceId,
      m_id,
      moduleName);

  // 设置 DirectNodeManager 到 ArkUISurface（用于 Direct Binding 模式下的横竖屏处理）
  if (m_directNodeManager) {
    surface->setDirectNodeManager(
        std::static_pointer_cast<DirectNodeManagerInterface>(m_directNodeManager));
    LOG(INFO) << "[DirectBinding] DirectNodeManager set to ArkUISurface, surfaceId=" << surfaceId;
  }

  m_surfaceById.emplace(surfaceId, std::move(surface));
}

void RNInstanceCAPI::updateSurfaceConstraints(
    facebook::react::Tag surfaceId,
    float minWidth,
    float minHeight,
    float maxWidth,
    float maxHeight,
    float viewportOffsetX,
    float viewportOffsetY,
    float pixelRatio,
    bool isRTL) {
  DLOG(INFO) << "RNInstanceCAPI::updateSurfaceConstraints";
  facebook::react::SystraceSection s(
      "#RNOH::RNInstanceCAPI::updateSurfaceConstraints");
  auto it = m_surfaceById.find(surfaceId);
  if (it == m_surfaceById.end()) {
    return;
  }
  it->second->updateConstraints(
      minWidth,
      minHeight,
      maxWidth,
      maxHeight,
      viewportOffsetX,
      viewportOffsetY,
      pixelRatio,
      isRTL);
}

facebook::react::Size RNInstanceCAPI::measureSurface(
    facebook::react::Tag surfaceId,
    float minWidth,
    float minHeight,
    float maxWidth,
    float maxHeight,
    float viewportOffsetX,
    float viewportOffsetY,
    float pixelRatio,
    bool isRTL) {
  DLOG(INFO) << "RNInstanceCAPI::measureSurface";
  facebook::react::SystraceSection s(
      "#RNOH::RNInstanceCAPI::updateSurfaceConstraints");
  auto it = m_surfaceById.find(surfaceId);
  if (it == m_surfaceById.end()) {
    throw FatalRNOHError("Invalid surfaceId");
  }
  return it->second->measure(
      minWidth,
      minHeight,
      maxWidth,
      maxHeight,
      viewportOffsetX,
      viewportOffsetY,
      pixelRatio,
      isRTL);
}

void RNInstanceCAPI::startSurface(
    facebook::react::Tag surfaceId,
    float minWidth,
    float minHeight,
    float maxWidth,
    float maxHeight,
    float viewportOffsetX,
    float viewportOffsetY,
    float pixelRatio,
    bool isRTL,
    folly::dynamic&& initialProps) {
  DLOG(INFO) << "RNInstanceCAPI::startSurface";
  auto it = m_surfaceById.find(surfaceId);
  if (it == m_surfaceById.end()) {
    return;
  }
  it->second->start(
      minWidth,
      minHeight,
      maxWidth,
      maxHeight,
      viewportOffsetX,
      viewportOffsetY,
      pixelRatio,
      isRTL,
      std::move(initialProps),
      m_animationDriver);
}

void RNInstanceCAPI::setSurfaceProps(
    facebook::react::Tag surfaceId,
    folly::dynamic&& props) {
  DLOG(INFO) << "RNInstanceCAPI::setSurfaceProps";
  facebook::react::SystraceSection s("#RNOH::RNInstanceCAPI::setSurfaceProps");
  auto it = m_surfaceById.find(surfaceId);
  if (it == m_surfaceById.end()) {
    return;
  }
  it->second->setProps(std::move(props));
}

void RNInstanceCAPI::stopSurface(
    facebook::react::Tag surfaceId,
    std::function<void()> onStop) {
  DLOG(INFO) << "RNInstanceCAPI::stopSurface";
  auto it = m_surfaceById.find(surfaceId);
  if (it == m_surfaceById.end()) {
    return;
  }
  it->second->stop(std::move(onStop));
}

void RNInstanceCAPI::destroySurface(facebook::react::Tag surfaceId) {
  DLOG(INFO) << "RNInstanceCAPI::destroySurface";
  auto it = m_surfaceById.find(surfaceId);
  if (it == m_surfaceById.end()) {
    return;
  }
  m_surfaceById.erase(it);
}

void RNInstanceCAPI::setSurfaceDisplayMode(
    facebook::react::Tag surfaceId,
    facebook::react::DisplayMode displayMode) {
  DLOG(INFO) << "RNInstanceCAPI::setSurfaceDisplayMode";
  facebook::react::SystraceSection s(
      "#RNOH::RNInstanceCAPI::setSurfaceDisplayMode");
  auto it = m_surfaceById.find(surfaceId);
  if (it == m_surfaceById.end()) {
    return;
  }
  it->second->setDisplayMode(displayMode);
}

ComponentInstance::Shared RNInstanceCAPI::findComponentInstanceByTag(
    facebook::react::Tag tag) {
  return m_componentInstanceRegistry->findByTag(tag);
}

std::optional<facebook::react::Tag>
RNInstanceCAPI::findComponentInstanceTagById(const std::string& id) {
  return m_componentInstanceRegistry->findTagById(id);
}

std::optional<std::string> RNInstanceCAPI::getNativeNodeIdByTag(
    facebook::react::Tag tag) const {
  auto componentInstance = m_componentInstanceRegistry->findByTag(tag);
  if (componentInstance == nullptr) {
    return std::nullopt;
  }
  return componentInstance->getLocalRootArkUINode().getId();
}

std::shared_ptr<TurboModuleProvider>
RNInstanceCAPI::createTurboModuleProvider() {
  DLOG(INFO) << "RNInstanceCAPI::createTurboModuleProvider";
  auto turboModuleProvider = std::make_shared<TurboModuleProvider>(
      std::make_shared<facebook::react::RuntimeSchedulerCallInvoker>(
          m_runtimeScheduler),
      std::move(m_turboModuleFactory),
      m_eventDispatcher,
      std::move(m_jsQueue),
      m_weakSelf);
  turboModuleProvider->installJSBindings(
      m_reactInstance->getUnbufferedRuntimeExecutor());
  return turboModuleProvider;
}

std::optional<Surface::Weak> RNInstanceCAPI::getSurfaceByRootTag(
    facebook::react::Tag rootTag) {
  auto it = m_surfaceById.find(rootTag);
  if (it == m_surfaceById.end()) {
    return std::nullopt;
  }
  return it->second;
};

void RNInstanceCAPI::installJSBindings(facebook::jsi::Runtime& rt) {
  // install `console.log` (etc.) implementation
  react::bindNativeLogger(rt, nativeLogger);
  // install tracing functions
  rnoh::setupTracing(rt);
  facebook::react::bindHasComponentProvider(
      rt, [this](std::string const& name) {
        return m_componentJSIBinderByName.contains(name);
      });

  facebook::react::LegacyUIManagerConstantsProviderBinding::install(
      rt,
      "getConstantsForViewManager",
      [this](auto& rt, auto const& name) -> jsi::Value {
        auto componentJSIBinder = m_componentJSIBinderByName.find(name);
        if (componentJSIBinder != m_componentJSIBinderByName.end()) {
          return componentJSIBinder->second->createBindings(rt);
        }
        LOG(ERROR) << "Couldn't find ComponentJSIBinder for: " << name;
        return nullptr;
      });

  facebook::react::LegacyUIManagerConstantsProviderBinding::install(
      rt, "getConstants", [](auto& rt) {
        return facebook::jsi::Value(facebook::jsi::Object(rt));
      });
}

void RNInstanceCAPI::setDirectNodeManager(
    std::shared_ptr<DirectNodeManager> directNodeManager) {
  m_directNodeManager = directNodeManager;
  DLOG(INFO) << "RNInstanceCAPI::setDirectNodeManager: DirectNodeManager set";
}

void RNInstanceCAPI::setDirectNodeManagerEnabled(bool enabled) {
  if (m_directNodeManager) {
    m_directNodeManager->setEnabled(enabled);
  }
}

void RNInstanceCAPI::initializeDirectNodeManager() {
  // 🔥 创建 DirectNodeManager
  // 需要：ComponentInstanceFactory, ComponentInstanceRegistry, TaskExecutor,
  //       DisplayMetricsManager (可选), UITicker (可选)

  // 使用 m_arkTSBridge 作为 DisplayMetricsManager（ArkTSBridge 实现了 DisplayMetricsManager 接口）
  DisplayMetricsManager::Shared displayMetricsManager = m_arkTSBridge;

  m_directNodeManager = std::make_shared<DirectNodeManager>(
      m_componentInstanceFactory,
      m_componentInstanceRegistry,
      m_taskExecutor,
      displayMetricsManager,
      m_uiTicker);

  // 设置到父类的 weak_ptr，供 SchedulerDelegate 使用
  m_weakDirectNodeManager = m_directNodeManager;

  LOG(INFO) << "[DirectBinding] DirectNodeManager initialized in RNInstanceCAPI, "
            << "displayMetricsManager=" << (displayMetricsManager ? "valid" : "null");
}

void RNInstanceCAPI::setupDirectNodeManagerBinding() {
  if (!m_directNodeManager) {
    DLOG(WARNING) << "RNInstanceCAPI::setupDirectNodeManagerBinding: "
                     "DirectNodeManager is null";
    return;
  }

  // 通过 runtimeExecutor 在 JS 线程中设置 UIManagerBinding
  m_reactInstance->getBufferedRuntimeExecutor()(
      [weakDirectNodeManager =
           std::weak_ptr<DirectNodeManager>(m_directNodeManager)](
          facebook::jsi::Runtime& rt) {
        auto directNodeManager = weakDirectNodeManager.lock();
        if (!directNodeManager) {
          return;
        }

        auto uiManagerBinding =
            facebook::react::UIManagerBinding::getBinding(rt);
        if (uiManagerBinding) {
          uiManagerBinding->setDirectNodeManager(
              std::static_pointer_cast<DirectNodeManagerInterface>(directNodeManager));
          DLOG(INFO) << "DirectNodeManager set to UIManagerBinding";
        } else {
          LOG(WARNING) << "UIManagerBinding not found, DirectNodeManager not "
                          "set";
        }
      });
}

} // namespace rnoh

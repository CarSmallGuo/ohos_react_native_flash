/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include "UIManagerBinding.h"

#include <cxxreact/SystraceSection.h>
#include <glog/logging.h>
#include <jsi/JSIDynamic.h>
#include <react/debug/react_native_assert.h>
#include <react/renderer/components/view/PointerEvent.h>
#include <react/renderer/core/LayoutableShadowNode.h>
#include <react/renderer/dom/DOM.h>
#include <react/renderer/runtimescheduler/RuntimeSchedulerBinding.h>
#include <react/renderer/uimanager/primitives.h>

#include <utility>

#include "bindingUtils.h"

// RNOH patch: DirectNodeManager support
#include "RNOH/DirectNodeManagerInterface.h"
#include <react/renderer/components/view/ViewProps.h>
#include <unordered_map>
#include <unordered_set>

// RNOH patch: Paragraph state rebuild for DirectBinding
// At createNode time, Paragraph's state has empty attributedString (children not yet appended).
// We rebuild it in completeRoot after all appendChild calls.
#include <react/renderer/components/text/ParagraphShadowNode.h>
#include <react/renderer/components/text/BaseTextShadowNode.h>
#include <react/renderer/core/ConcreteState.h>

// RNOH patch: Helper to check if a non-FormsView node still needs a native
// node in DirectBinding mode. In standard Fabric, Yoga handles layout for
// flattened views. In DirectBinding, ArkUI needs the actual container node
// to apply flexDirection/flexWrap/padding/gap, so we must NOT flatten views
// that carry non-default container layout properties.
static bool hasContainerLayoutProperties(
    const facebook::react::ShadowNode::Shared& shadowNode) {
  auto props = shadowNode->getProps();
  auto viewProps =
      std::dynamic_pointer_cast<const facebook::react::ViewProps>(props);
  if (!viewProps) {
    return false;
  }

  const auto& yogaStyle = viewProps->yogaStyle;

  // 1. Non-default flexDirection (default is Column)
  if (yogaStyle.flexDirection() != facebook::yoga::FlexDirection::Column) {
    return true;
  }

  // 2. Non-default flexWrap (default is NoWrap)
  if (yogaStyle.flexWrap() != facebook::yoga::Wrap::NoWrap) {
    return true;
  }

  // 3. Non-default justifyContent (default is FlexStart)
  if (yogaStyle.justifyContent() != facebook::yoga::Justify::FlexStart) {
    return true;
  }

  // 4. Non-default alignItems (default is Stretch)
  if (yogaStyle.alignItems() != facebook::yoga::Align::Stretch) {
    return true;
  }

  // 5. Padding on any edge
  for (auto edge : {facebook::yoga::Edge::All,
                     facebook::yoga::Edge::Left,
                     facebook::yoga::Edge::Right,
                     facebook::yoga::Edge::Top,
                     facebook::yoga::Edge::Bottom,
                     facebook::yoga::Edge::Start,
                     facebook::yoga::Edge::End,
                     facebook::yoga::Edge::Horizontal,
                     facebook::yoga::Edge::Vertical}) {
    if (yogaStyle.padding(edge).isDefined()) {
      return true;
    }
  }

  // 6. Gap (row/column/all)
  for (auto gutter : {facebook::yoga::Gutter::Row,
                       facebook::yoga::Gutter::Column,
                       facebook::yoga::Gutter::All}) {
    if (yogaStyle.gap(gutter).isDefined()) {
      return true;
    }
  }

  // 7. overflow: hidden (needs a container to clip children)
  if (yogaStyle.overflow() == facebook::yoga::Overflow::Hidden) {
    return true;
  }

  return false;
}

// Determines whether a ShadowNode needs a native ArkUI node in DirectBinding.
//
// Yoga's view flattening skips "layout-only" views but still computes their
// layout. In DirectBinding we rely on ArkUI's layout engine, so a flattened
// node truly disappears. We must therefore also check **self-affecting layout
// properties** (flex, margin, alignSelf, position, explicit dimensions) that
// would be lost on flattening. Truly transparent wrappers (no visual props,
// no container props, no self-layout props) can still be safely flattened.
static bool needsNativeNodeForDirectBinding(
    const facebook::react::ShadowNode::Shared& shadowNode) {
  // 1. FormsView (visual properties: backgroundColor, border, shadow, etc.)
  if (shadowNode->getTraits().check(
          facebook::react::ShadowNodeTraits::Trait::FormsView)) {
    return true;
  }

  // 2. Container layout properties (affect children's layout)
  if (hasContainerLayoutProperties(shadowNode)) {
    return true;
  }

  // 3. Self-affecting layout properties (lost if flattened)
  auto props = shadowNode->getProps();
  auto viewProps =
      std::dynamic_pointer_cast<const facebook::react::ViewProps>(props);
  if (!viewProps) {
    return false; // Non-View (RawText, etc.)
  }

  const auto& yogaStyle = viewProps->yogaStyle;

  // 3a. flex / flexGrow / flexShrink / flexBasis
  auto flexGrow = yogaStyle.flexGrow();
  if (flexGrow.isDefined() && flexGrow.unwrap() != 0.0f) {
    return true;
  }
  auto flexShrink = yogaStyle.flexShrink();
  if (flexShrink.isDefined() && flexShrink.unwrap() != 0.0f) {
    return true;
  }
  if (yogaStyle.flexBasis().isDefined()) {
    return true;
  }

  // 3b. margin on any edge
  for (auto edge : {facebook::yoga::Edge::All,
                     facebook::yoga::Edge::Left,
                     facebook::yoga::Edge::Right,
                     facebook::yoga::Edge::Top,
                     facebook::yoga::Edge::Bottom,
                     facebook::yoga::Edge::Start,
                     facebook::yoga::Edge::End,
                     facebook::yoga::Edge::Horizontal,
                     facebook::yoga::Edge::Vertical}) {
    if (yogaStyle.margin(edge).isDefined()) {
      return true;
    }
  }

  // 3c. alignSelf (non-Auto)
  if (yogaStyle.alignSelf() != facebook::yoga::Align::Auto) {
    return true;
  }

  // 3d. position: absolute
  if (yogaStyle.positionType() == facebook::yoga::PositionType::Absolute) {
    return true;
  }

  // 3e. explicit dimensions (point or percent width/height)
  if (yogaStyle.dimension(facebook::yoga::Dimension::Width).isDefined() ||
      yogaStyle.dimension(facebook::yoga::Dimension::Height).isDefined()) {
    return true;
  }

  // Truly transparent wrapper — safe to flatten
  return false;
}

namespace facebook::react {

void UIManagerBinding::createAndInstallIfNeeded(
    jsi::Runtime& runtime,
    const std::shared_ptr<UIManager>& uiManager) {
  auto uiManagerModuleName = "nativeFabricUIManager";

  auto uiManagerValue =
      runtime.global().getProperty(runtime, uiManagerModuleName);
  if (uiManagerValue.isUndefined()) {
    // The global namespace does not have an instance of the binding;
    // we need to create, install and return it.
    auto uiManagerBinding = std::make_shared<UIManagerBinding>(uiManager);
    auto object = jsi::Object::createFromHostObject(runtime, uiManagerBinding);
    runtime.global().setProperty(
        runtime, uiManagerModuleName, std::move(object));
  }
}

std::shared_ptr<UIManagerBinding> UIManagerBinding::getBinding(
    jsi::Runtime& runtime) {
  auto uiManagerModuleName = "nativeFabricUIManager";

  auto uiManagerValue =
      runtime.global().getProperty(runtime, uiManagerModuleName);
  if (uiManagerValue.isUndefined()) {
    return nullptr;
  }

  auto uiManagerObject = uiManagerValue.asObject(runtime);
  return uiManagerObject.getHostObject<UIManagerBinding>(runtime);
}

UIManagerBinding::UIManagerBinding(std::shared_ptr<UIManager> uiManager)
    : uiManager_(std::move(uiManager)) {}

UIManagerBinding::~UIManagerBinding() {
  LOG(WARNING) << "UIManagerBinding::~UIManagerBinding() was called (address: "
               << this << ").";
}

jsi::Value UIManagerBinding::getInspectorDataForInstance(
    jsi::Runtime& runtime,
    const EventEmitter& eventEmitter) const {
  auto eventTarget = eventEmitter.eventTarget_;
  EventEmitter::DispatchMutex().lock();

  if (!runtime.global().hasProperty(runtime, "__fbBatchedBridge") ||
      !eventTarget) {
    return jsi::Value::undefined();
  }

  eventTarget->retain(runtime);
  auto instanceHandle = eventTarget->getInstanceHandle(runtime);
  eventTarget->release(runtime);
  EventEmitter::DispatchMutex().unlock();

  if (instanceHandle.isUndefined()) {
    return jsi::Value::undefined();
  }

  return callMethodOfModule(
      runtime,
      "ReactFabric",
      "getInspectorDataForInstance",
      {std::move(instanceHandle)});
}

void UIManagerBinding::dispatchEvent(
    jsi::Runtime& runtime,
    const EventTarget* eventTarget,
    const std::string& type,
    ReactEventPriority priority,
    const EventPayload& eventPayload) const {
  SystraceSection s("UIManagerBinding::dispatchEvent", "type", type);

  if (eventPayload.getType() == EventPayloadType::PointerEvent) {
    auto pointerEvent = static_cast<const PointerEvent&>(eventPayload);
    auto dispatchCallback = [this, &runtime](
                                const ShadowNode& targetNode,
                                const std::string& type,
                                ReactEventPriority priority,
                                const EventPayload& eventPayload) {
      auto eventTarget = targetNode.getEventEmitter()->getEventTarget();
      if (eventTarget != nullptr) {
        eventTarget->retain(runtime);
        this->dispatchEventToJS(
            runtime, eventTarget.get(), type, priority, eventPayload);
        eventTarget->release(runtime);
      }
    };
    auto targetNode = PointerEventsProcessor::getShadowNodeFromEventTarget(
        runtime, eventTarget);
    if (targetNode != nullptr) {
      pointerEventsProcessor_.interceptPointerEvent(
          targetNode,
          type,
          priority,
          pointerEvent,
          dispatchCallback,
          *uiManager_);
    }
  } else {
    dispatchEventToJS(runtime, eventTarget, type, priority, eventPayload);
  }
}

void UIManagerBinding::dispatchEventToJS(
    jsi::Runtime& runtime,
    const EventTarget* eventTarget,
    const std::string& type,
    ReactEventPriority priority,
    const EventPayload& eventPayload) const {
  auto payload = eventPayload.asJSIValue(runtime);

  // If a payload is null, the factory has decided to cancel the event
  if (payload.isNull()) {
    return;
  }

  auto instanceHandle = eventTarget != nullptr ? [&]() {
    auto instanceHandle = eventTarget->getInstanceHandle(runtime);
    if (instanceHandle.isUndefined()) {
      return jsi::Value::null();
    }

    // Mixing `target` into `payload`.
    if (!payload.isObject()) {
      LOG(ERROR) << "payload for dispatchEvent is not an object: "
                 << eventTarget->getTag();
    }
    react_native_assert(payload.isObject());
    payload.asObject(runtime).setProperty(
        runtime, "target", eventTarget->getTag());
    return instanceHandle;
  }()
                                               : jsi::Value::null();

  if (instanceHandle.isNull()) {
    // [TouchDiag] Always log during diagnostics
    LOG(INFO) << "[TouchDiag] instanceHandle is null, event of type " << type
              << " will be dropped, tag=" << (eventTarget ? eventTarget->getTag() : -1);
  }

  currentEventPriority_ = priority;
  if (eventHandler_) {
    eventHandler_->call(
        runtime,
        std::move(instanceHandle),
        jsi::String::createFromUtf8(runtime, type),
        std::move(payload));
  }
  currentEventPriority_ = ReactEventPriority::Default;
}

void UIManagerBinding::invalidate() const {
  uiManager_->setDelegate(nullptr);
}

static void validateArgumentCount(
    jsi::Runtime& runtime,
    const std::string& methodName,
    size_t expected,
    size_t actual) {
  if (actual < expected) {
    throw jsi::JSError(
        runtime,
        methodName + " requires " + std::to_string(expected) +
            " arguments, but only " + std::to_string(actual) + " were passed");
  }
}

jsi::Value UIManagerBinding::get(
    jsi::Runtime& runtime,
    const jsi::PropNameID& name) {
  auto methodName = name.utf8(runtime);

  // Convert shared_ptr<UIManager> to a raw ptr
  // Why? Because:
  // 1) UIManagerBinding strongly retains UIManager. The JS VM
  //    strongly retains UIManagerBinding (through the JSI).
  //    These functions are JSI functions and are only called via
  //    the JS VM; if the JS VM is torn down, those functions can't
  //    execute and these lambdas won't execute.
  // 2) The UIManager is only deallocated when all references to it
  //    are deallocated, including the UIManagerBinding. That only
  //    happens when the JS VM is deallocated. So, the raw pointer
  //    is safe.
  //
  // Even if it's safe, why not just use shared_ptr anyway as
  //  extra insurance?
  // 1) Using shared_ptr or weak_ptr when they're not needed is
  //    a pessimisation. It's more instructions executed without
  //    any additional value in this case.
  // 2) How and when exactly these lambdas is deallocated is
  //    complex. Adding shared_ptr to them which causes the UIManager
  //    to potentially live longer is unnecessary, complicated cognitive
  //    overhead.
  // 3) There is a strong suspicion that retaining UIManager from
  //    these C++ lambdas, which are retained by an object that is held onto
  //    by the JSI, caused some crashes upon deallocation of the
  //    Scheduler and JS VM. This could happen if, for instance, C++
  //    semantics cause these lambda to not be deallocated until
  //    a CPU tick (or more) after the JS VM is deallocated.
  UIManager* uiManager = uiManager_.get();

  // Semantic: Creates a new node with given pieces.
  if (methodName == "createNode") {
    LOG(INFO) << "[UIManagerBinding::get] Branch: createNode (has DirectNodeManager support)";
    auto paramCount = 5;
    // RNOH patch: capture this for DirectNodeManager access
    auto weakDirectNodeManager = m_directNodeManager;
    return jsi::Function::createFromHostFunction(
        runtime,
        name,
        paramCount,
        [uiManager, methodName, paramCount, weakDirectNodeManager](
            jsi::Runtime& runtime,
            const jsi::Value& /*thisValue*/,
            const jsi::Value* arguments,
            size_t count) -> jsi::Value {
          try {
            validateArgumentCount(runtime, methodName, paramCount, count);

            auto instanceHandle =
                instanceHandleFromValue(runtime, arguments[4], arguments[0]);
            if (!instanceHandle) {
              react_native_assert(false);
              return jsi::Value::undefined();
            }

            // RNOH patch: DirectNodeManager mode
            auto directNodeManager = weakDirectNodeManager.lock();
            if (directNodeManager && directNodeManager->isEnabled()) {
              // 创建 ShadowNode（需要获取 Props 等数据）
              auto shadowNode = uiManager->createNode(
                  tagFromValue(arguments[0]),
                  stringFromValue(runtime, arguments[1]),
                  surfaceIdFromValue(runtime, arguments[2]),
                  RawProps(runtime, arguments[3]),
                  std::move(instanceHandle));

              // RNOH patch: Enable EventEmitter for DirectBinding mode.
              // In standard Fabric, completeSurface → updateMountedFlag →
              // ShadowNode::setMounted(true) → EventEmitter::setEnabled(true)
              // enables the EventTarget for retain/release during event dispatch.
              // DirectBinding skips completeSurface entirely, so setMounted is
              // never called. Without this, EventTarget::enabled_ stays false,
              // retain() is a NO-OP, and the retain/release cycle breaks —
              // causing touch events to not be processed by JS.
              shadowNode->setMounted(true);

              // 🔥 v3.15: DirectBinding 模式下的节点创建判断
              // 除了 FormsView trait，还检查容器布局属性 (flexDirection/flexWrap/padding/gap)
              // 因为 DirectBinding 不经过 Yoga 布局，ArkUI 需要实际的容器节点来应用这些属性
              // 如果被扁平化（跳过创建），容器的布局属性会丢失
              bool needsNativeNode = needsNativeNodeForDirectBinding(shadowNode);

              if (needsNativeNode) {
                // 🔥 DEBUG: 打印 Props 中的 width/height 信息
                auto props = shadowNode->getProps();
                auto viewProps = std::dynamic_pointer_cast<const ViewProps>(props);
                if (viewProps) {
                  const auto& yogaStyle = viewProps->yogaStyle;
                  auto widthDim = yogaStyle.dimension(yoga::Dimension::Width);
                  auto heightDim = yogaStyle.dimension(yoga::Dimension::Height);
                  LOG(INFO) << "[UIManagerBinding::pushCreate] tag=" << shadowNode->getTag()
                            << " componentName=" << shadowNode->getComponentName()
                            << " | width: unit=" << static_cast<int>(widthDim.unit())
                            << " defined=" << (widthDim.value().isDefined() ? "Y" : "N")
                            << " value=" << (widthDim.value().isDefined() ? widthDim.value().unwrap() : 0.0f)
                            << " | height: unit=" << static_cast<int>(heightDim.unit())
                            << " defined=" << (heightDim.value().isDefined() ? "Y" : "N")
                            << " value=" << (heightDim.value().isDefined() ? heightDim.value().unwrap() : 0.0f);
                }

                // 将当前节点的 CREATE 操作放入队列
                directNodeManager->pushCreate(
                    shadowNode->getTag(),
                    shadowNode->getSurfaceId(),
                    std::string(shadowNode->getComponentName()),
                    shadowNode->getComponentHandle(),
                    shadowNode->getProps(),
                    shadowNode->getState(),
                    shadowNode->getEventEmitter());
              } else {
                LOG(INFO) << "[UIManagerBinding::createNode] Skipping non-concrete view: tag="
                          << shadowNode->getTag()
                          << ", componentName=" << shadowNode->getComponentName();
              }

              return valueFromShadowNode(runtime, shadowNode, true);
            }

            // 原有逻辑
            return valueFromShadowNode(
                runtime,
                uiManager->createNode(
                    tagFromValue(arguments[0]),
                    stringFromValue(runtime, arguments[1]),
                    surfaceIdFromValue(runtime, arguments[2]),
                    RawProps(runtime, arguments[3]),
                    std::move(instanceHandle)),
                true);
          } catch (const std::logic_error& ex) {
            LOG(FATAL) << "logic_error in createNode: " << ex.what();
          }
        });
  }

  if (methodName == "setIsJSResponder") {
    LOG(INFO) << "[UIManagerBinding::get] Branch: setIsJSResponder (NO DirectNodeManager support)";
    auto paramCount = 3;
    return jsi::Function::createFromHostFunction(
        runtime,
        name,
        paramCount,
        [uiManager, methodName, paramCount](
            jsi::Runtime& runtime,
            const jsi::Value& /*thisValue*/,
            const jsi::Value* arguments,
            size_t count) -> jsi::Value {
          validateArgumentCount(runtime, methodName, paramCount, count);

          uiManager->setIsJSResponder(
              shadowNodeFromValue(runtime, arguments[0]),
              arguments[1].getBool(),
              arguments[2].getBool());

          return jsi::Value::undefined();
        });
  }

  if (methodName == "findNodeAtPoint") {
    LOG(INFO) << "[UIManagerBinding::get] Branch: findNodeAtPoint (NO DirectNodeManager support)";
    auto paramCount = 4;
    return jsi::Function::createFromHostFunction(
        runtime,
        name,
        paramCount,
        [uiManager, methodName, paramCount](
            jsi::Runtime& runtime,
            const jsi::Value& /*thisValue*/,
            const jsi::Value* arguments,
            size_t count) {
          validateArgumentCount(runtime, methodName, paramCount, count);

          auto node = shadowNodeFromValue(runtime, arguments[0]);
          auto locationX = (Float)arguments[1].getNumber();
          auto locationY = (Float)arguments[2].getNumber();
          auto onSuccessFunction =
              arguments[3].getObject(runtime).getFunction(runtime);
          auto targetNode =
              uiManager->findNodeAtPoint(node, Point{locationX, locationY});

          if (!targetNode) {
            onSuccessFunction.call(runtime, jsi::Value::null());
            return jsi::Value::undefined();
          }

          auto& eventTarget = targetNode->getEventEmitter()->eventTarget_;

          EventEmitter::DispatchMutex().lock();
          eventTarget->retain(runtime);
          auto instanceHandle = eventTarget->getInstanceHandle(runtime);
          eventTarget->release(runtime);
          EventEmitter::DispatchMutex().unlock();

          onSuccessFunction.call(runtime, std::move(instanceHandle));
          return jsi::Value::undefined();
        });
  }

  // Semantic: Clones the node with *same* props and *given* children.
  if (methodName == "cloneNodeWithNewChildren") {
    LOG(INFO) << "[UIManagerBinding::get] Branch: cloneNodeWithNewChildren (has DirectNodeManager support)";
    auto paramCount = 2;
    // RNOH patch: capture this for DirectNodeManager access
    auto weakDirectNodeManager = m_directNodeManager;
    return jsi::Function::createFromHostFunction(
        runtime,
        name,
        paramCount,
        [uiManager, methodName, weakDirectNodeManager](
            jsi::Runtime& runtime,
            const jsi::Value& /*thisValue*/,
            const jsi::Value* arguments,
            size_t count) -> jsi::Value {
          // TODO: re-enable when passChildrenWhenCloningPersistedNodes is
          // rolled out
          // validateArgumentCount(runtime, methodName, paramCount, count);

          auto newChildren = count > 1 ? shadowNodeListFromValue(runtime, arguments[1])
                                       : ShadowNode::emptySharedShadowNodeSharedList();

          // 克隆节点（更新 ShadowNode 层的子节点关系）
          auto clonedNode = uiManager->cloneNode(
              *shadowNodeFromValue(runtime, arguments[0]),
              newChildren,
              RawProps());

          // RNOH patch: DirectNodeManager mode
          auto directNodeManager = weakDirectNodeManager.lock();
          if (directNodeManager && directNodeManager->isEnabled()) {
            // 注意：cloneNode 已经在 UIManager 中触发了 uiManagerDidCloneNodeWithNewChildren
            // 这里不需要额外处理，因为子节点的添加已经通过 appendChild 处理
            // 只需要返回克隆的节点即可
            LOG(INFO) << "[UIManagerBinding] cloneNodeWithNewChildren: tag="
                      << clonedNode->getTag() << ", newChildren.size="
                      << (newChildren ? newChildren->size() : 0);
          }

          return valueFromShadowNode(runtime, clonedNode, true);
        });
  }

  // Semantic: Clones the node with *given* props and *same* children.
  if (methodName == "cloneNodeWithNewProps") {
    LOG(INFO) << "[UIManagerBinding::get] Branch: cloneNodeWithNewProps (has DirectNodeManager support)";
    auto paramCount = 2;
    // RNOH patch: capture this for DirectNodeManager access
    auto weakDirectNodeManager = m_directNodeManager;
    return jsi::Function::createFromHostFunction(
        runtime,
        name,
        paramCount,
        [uiManager, methodName, paramCount, weakDirectNodeManager](
            jsi::Runtime& runtime,
            const jsi::Value& /*thisValue*/,
            const jsi::Value* arguments,
            size_t count) -> jsi::Value {
          validateArgumentCount(runtime, methodName, paramCount, count);

          // RNOH patch: DirectNodeManager mode
          auto directNodeManager = weakDirectNodeManager.lock();
          if (directNodeManager && directNodeManager->isEnabled()) {
            // 正常调用 cloneNode（不会触发 commit！）
            // 这样才能保证 Props 正确累积
            auto clonedNode = uiManager->cloneNode(
                *shadowNodeFromValue(runtime, arguments[0]),
                nullptr,
                RawProps(runtime, arguments[1]));

            // 放入 UPDATE 队列
            directNodeManager->pushUpdateProps(
                clonedNode->getTag(), clonedNode->getProps());

            // 返回 clonedNode（保持 Props 一致性）
            return valueFromShadowNode(runtime, clonedNode, true);
          }

          // 原有逻辑
          return valueFromShadowNode(
              runtime,
              uiManager->cloneNode(
                  *shadowNodeFromValue(runtime, arguments[0]),
                  nullptr,
                  RawProps(runtime, arguments[1])),
              true);
        });
  }

  // Semantic: Clones the node with *given* props and *given* children.
  if (methodName == "cloneNodeWithNewChildrenAndProps") {
    LOG(INFO) << "[UIManagerBinding::get] Branch: cloneNodeWithNewChildrenAndProps (has DirectNodeManager support)";
    auto paramCount = 3;
    // RNOH patch: capture this for DirectNodeManager access
    auto weakDirectNodeManager = m_directNodeManager;
    return jsi::Function::createFromHostFunction(
        runtime,
        name,
        paramCount,
        [uiManager, methodName, weakDirectNodeManager](
            jsi::Runtime& runtime,
            const jsi::Value& /*thisValue*/,
            const jsi::Value* arguments,
            size_t count) -> jsi::Value {
          // TODO: re-enable when passChildrenWhenCloningPersistedNodes is
          // rolled out
          // validateArgumentCount(runtime, methodName, paramCount, count);

          bool hasChildrenArg = count == 3;
          auto newChildren = hasChildrenArg
              ? shadowNodeListFromValue(runtime, arguments[1])
              : ShadowNode::emptySharedShadowNodeSharedList();

          // 先检查是否有 props 更新
          bool hasPropsUpdate = hasChildrenArg ? (count >= 3) : (count >= 2);

          // 克隆节点（更新 ShadowNode 层的 props 和子节点）
          auto clonedNode = uiManager->cloneNode(
              *shadowNodeFromValue(runtime, arguments[0]),
              newChildren,
              RawProps(runtime, arguments[hasChildrenArg ? 2 : 1]));

          // RNOH patch: DirectNodeManager mode
          auto directNodeManager = weakDirectNodeManager.lock();
          if (directNodeManager && directNodeManager->isEnabled()) {
            // 如果有 props 更新，放入 UPDATE_PROPS 队列
            if (hasPropsUpdate) {
              directNodeManager->pushUpdateProps(
                  clonedNode->getTag(), clonedNode->getProps());
            }

            // 注意：cloneNode 已经在 UIManager 中触发了 uiManagerDidCloneNodeWithNewChildren
            // 子节点的添加已经通过 appendChild 处理
            LOG(INFO) << "[UIManagerBinding] cloneNodeWithNewChildrenAndProps: tag="
                      << clonedNode->getTag() << ", hasProps=" << hasPropsUpdate
                      << ", newChildren.size=" << (newChildren ? newChildren->size() : 0);
          }

          return valueFromShadowNode(runtime, clonedNode, true);
        });
  }

  if (methodName == "appendChild") {
    LOG(INFO) << "[UIManagerBinding::get] Branch: appendChild (has DirectNodeManager support)";
    auto paramCount = 2;
    // RNOH patch: capture this for DirectNodeManager access
    auto weakDirectNodeManager = m_directNodeManager;
    return jsi::Function::createFromHostFunction(
        runtime,
        name,
        paramCount,
        [uiManager, methodName, paramCount, weakDirectNodeManager](
            jsi::Runtime& runtime,
            const jsi::Value& /*thisValue*/,
            const jsi::Value* arguments,
            size_t count) -> jsi::Value {
          validateArgumentCount(runtime, methodName, paramCount, count);

          auto parentNode = shadowNodeFromValue(runtime, arguments[0]);
          auto childNode = shadowNodeFromValue(runtime, arguments[1]);

          // 🔥 始终调用 uiManager->appendChild() 建立 ShadowNode 层面的父子关系
          // 这对于 Layout 计算、Differentiator 等功能至关重要
          uiManager->appendChild(parentNode, childNode);

          // RNOH patch: DirectNodeManager mode
          // 如果启用了 DirectNodeManager，额外记录操作到队列
          auto directNodeManager = weakDirectNodeManager.lock();
          if (directNodeManager && directNodeManager->isEnabled()) {
            // 🔥 v3.15: 使用 needsNativeNodeForDirectBinding 替代 FormsView
            // 确保具有容器布局属性的节点也被正确处理
            bool parentNeedsNative = needsNativeNodeForDirectBinding(parentNode);
            bool childNeedsNative = needsNativeNodeForDirectBinding(childNode);

            if (childNeedsNative) {
              if (parentNeedsNative) {
                // 正常情况：父子都是 concrete view
                directNodeManager->pushAppendChild(
                    parentNode->getTag(), childNode->getTag());
              } else {
                // 父节点不是 concrete view (View Flattening).
                // Skip pushAppendChild here — the parent has no ArkUI node.
                // completeRoot will walk the full shadow tree and attach
                // this child to the nearest concrete ancestor.
                LOG(INFO) << "[UIManagerBinding::appendChild] Parent is not concrete view, "
                          << "parent tag=" << parentNode->getTag()
                          << ", child tag=" << childNode->getTag()
                          << " (deferred to completeRoot)";
              }
            } else {
              LOG(INFO) << "[UIManagerBinding::appendChild] Skipping non-concrete child: tag="
                        << childNode->getTag();
            }
          }

          return jsi::Value::undefined();
        });
  }
  // TODO: remove when passChildrenWhenCloningPersistedNodes is rolled out
  if (methodName == "createChildSet") {
    LOG(INFO) << "[UIManagerBinding::get] Branch: createChildSet (NO DirectNodeManager support)";
    return jsi::Function::createFromHostFunction(
        runtime,
        name,
        0,
        [](jsi::Runtime& runtime,
           const jsi::Value& /*thisValue*/,
           const jsi::Value* /*arguments*/,
           size_t /*count*/) -> jsi::Value {
          auto shadowNodeList = std::make_shared<ShadowNode::ListOfShared>(
              ShadowNode::ListOfShared({}));
          return valueFromShadowNodeList(runtime, shadowNodeList);
        });
  }

  // TODO: remove when passChildrenWhenCloningPersistedNodes is rolled out
  if (methodName == "appendChildToSet") {
    LOG(INFO) << "[UIManagerBinding::get] Branch: appendChildToSet (NO DirectNodeManager support)";
    auto paramCount = 2;
    return jsi::Function::createFromHostFunction(
        runtime,
        name,
        paramCount,
        [methodName, paramCount](
            jsi::Runtime& runtime,
            const jsi::Value& /*thisValue*/,
            const jsi::Value* arguments,
            size_t count) -> jsi::Value {
          validateArgumentCount(runtime, methodName, paramCount, count);

          auto shadowNodeList = shadowNodeListFromValue(runtime, arguments[0]);
          auto shadowNode = shadowNodeFromValue(runtime, arguments[1]);
          shadowNodeList->push_back(shadowNode);
          return jsi::Value::undefined();
        });
  }

  if (methodName == "completeRoot") {
    LOG(INFO) << "[UIManagerBinding::get] Branch: completeRoot (has DirectNodeManager support)";
    auto paramCount = 2;
    // RNOH patch: capture this for DirectNodeManager access
    auto weakDirectNodeManager = m_directNodeManager;
    return jsi::Function::createFromHostFunction(
        runtime,
        name,
        paramCount,
        [uiManager, methodName, paramCount, weakDirectNodeManager](
            jsi::Runtime& runtime,
            const jsi::Value& /*thisValue*/,
            const jsi::Value* arguments,
            size_t count) -> jsi::Value {
          LOG(INFO) << "[StreamingCreate] completeRoot CALLED!";

          validateArgumentCount(runtime, methodName, paramCount, count);

          auto surfaceId = surfaceIdFromValue(runtime, arguments[0]);

          LOG(INFO) << "[StreamingCreate] completeRoot surfaceId=" << surfaceId;

          // RNOH patch: DirectNodeManager mode
          auto directNodeManager = weakDirectNodeManager.lock();

          LOG(INFO) << "[StreamingCreate] completeRoot: directNodeManager="
                    << (directNodeManager ? "exists" : "null")
                    << ", enabled=" << (directNodeManager ? directNodeManager->isEnabled() : false);

          if (directNodeManager && directNodeManager->isEnabled()) {
            LOG(INFO) << "[StreamingCreate] completeRoot called, surfaceId=" << surfaceId;

            // 核心切断点：不调用 completeSurface
            // 这样就不会触发 ShadowTree.commit() → Yoga 布局 → Diff

            // 🔥 v3.15: 递归查找需要原生节点的 children 并添加到 RootView
            // 使用 needsNativeNodeForDirectBinding 替代 FormsView 检查
            // 确保具有容器布局属性的节点不被跳过
            auto rootChildren = shadowNodeListFromValue(runtime, arguments[1]);
            if (rootChildren) {
              LOG(INFO) << "[StreamingCreate] completeRoot: got " << rootChildren->size() << " root children";

              // 递归函数：查找并添加需要原生节点的 children
              // 同时收集每个 concrete 父节点的期望子节点集合，用于后续 diff 移除旧子节点
              std::unordered_map<facebook::react::Tag,
                  std::unordered_set<facebook::react::Tag>> expectedChildrenByParent;
              std::function<void(const ShadowNode::Shared&, facebook::react::Tag)> addConcreteChildren;
              addConcreteChildren = [&](const ShadowNode::Shared& node, facebook::react::Tag concreteParentTag) {
                bool needsNative = needsNativeNodeForDirectBinding(node);

                if (needsNative) {
                  // Concrete node: attach to nearest concrete ancestor
                  expectedChildrenByParent[concreteParentTag].insert(node->getTag());
                  directNodeManager->pushAppendChild(concreteParentTag, node->getTag());
                  LOG(INFO) << "[StreamingCreate] completeRoot: adding tag="
                            << node->getTag() << " to concrete parent tag=" << concreteParentTag;
                  // Ensure this concrete node has an entry (even if leaf with no children)
                  expectedChildrenByParent[node->getTag()];
                  // 🔥 View Flattening: continue recursing into this concrete node's children
                  // to handle nested non-concrete intermediaries (e.g., cardBody, cardHeaderText)
                  for (const auto& child : node->getChildren()) {
                    addConcreteChildren(child, node->getTag());
                  }
                } else {
                  // Non-concrete node (View Flattening): skip this node,
                  // attach its children directly to the same concrete parent
                  LOG(INFO) << "[StreamingCreate] completeRoot: flattening non-concrete tag="
                            << node->getTag() << ", reparenting children to tag=" << concreteParentTag;
                  for (const auto& child : node->getChildren()) {
                    addConcreteChildren(child, concreteParentTag);
                  }
                }
              };

              // RNOH patch: 全层级页面转场支持
              // 确保 root 也有 entry（处理 rootChildren 为空的情况）
              expectedChildrenByParent[surfaceId];

              // 添加新子节点（已有去重检查跳过重复）
              for (const auto& child : *rootChildren) {
                addConcreteChildren(child, surfaceId);
              }

              // 对所有 concrete 父节点 diff 移除旧子节点（包括 root 和内部节点）
              // 这解决了旧版 removeStaleRootChildren 只处理 root 层级的问题，
              // 现在内部节点（如 tag=26）的子节点变更也能被正确检测和清理。
              directNodeManager->removeStaleChildrenAtAllLevels(expectedChildrenByParent);

              // RNOH patch: Rebuild Paragraph state for DirectBinding
              // At createNode time, Paragraph's initial state has an empty
              // attributedString because children (RawText) haven't been
              // appended yet. Now that the shadow tree is fully built,
              // traverse to find Paragraph nodes, build their AttributedString
              // from children, and push UPDATE_STATE so TextComponentInstance
              // receives the actual text content.
              std::function<void(const ShadowNode::Shared&)> rebuildParagraphStates;
              rebuildParagraphStates = [&](const ShadowNode::Shared& node) {
                auto paragraphNode = std::dynamic_pointer_cast<
                    const ParagraphShadowNode>(node);
                if (paragraphNode && !paragraphNode->getChildren().empty()) {
                  // Build AttributedString from children (RawText, Text, etc.)
                  auto textAttributes = TextAttributes::defaultTextAttributes();
                  textAttributes.fontSizeMultiplier = 1.0f;
                  auto paragraphProps = std::dynamic_pointer_cast<
                      const ParagraphProps>(paragraphNode->getProps());
                  if (paragraphProps) {
                    textAttributes.apply(paragraphProps->textAttributes);
                  }

                  auto attributedString = AttributedString{};
                  auto attachments = BaseTextShadowNode::Attachments{};
                  BaseTextShadowNode::buildAttributedString(
                      textAttributes, *paragraphNode,
                      attributedString, attachments);
                  attributedString.setBaseTextAttributes(textAttributes);

                  if (!attributedString.getFragments().empty()) {
                    // Get layoutManager from the ShadowNode object (set by
                    // ParagraphComponentDescriptor::adopt), NOT from the initial
                    // State. The initial State's layoutManager is an empty
                    // weak_ptr because createInitialState() returns a
                    // default-constructed ParagraphState.
                    using ParagraphConcreteState =
                        ConcreteState<ParagraphState, true>;
                    auto initialState = std::dynamic_pointer_cast<
                        const ParagraphConcreteState>(
                        paragraphNode->getState());
                    auto textLayoutManager =
                        paragraphNode->getTextLayoutManager();
                    if (initialState && textLayoutManager) {
                      auto newStateData =
                          std::make_shared<const ParagraphState>(
                              ParagraphState{
                                  attributedString,
                                  paragraphProps
                                      ? paragraphProps->paragraphAttributes
                                      : ParagraphAttributes{},
                                  textLayoutManager});
                      auto newState =
                          std::make_shared<const ParagraphConcreteState>(
                              newStateData, *initialState);

                      LOG(INFO)
                          << "[TextDbg] completeRoot: rebuilt Paragraph state"
                          << " tag=" << node->getTag()
                          << " fragments="
                          << attributedString.getFragments().size();

                      directNodeManager->pushUpdateState(
                          node->getTag(),
                          std::static_pointer_cast<const State>(newState));
                    }
                  }
                }
                // Recurse into all children
                for (const auto& child : node->getChildren()) {
                  rebuildParagraphStates(child);
                }
              };
              for (const auto& child : *rootChildren) {
                rebuildParagraphStates(child);
              }
            } else {
              LOG(WARNING) << "[StreamingCreate] completeRoot: rootChildren is null!";
            }

            // 调度 flush 到主线程
            LOG(INFO) << "[StreamingCreate] completeRoot: calling scheduleFlush";
            directNodeManager->scheduleFlush(surfaceId);

            return jsi::Value::undefined();
          }

          // 原有逻辑
          auto runtimeSchedulerBinding =
              RuntimeSchedulerBinding::getBinding(runtime);
          // auto surfaceId = surfaceIdFromValue(runtime, arguments[0]);

          auto shadowNodeList = shadowNodeListFromValue(runtime, arguments[1]);
          uiManager->completeSurface(
              surfaceId,
              shadowNodeList,
              {.enableStateReconciliation = true, .mountSynchronously = false});

          return jsi::Value::undefined();
        });
  }

  if (methodName == "registerEventHandler") {
    LOG(INFO) << "[UIManagerBinding::get] Branch: registerEventHandler (NO DirectNodeManager support)";
    auto paramCount = 1;
    return jsi::Function::createFromHostFunction(
        runtime,
        name,
        paramCount,
        [this, methodName, paramCount](
            jsi::Runtime& runtime,
            const jsi::Value& /*thisValue*/,
            const jsi::Value* arguments,
            size_t count) -> jsi::Value {
          validateArgumentCount(runtime, methodName, paramCount, count);

          auto eventHandler =
              arguments[0].getObject(runtime).getFunction(runtime);
          eventHandler_ =
              std::make_unique<jsi::Function>(std::move(eventHandler));
          return jsi::Value::undefined();
        });
  }

  if (methodName == "getRelativeLayoutMetrics") {
    LOG(INFO) << "[UIManagerBinding::get] Branch: getRelativeLayoutMetrics (NO DirectNodeManager support)";
    auto paramCount = 2;
    return jsi::Function::createFromHostFunction(
        runtime,
        name,
        paramCount,
        [uiManager, methodName, paramCount](
            jsi::Runtime& runtime,
            const jsi::Value& /*thisValue*/,
            const jsi::Value* arguments,
            size_t count) -> jsi::Value {
          validateArgumentCount(runtime, methodName, paramCount, count);

          auto layoutMetrics = uiManager->getRelativeLayoutMetrics(
              *shadowNodeFromValue(runtime, arguments[0]),
              shadowNodeFromValue(runtime, arguments[1]).get(),
              {/* .includeTransform = */ false});
          auto frame = layoutMetrics.frame;
          auto result = jsi::Object(runtime);
          result.setProperty(runtime, "left", frame.origin.x);
          result.setProperty(runtime, "top", frame.origin.y);
          result.setProperty(runtime, "width", frame.size.width);
          result.setProperty(runtime, "height", frame.size.height);
          return result;
        });
  }

  if (methodName == "dispatchCommand") {
    LOG(INFO) << "[UIManagerBinding::get] Branch: dispatchCommand (NO DirectNodeManager support)";
    auto paramCount = 3;
    return jsi::Function::createFromHostFunction(
        runtime,
        name,
        paramCount,
        [uiManager, methodName, paramCount](
            jsi::Runtime& runtime,
            const jsi::Value& /*thisValue*/,
            const jsi::Value* arguments,
            size_t count) -> jsi::Value {
          validateArgumentCount(runtime, methodName, paramCount, count);

          auto shadowNode = shadowNodeFromValue(runtime, arguments[0]);
          if (shadowNode) {
            uiManager->dispatchCommand(
                shadowNode,
                stringFromValue(runtime, arguments[1]),
                commandArgsFromValue(runtime, arguments[2]));
          }
          return jsi::Value::undefined();
        });
  }

  if (methodName == "setNativeProps") {
    auto paramCount = 2;
    // RNOH patch: capture this for DirectNodeManager access
    auto weakDirectNodeManager = m_directNodeManager;
    return jsi::Function::createFromHostFunction(
        runtime,
        name,
        paramCount,
        [uiManager, methodName, paramCount, weakDirectNodeManager](
            jsi::Runtime& runtime,
            const jsi::Value&,
            const jsi::Value* arguments,
            size_t count) -> jsi::Value {
          validateArgumentCount(runtime, methodName, paramCount, count);

          // RNOH patch: DirectBinding mode — bypass shadowTree.commit
          auto directNodeManager = weakDirectNodeManager.lock();
          if (directNodeManager && directNodeManager->isEnabled()) {
            auto shadowNode = shadowNodeFromValue(runtime, arguments[0]);
            if (shadowNode) {
              // 使用 cloneNode 合并 Props（与 cloneNodeWithNewProps 相同模式）
              // 这会将新的 RawProps 合并到已有 Props 上，生成完整的 Props 对象
              auto clonedNode = uiManager->cloneNode(
                  *shadowNode,
                  nullptr,
                  RawProps(runtime, arguments[1]));

              // 推入更新队列，由主线程应用到原生节点
              directNodeManager->pushUpdateProps(
                  clonedNode->getTag(), clonedNode->getProps());

              // 立即调度 flush，确保动画帧及时更新
              directNodeManager->scheduleFlush(clonedNode->getSurfaceId());
            }
            return jsi::Value::undefined();
          }

          // 原有逻辑：走 shadowTree.commit 流程
          uiManager->setNativeProps_DEPRECATED(
              shadowNodeFromValue(runtime, arguments[0]),
              RawProps(runtime, arguments[1]));

          return jsi::Value::undefined();
        });
  }

  // Legacy API
  if (methodName == "measureLayout") {
    LOG(INFO) << "[UIManagerBinding::get] Branch: measureLayout (NO DirectNodeManager support)";
    auto paramCount = 4;
    return jsi::Function::createFromHostFunction(
        runtime,
        name,
        paramCount,
        [uiManager, methodName, paramCount](
            jsi::Runtime& runtime,
            const jsi::Value& /*thisValue*/,
            const jsi::Value* arguments,
            size_t count) {
          validateArgumentCount(runtime, methodName, paramCount, count);

          auto shadowNode = shadowNodeFromValue(runtime, arguments[0]);
          auto relativeToShadowNode =
              shadowNodeFromValue(runtime, arguments[1]);
          auto onFailFunction =
              arguments[2].getObject(runtime).getFunction(runtime);
          auto onSuccessFunction =
              arguments[3].getObject(runtime).getFunction(runtime);

          auto currentRevision =
              uiManager->getShadowTreeRevisionProvider()->getCurrentRevision(
                  shadowNode->getSurfaceId());
          if (currentRevision == nullptr) {
            onFailFunction.call(runtime);
            return jsi::Value::undefined();
          }

          auto maybeRect = dom::measureLayout(
              currentRevision, *shadowNode, *relativeToShadowNode);

          if (!maybeRect) {
            onFailFunction.call(runtime);
            return jsi::Value::undefined();
          }

          auto rect = maybeRect.value();

          onSuccessFunction.call(
              runtime,
              {jsi::Value{runtime, rect.x},
               jsi::Value{runtime, rect.y},
               jsi::Value{runtime, rect.width},
               jsi::Value{runtime, rect.height}});
          return jsi::Value::undefined();
        });
  }

  if (methodName == "measure") {
    LOG(INFO) << "[UIManagerBinding::get] Branch: measure (NO DirectNodeManager support)";
    auto paramCount = 2;
    return jsi::Function::createFromHostFunction(
        runtime,
        name,
        paramCount,
        [uiManager, methodName, paramCount](
            jsi::Runtime& runtime,
            const jsi::Value& /*thisValue*/,
            const jsi::Value* arguments,
            size_t count) {
          validateArgumentCount(runtime, methodName, paramCount, count);

          auto shadowNode = shadowNodeFromValue(runtime, arguments[0]);
          auto callbackFunction =
              arguments[1].getObject(runtime).getFunction(runtime);

          auto currentRevision =
              uiManager->getShadowTreeRevisionProvider()->getCurrentRevision(
                  shadowNode->getSurfaceId());
          if (currentRevision == nullptr) {
            callbackFunction.call(runtime, {0, 0, 0, 0, 0, 0});
            return jsi::Value::undefined();
          }

          auto measureRect = dom::measure(currentRevision, *shadowNode);

          callbackFunction.call(
              runtime,
              {jsi::Value{runtime, measureRect.x},
               jsi::Value{runtime, measureRect.y},
               jsi::Value{runtime, measureRect.width},
               jsi::Value{runtime, measureRect.height},
               jsi::Value{runtime, measureRect.pageX},
               jsi::Value{runtime, measureRect.pageY}});
          return jsi::Value::undefined();
        });
  }

  if (methodName == "measureInWindow") {
    LOG(INFO) << "[UIManagerBinding::get] Branch: measureInWindow (NO DirectNodeManager support)";
    auto paramCount = 2;
    return jsi::Function::createFromHostFunction(
        runtime,
        name,
        paramCount,
        [uiManager, methodName, paramCount](
            jsi::Runtime& runtime,
            const jsi::Value& /*thisValue*/,
            const jsi::Value* arguments,
            size_t count) {
          validateArgumentCount(runtime, methodName, paramCount, count);

          auto shadowNode = shadowNodeFromValue(runtime, arguments[0]);
          auto callbackFunction =
              arguments[1].getObject(runtime).getFunction(runtime);

          auto currentRevision =
              uiManager->getShadowTreeRevisionProvider()->getCurrentRevision(
                  shadowNode->getSurfaceId());

          if (currentRevision == nullptr) {
            callbackFunction.call(runtime, {0, 0, 0, 0});
            return jsi::Value::undefined();
          }

          auto rect = dom::measureInWindow(currentRevision, *shadowNode);
          callbackFunction.call(
              runtime,
              {jsi::Value{runtime, rect.x},
               jsi::Value{runtime, rect.y},
               jsi::Value{runtime, rect.width},
               jsi::Value{runtime, rect.height}});
          return jsi::Value::undefined();
        });
  }

  if (methodName == "sendAccessibilityEvent") {
    LOG(INFO) << "[UIManagerBinding::get] Branch: sendAccessibilityEvent (NO DirectNodeManager support)";
    auto paramCount = 2;
    return jsi::Function::createFromHostFunction(
        runtime,
        name,
        paramCount,
        [uiManager, methodName, paramCount](
            jsi::Runtime& runtime,
            const jsi::Value& /*thisValue*/,
            const jsi::Value* arguments,
            size_t count) -> jsi::Value {
          validateArgumentCount(runtime, methodName, paramCount, count);

          uiManager->sendAccessibilityEvent(
              shadowNodeFromValue(runtime, arguments[0]),
              stringFromValue(runtime, arguments[1]));

          return jsi::Value::undefined();
        });
  }

  if (methodName == "configureNextLayoutAnimation") {
    LOG(INFO) << "[UIManagerBinding::get] Branch: configureNextLayoutAnimation (NO DirectNodeManager support)";
    auto paramCount = 3;
    return jsi::Function::createFromHostFunction(
        runtime,
        name,
        paramCount,
        [uiManager, methodName, paramCount](
            jsi::Runtime& runtime,
            const jsi::Value& /*thisValue*/,
            const jsi::Value* arguments,
            size_t count) -> jsi::Value {
          validateArgumentCount(runtime, methodName, paramCount, count);

          uiManager->configureNextLayoutAnimation(
              runtime,
              // TODO: pass in JSI value instead of folly::dynamic to RawValue
              RawValue(commandArgsFromValue(runtime, arguments[0])),
              arguments[1],
              arguments[2]);
          return jsi::Value::undefined();
        });
  }

  if (methodName == "unstable_getCurrentEventPriority") {
    LOG(INFO) << "[UIManagerBinding::get] Branch: unstable_getCurrentEventPriority (NO DirectNodeManager support)";
    return jsi::Function::createFromHostFunction(
        runtime,
        name,
        0,
        [this](
            jsi::Runtime& /*runtime*/,
            const jsi::Value& /*thisValue*/,
            const jsi::Value* /*arguments*/,
            size_t /*count*/) -> jsi::Value {
          return {serialize(currentEventPriority_)};
        });
  }

  if (methodName == "unstable_DefaultEventPriority") {
    LOG(INFO) << "[UIManagerBinding::get] Branch: unstable_DefaultEventPriority (NO DirectNodeManager support)";
    return {serialize(ReactEventPriority::Default)};
  }

  if (methodName == "unstable_DiscreteEventPriority") {
    LOG(INFO) << "[UIManagerBinding::get] Branch: unstable_DiscreteEventPriority (NO DirectNodeManager support)";
    return {serialize(ReactEventPriority::Discrete)};
  }

  if (methodName == "findShadowNodeByTag_DEPRECATED") {
    LOG(INFO) << "[UIManagerBinding::get] Branch: findShadowNodeByTag_DEPRECATED (NO DirectNodeManager support)";
    auto paramCount = 1;
    return jsi::Function::createFromHostFunction(
        runtime,
        name,
        paramCount,
        [uiManager, methodName, paramCount](
            jsi::Runtime& runtime,
            const jsi::Value&,
            const jsi::Value* arguments,
            size_t count) -> jsi::Value {
          validateArgumentCount(runtime, methodName, paramCount, count);

          auto shadowNode = uiManager->findShadowNodeByTag_DEPRECATED(
              tagFromValue(arguments[0]));

          if (!shadowNode) {
            return jsi::Value::null();
          }

          return valueFromShadowNode(runtime, shadowNode);
        });
  }

  if (methodName == "getBoundingClientRect") {
    LOG(INFO) << "[UIManagerBinding::get] Branch: getBoundingClientRect (NO DirectNodeManager support)";
    // This has been moved to `NativeDOM` but we need to keep it here because
    // there are still some callsites using this method in apps that don't have
    // the DOM APIs enabled yet.
    auto paramCount = 2;
    return jsi::Function::createFromHostFunction(
        runtime,
        name,
        paramCount,
        [uiManager, methodName, paramCount](
            jsi::Runtime& runtime,
            const jsi::Value& /*thisValue*/,
            const jsi::Value* arguments,
            size_t count) -> jsi::Value {
          validateArgumentCount(runtime, methodName, paramCount, count);

          auto shadowNode = shadowNodeFromValue(runtime, arguments[0]);
          bool includeTransform = arguments[1].getBool();

          auto currentRevision =
              uiManager->getShadowTreeRevisionProvider()->getCurrentRevision(
                  shadowNode->getSurfaceId());

          if (currentRevision == nullptr) {
            return jsi::Value::undefined();
          }

          auto domRect = dom::getBoundingClientRect(
              currentRevision, *shadowNode, includeTransform);

          return jsi::Array::createWithElements(
              runtime,
              jsi::Value{runtime, domRect.x},
              jsi::Value{runtime, domRect.y},
              jsi::Value{runtime, domRect.width},
              jsi::Value{runtime, domRect.height});
        });
  }

  if (methodName == "compareDocumentPosition") {
    LOG(INFO) << "[UIManagerBinding::get] Branch: compareDocumentPosition (NO DirectNodeManager support)";
    // This has been moved to `NativeDOM` but we need to keep it here because
    // there are still some callsites using this method in apps that don't have
    // the DOM APIs enabled yet.
    auto paramCount = 2;
    return jsi::Function::createFromHostFunction(
        runtime,
        name,
        paramCount,
        [uiManager, methodName, paramCount](
            jsi::Runtime& runtime,
            const jsi::Value& /*thisValue*/,
            const jsi::Value* arguments,
            size_t count) -> jsi::Value {
          validateArgumentCount(runtime, methodName, paramCount, count);

          auto shadowNode = shadowNodeFromValue(runtime, arguments[0]);
          auto otherShadowNode = shadowNodeFromValue(runtime, arguments[1]);

          auto currentRevision =
              uiManager->getShadowTreeRevisionProvider()->getCurrentRevision(
                  shadowNode->getSurfaceId());

          double documentPosition = 0;

          if (currentRevision != nullptr) {
            documentPosition = (double)dom::compareDocumentPosition(
                currentRevision, *shadowNode, *otherShadowNode);
          }

          return {documentPosition};
        });
  }

  return jsi::Value::undefined();
}

UIManager& UIManagerBinding::getUIManager() {
  return *uiManager_;
}

PointerEventsProcessor& UIManagerBinding::getPointerEventsProcessor() {
  return pointerEventsProcessor_;
}

// RNOH patch: DirectNodeManager support
void UIManagerBinding::setDirectNodeManager(
    std::shared_ptr<rnoh::DirectNodeManagerInterface> manager) {
  m_directNodeManager = manager;
}

} // namespace facebook::react

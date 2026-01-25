# React Native 布局同步架构分析

## 概述

本文档分析 React Native 原有架构中，当横竖屏切换或其他方式引起约束变化时，布局信息如何在各层级之间同步。

---

## 一、约束变化触发布局的原理

### 1.1 触发入口

当横竖屏切换时，ArkUI 侧检测到屏幕变化，调用 `ArkUISurface::updateConstraints()`：

```cpp
// ArkUISurface.cpp:175-196
void ArkUISurface::updateConstraints(
    float minWidth, float minHeight,
    float maxWidth, float maxHeight,
    float viewportOffsetX, float viewportOffsetY,
    float pixelRatio, bool isRTL) {

    auto layoutConstraints = m_surfaceHandler.getLayoutConstraints();
    layoutConstraints.maximumSize = {.width = maxWidth, .height = maxHeight};
    layoutConstraints.minimumSize = {.width = minWidth, .height = minHeight};

    auto layoutContext = m_surfaceHandler.getLayoutContext();
    layoutContext.viewportOffset = {viewportOffsetX, viewportOffsetY};
    layoutContext.pointScaleFactor = pixelRatio;

    m_surfaceHandler.constraintLayout(layoutConstraints, layoutContext);
}
```

### 1.2 SurfaceHandler 触发 ShadowTree commit

```cpp
// SurfaceHandler.cpp:231-266
void SurfaceHandler::constraintLayout(
    const LayoutConstraints& layoutConstraints,
    const LayoutContext& layoutContext) const noexcept {

    // 检查约束是否变化
    if (parameters_.layoutConstraints == layoutConstraints &&
        parameters_.layoutContext == layoutContext) {
        return;
    }

    parameters_.layoutConstraints = layoutConstraints;
    parameters_.layoutContext = layoutContext;

    // 触发 ShadowTree commit
    link_.shadowTree->commit(
        [&](const RootShadowNode& oldRootShadowNode) {
            return oldRootShadowNode.clone(
                propsParserContext, layoutConstraints, layoutContext);
        },
        {/* default commit options */});
}
```

### 1.3 RootShadowNode clone 标记布局脏

```cpp
// RootShadowNode.cpp:40-57
RootShadowNode::Unshared RootShadowNode::clone(
    const PropsParserContext& propsParserContext,
    const LayoutConstraints& layoutConstraints,
    const LayoutContext& layoutContext) const {

    auto props = std::make_shared<const RootProps>(
        propsParserContext, getConcreteProps(), layoutConstraints, layoutContext);

    auto newRootShadowNode = std::make_shared<RootShadowNode>(*this, ...);

    // 关键：如果约束变化，标记布局为脏
    if (layoutConstraints != getConcreteProps().layoutConstraints) {
        newRootShadowNode->dirtyLayout();
    }

    return newRootShadowNode;
}
```

---

## 二、完整数据流

```
┌─────────────────────────────────────────────────────────────────────────────┐
│                    横竖屏切换 / 约束变化                                       │
└────────────────────────────────────┬────────────────────────────────────────┘
                                     │
                                     ▼
┌─────────────────────────────────────────────────────────────────────────────┐
│  1. ArkUISurface::updateConstraints()                                       │
│     → SurfaceHandler::constraintLayout(newConstraints)                      │
└────────────────────────────────────┬────────────────────────────────────────┘
                                     │
                                     ▼
┌─────────────────────────────────────────────────────────────────────────────┐
│  2. ShadowTree::commit(transaction)                                         │
│     → RootShadowNode::clone(newConstraints)                                 │
│     → dirtyLayout()  // 标记布局脏                                           │
└────────────────────────────────────┬────────────────────────────────────────┘
                                     │
                                     ▼
┌─────────────────────────────────────────────────────────────────────────────┐
│  3. ShadowTree::tryCommit()                                                 │
│     → rootShadowNode->layoutIfNeeded(&affectedLayoutableNodes)              │
│                                                                             │
│     内部调用 YogaLayoutableShadowNode::layoutTree():                         │
│       → YGNodeCalculateLayout()  // Yoga 计算布局                            │
│       → setLayoutMetrics(layoutMetricsFromYogaNode)  // 更新 ShadowNode     │
│       → layout() 递归处理子节点                                               │
│         → childNode.setLayoutMetrics(newLayoutMetrics)  // 更新子节点        │
│         → affectedNodes.push_back(&childNode)  // 收集受影响节点             │
└────────────────────────────────────┬────────────────────────────────────────┘
                                     │
                                     ▼
┌─────────────────────────────────────────────────────────────────────────────┐
│  4. emitLayoutEvents(affectedLayoutableNodes)                               │
│     → 对每个受影响的节点，如果有 onLayout 回调：                               │
│       viewEventEmitter.onLayout(layoutMetrics)  // 发送到 JS                │
└────────────────────────────────────┬────────────────────────────────────────┘
                                     │
                                     ▼
┌─────────────────────────────────────────────────────────────────────────────┐
│  5. ShadowTree::mount()                                                     │
│     → mountingCoordinator->push(newRevision)                                │
│     → Differentiator 对比新旧 ShadowTree，生成 mutations                     │
│                                                                             │
│     ShadowView 构造时从 ShadowNode 提取 layoutMetrics:                       │
│       ShadowView(shadowNode):                                               │
│         layoutMetrics = layoutableShadowNode->getLayoutMetrics()            │
└────────────────────────────────────┬────────────────────────────────────────┘
                                     │
                                     ▼
┌─────────────────────────────────────────────────────────────────────────────┐
│  6. SchedulerDelegate::performTransaction()                                 │
│     → mountingManager->doMount(mutations)                                   │
│                                                                             │
│     对每个 mutation:                                                         │
│       MountingManagerCAPI::handleMutation():                                │
│         case UPDATE:                                                        │
│           updateComponentWithShadowView(componentInstance, shadowView):     │
│             componentInstance->setLayout(shadowView.layoutMetrics)          │
└─────────────────────────────────────────────────────────────────────────────┘
```

---

## 三、关键代码路径

### 3.1 Yoga 计算布局并更新 ShadowNode

```cpp
// YogaLayoutableShadowNode.cpp:652-662
YGNodeCalculateLayout(&yogaNode_, ownerWidth, ownerHeight, direction);

if (yogaNode_.getHasNewLayout()) {
    auto layoutMetrics = layoutMetricsFromYogaNode(yogaNode_);
    layoutMetrics.pointScaleFactor = layoutContext.pointScaleFactor;
    setLayoutMetrics(layoutMetrics);  // 更新根节点的 layoutMetrics
    yogaNode_.setHasNewLayout(false);
}

// YogaLayoutableShadowNode.cpp:682-726
void YogaLayoutableShadowNode::layout(LayoutContext layoutContext) {
    for (auto childYogaNode : yogaNode_.getChildren()) {
        auto& childNode = shadowNodeFromContext(childYogaNode);

        if (childYogaNode->getHasNewLayout()) {
            childYogaNode->setHasNewLayout(false);

            auto newLayoutMetrics = layoutMetricsFromYogaNode(*childYogaNode);
            newLayoutMetrics.pointScaleFactor = layoutContext.pointScaleFactor;

            // 收集受影响的节点（用于 onLayout 事件）
            if (layoutContext.affectedNodes != nullptr) {
                layoutContext.affectedNodes->push_back(&childNode);
            }

            childNode.setLayoutMetrics(newLayoutMetrics);  // 更新子节点

            if (newLayoutMetrics.displayType != DisplayType::None) {
                childNode.layout(layoutContext);  // 递归处理
            }
        }
    }
}
```

### 3.2 ShadowView 从 ShadowNode 提取 layoutMetrics

```cpp
// ShadowView.cpp:15-32
static LayoutMetrics layoutMetricsFromShadowNode(const ShadowNode& shadowNode) {
    auto layoutableShadowNode = dynamic_cast<const LayoutableShadowNode*>(&shadowNode);
    return layoutableShadowNode != nullptr
        ? layoutableShadowNode->getLayoutMetrics()  // 从 ShadowNode 获取
        : EmptyLayoutMetrics;
}

ShadowView::ShadowView(const ShadowNode& shadowNode)
    : componentName(shadowNode.getComponentName()),
      componentHandle(shadowNode.getComponentHandle()),
      surfaceId(shadowNode.getSurfaceId()),
      tag(shadowNode.getTag()),
      traits(shadowNode.getTraits()),
      props(shadowNode.getProps()),
      eventEmitter(shadowNode.getEventEmitter()),
      layoutMetrics(layoutMetricsFromShadowNode(shadowNode)),  // 构造时提取
      state(shadowNode.getState()) {}
```

### 3.3 MountingManager 将 layoutMetrics 应用到 ComponentInstance

```cpp
// MountingManagerCAPI.cpp:229-240
void MountingManagerCAPI::updateComponentWithShadowView(
    ComponentInstance::Shared const& componentInstance,
    facebook::react::ShadowView const& shadowView) {

    m_componentInstanceRegistry->updateTagById(
        shadowView.tag, shadowView.props->nativeId, componentInstance->getId());
    componentInstance->setShadowView(shadowView);
    componentInstance->setLayout(shadowView.layoutMetrics);  // 传递给原生组件
    componentInstance->setEventEmitter(shadowView.eventEmitter);
    componentInstance->setState(shadowView.state);
    componentInstance->setProps(shadowView.props);
}
```

### 3.4 ComponentInstance 保存 layoutMetrics

```cpp
// CppComponentInstance.h:207-224
void setLayout(facebook::react::LayoutMetrics layoutMetrics) override {
    if (layoutMetrics == m_layoutMetrics) {
        return;
    }
    this->onLayoutChanged(layoutMetrics);
    m_layoutMetrics = layoutMetrics;  // 保存布局信息
}

facebook::react::LayoutMetrics getLayoutMetrics() const override {
    return m_layoutMetrics;  // JS 调用 measure() 时返回这个值
}
```

---

## 四、布局信息的存储位置

| 层级 | 存储位置 | 更新时机 |
|------|----------|----------|
| **ShadowNode** (C++) | `LayoutableShadowNode::layoutMetrics_` | Yoga 计算后通过 `setLayoutMetrics()` 更新 |
| **ShadowView** (C++) | `ShadowView::layoutMetrics` | 从 ShadowNode 构造时提取 |
| **ComponentInstance** (C++) | `CppComponentInstance::m_layoutMetrics` | `handleMutation(UPDATE)` 时通过 `setLayout()` 更新 |
| **ArkUI Node** (原生) | 原生视图的实际尺寸 | 通过 `setSize()` / `setPosition()` 等 API 更新 |

---

## 五、通知 React 端的两套机制

### 5.1 机制1: 单个组件的 onLayout 回调（ShadowTree 层面）

```
ShadowTree::tryCommit()
    │
    └── emitLayoutEvents(affectedLayoutableNodes)
            │
            └── viewEventEmitter.onLayout(layoutMetrics)
                    │
                    └── dispatchEvent("layout", ...)  ← JSI 调用
                            │
                            ▼
                    JS 组件收到 onLayout 事件
```

**JSI 实现**:
```cpp
// BaseViewEventEmitter.cpp:82-112
void BaseViewEventEmitter::onLayout(const LayoutMetrics& layoutMetrics) const {
    // ...节流逻辑...

    dispatchEvent("layout", [layoutEventState](jsi::Runtime& runtime) {
        auto layout = jsi::Object(runtime);
        layout.setProperty(runtime, "x", frame.origin.x);
        layout.setProperty(runtime, "y", frame.origin.y);
        layout.setProperty(runtime, "width", frame.size.width);
        layout.setProperty(runtime, "height", frame.size.height);

        auto payload = jsi::Object(runtime);
        payload.setProperty(runtime, "layout", std::move(layout));
        return jsi::Value(std::move(payload));
    });
}
```

**JS 端接收**:
```jsx
<View onLayout={(e) => {
    const { x, y, width, height } = e.nativeEvent.layout;
    console.log('Layout changed:', width, height);
}} />
```

### 5.2 机制2: 全局 Dimensions 变化通知（TurboModule 层面）

这是**独立于 ShadowTree commit 流程**的！

```
ArkUI 检测到屏幕变化
    │
    ├── display.on('change', callback)  ← 方向变化
    │
    └── subscribeToLifecycleEvents("WINDOW_SIZE_CHANGE", ...)  ← 窗口尺寸变化
            │
            ▼
DeviceInfoTurboModule.updateDisplayMetrics()
    │
    ├── this.displayMetrics = this.ctx.getDisplayMetrics()
    │
    └── this.ctx.rnInstance.emitDeviceEvent("didUpdateDimensions", this.displayMetrics)
            │
            ▼
RNInstance.emitDeviceEvent()
    │
    └── this.callRNFunction('RCTDeviceEventEmitter', 'emit', [eventName, params])
            │
            ▼
JS 端：RCTDeviceEventEmitter.emit("didUpdateDimensions", {...})
```

**关键代码** (DeviceInfoTurboModule.ts):
```typescript
const updateDisplayMetrics = () => {
    this.displayMetrics = this.ctx.getDisplayMetrics();
    // 通过 emitDeviceEvent 通知 JS 端
    this.ctx.rnInstance.emitDeviceEvent("didUpdateDimensions", this.displayMetrics);
    this.ctx.rnInstance.postMessageToCpp("CONFIGURATION_UPDATE", this.displayMetrics);
}
```

**JSI 实现** (TurboModule.cpp):
```cpp
void TurboModule::emitDeviceEvent(
    const std::string& eventName,
    ArgFactory argFactory) {
    jsInvoker_->invokeAsync([eventName, argFactory](jsi::Runtime& rt) {
        // 通过全局对象 __rctDeviceEventEmitter 发送事件
        jsi::Value emitter = rt.global().getProperty(rt, "__rctDeviceEventEmitter");
        if (!emitter.isUndefined()) {
            jsi::Object emitterObject = emitter.asObject(rt);
            jsi::Function emitFunction = emitterObject.getPropertyAsFunction(rt, "emit");
            emitFunction.callWithThis(rt, emitterObject, args.data(), args.size());
        }
    });
}
```

### 5.3 两套机制的对比

| 机制 | 触发源 | 通知对象 | JSI API |
|------|--------|----------|---------|
| **onLayout** | `ShadowTree::tryCommit` → Yoga 布局 | 单个组件 | `EventEmitter::dispatchEvent("layout", ...)` |
| **didUpdateDimensions** | `DeviceInfoTurboModule` 监听系统事件 | 全局 | `emitDeviceEvent("didUpdateDimensions", ...)` |

---

## 六、didUpdateDimensions 的作用

### 6.1 它做什么？

`didUpdateDimensions` **不会** 直接触发：
- Fiber 树重建
- ShadowTree 更新
- 组件布局信息（layoutMetrics）更新
- Yoga 重新计算

它只是更新一个 JS 层面的全局变量：

```javascript
// Dimensions.js
let dimensions: DimensionsPayload;

static set(dims) {
    dimensions = {window, screen};  // 只是更新 JS 变量

    if (dimensionsInitialized) {
        eventEmitter.emit('change', dimensions);  // 通知订阅者
    }
}
```

### 6.2 useWindowDimensions 的工作方式

```javascript
// useWindowDimensions.js
export default function useWindowDimensions() {
    const [dimensions, setDimensions] = useState(() => Dimensions.get('window'));

    useEffect(() => {
        function handleChange({window}) {
            if (dimensions.width !== window.width || ...) {
                setDimensions(window);  // React setState，触发组件 re-render
            }
        }
        const subscription = Dimensions.addEventListener('change', handleChange);
        // ...
    }, [dimensions]);

    return dimensions;
}
```

---

## 七、为什么原有架构能保持同步？

**核心：Yoga 是布局计算的唯一来源（Single Source of Truth）**

```
约束变化
    │
    ▼
Yoga 重新计算所有节点的布局
    │
    ├── 更新 ShadowNode.layoutMetrics_ ✅
    │
    ├── 生成 mutations (包含新的 layoutMetrics)
    │       │
    │       └── 更新 ComponentInstance.m_layoutMetrics ✅
    │
    └── 更新 ArkUI 原生视图尺寸 ✅

所有层级的布局信息都来自同一个源（Yoga），
所以它们始终保持一致！
```

---

## 八、DirectBinding 模式的问题

在 DirectBinding 模式下，如果绕过 Yoga：

```
约束变化
    │
    ├── ArkUI 自己计算布局
    │       └── 更新原生视图尺寸 ✅
    │
    ├── ShadowNode.layoutMetrics_ ❌ 没更新
    │
    └── ComponentInstance.m_layoutMetrics ❌ 没更新

结果：JS 调用 measure() 时拿到的是旧值！
```

### 8.1 会出问题的场景

#### measure() / measureInWindow() API

```jsx
const ref = useRef();

function handlePress() {
    ref.current.measure((x, y, width, height) => {
        // 这里拿到的 width/height 可能是旧的！
        console.log('组件尺寸:', width, height);
    });
}

return <View ref={ref} style={{ width: '100%' }} />;
```

#### 依赖 onLayout 的逻辑

```jsx
const [size, setSize] = useState({ width: 0, height: 0 });

<View
    style={{ width: '100%' }}
    onLayout={(e) => setSize(e.nativeEvent.layout)}
>
    {/* 如果 DirectBinding 模式下 onLayout 不触发或值不对 */}
    {/* size 就是错误的 */}
    <Text>宽度: {size.width}</Text>
</View>
```

### 8.2 解决方案

#### 方案1: 布局变化后同步回 ShadowNode

当 ArkUI 布局完成后，将新的布局信息写回 ShadowNode：

```cpp
void DirectNodeManager::onArkUILayoutComplete(Tag tag, float width, float height, float x, float y) {
    auto shadowNode = findShadowNode(tag);

    LayoutMetrics newMetrics;
    newMetrics.frame = {x, y, width, height};
    shadowNode->setLayoutMetrics(newMetrics);

    if (shadowNode->hasOnLayoutHandler()) {
        emitLayoutEvent(tag, newMetrics);
    }
}
```

#### 方案2: 拦截 measure API，直接查询 ArkUI

```cpp
void DirectNodeManager::measure(Tag tag, MeasureCallback callback) {
    auto arkuiNode = findArkUINode(tag);
    auto rect = arkuiNode->getLayoutRect();
    callback(rect.x, rect.y, rect.width, rect.height);
}
```

#### 方案3: 保持 ShadowTree commit 流程，但跳过 mount

让 `constraintLayout` 继续触发 Yoga 布局计算，保持 ShadowNode 的 layoutMetrics 同步，但在 mount 阶段跳过实际的原生视图操作（因为 ArkUI 已经自己处理了）。

---

## 九、总结

1. **原有架构的设计原则**：Yoga 是布局计算的"单一真相源"，所有层级的布局信息都从 Yoga 同步而来

2. **布局同步的关键路径**：
   - `constraintLayout()` → `shadowTree->commit()` → Yoga 计算 → `setLayoutMetrics()` → mutations → `handleMutation()` → `componentInstance->setLayout()`

3. **通知 JS 端的两套机制**：
   - `onLayout` 事件：来自 ShadowTree commit 流程
   - `didUpdateDimensions` 事件：来自 DeviceInfoTurboModule，只更新 Dimensions API 的值

4. **DirectBinding 模式的挑战**：如何在绕过 Yoga 的情况下，保持各层布局信息的一致性

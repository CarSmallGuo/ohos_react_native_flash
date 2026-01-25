# DirectBinding 模式下横竖屏变化处理流程

## 一、原有流程中的 Clone 操作分析

### 1.1 Clone 操作在原有流程中的位置

```
┌──────────────────────────────────────────────────────────────────────────────┐
│                       React (JS) 渲染流程                                      │
└───────────────────────────────────┬──────────────────────────────────────────┘
                                    │
                                    ▼
┌──────────────────────────────────────────────────────────────────────────────┐
│  1. JSI 接口调用 (UIManagerBinding.cpp)                                       │
│                                                                              │
│     cloneNodeWithNewChildren(node, children)                                 │
│     cloneNodeWithNewProps(node, props)                                       │
│     cloneNodeWithNewChildrenAndProps(node, children, props)                  │
│         │                                                                    │
│         └──→ UIManager::cloneNode(shadowNode, children, rawProps)            │
└───────────────────────────────────┬──────────────────────────────────────────┘
                                    │
                                    ▼
┌──────────────────────────────────────────────────────────────────────────────┐
│  2. UIManager::cloneNode() (UIManager.cpp:275-352)                           │
│                                                                              │
│     → ComponentDescriptor::cloneProps(props, rawProps)  // 合并新旧 props    │
│     → ComponentDescriptor::cloneShadowNode(shadowNode, fragment)             │
│         │                                                                    │
│         └──→ 创建新的 ShadowNode（浅拷贝 + 更新 props/children/state）        │
└───────────────────────────────────┬──────────────────────────────────────────┘
                                    │
                                    ▼
┌──────────────────────────────────────────────────────────────────────────────┐
│  3. ShadowTree::commit() 中的 Clone                                          │
│                                                                              │
│     transaction(*oldRootShadowNode)  ← 传入的 lambda 通常会调用 clone        │
│         │                                                                    │
│         ├──→ RootShadowNode::clone(layoutConstraints, layoutContext)         │
│         │        • 更新根节点的约束和上下文                                    │
│         │        • 如果约束变化，调用 dirtyLayout()                           │
│         │                                                                    │
│         └──→ progressState(newRoot, oldRoot)                                 │
│                  • 递归遍历树，更新过时的 State                                │
│                  • 对改变的节点调用 clone()                                   │
└───────────────────────────────────┬──────────────────────────────────────────┘
                                    │
                                    ▼
┌──────────────────────────────────────────────────────────────────────────────┐
│  4. 布局计算和 Mount                                                          │
│                                                                              │
│     newRootShadowNode->layoutIfNeeded()  → Yoga 计算布局                      │
│     mount(newRevision)  → 生成 mutations                                     │
└──────────────────────────────────────────────────────────────────────────────┘
```

---

### 1.2 关键的 JSI 接口

| JSI 方法 | 用途 | 调用频率 |
|----------|------|----------|
| `cloneNodeWithNewChildren` | 更新子节点列表 | 每次子节点变化时 |
| `cloneNodeWithNewProps` | 更新属性 | 每次 props 变化时 |
| `cloneNodeWithNewChildrenAndProps` | 同时更新子节点和属性 | 较少 |
| `appendChild` | 添加子节点 | 新节点创建时 |

**重要**：这些 JSI 调用**不会直接触发 commit**，它们只是创建/更新 ShadowNode。真正的 commit 由 `completeRoot` 触发。

---

### 1.3 Clone 操作的核心实现

```cpp
// UIManager.cpp:275-352
std::shared_ptr<ShadowNode> UIManager::cloneNode(
    const ShadowNode& shadowNode,
    const ShadowNode::SharedListOfShared& children,
    RawProps rawProps) const {

    // 1. 合并 props（如果有新 props）
    auto props = ShadowNodeFragment::propsPlaceholder();
    if (!rawProps.isEmpty()) {
        props = componentDescriptor.cloneProps(
            propsParserContext, shadowNode.getProps(), std::move(rawProps));
    }

    // 2. 调用 ComponentDescriptor 克隆节点
    auto clonedShadowNode = componentDescriptor.cloneShadowNode(
        shadowNode,
        {
            .props = props,
            .children = children,
            .runtimeShadowNodeReference = false,
        });

    return clonedShadowNode;
}
```

---

### 1.4 横竖屏变化时的 Clone 流程

```cpp
// SurfaceHandler::constraintLayout() 调用
shadowTree->commit(
    [&](const RootShadowNode& oldRootShadowNode) {
        // 这里调用 RootShadowNode::clone
        return oldRootShadowNode.clone(
            propsParserContext, layoutConstraints, layoutContext);
    },
    {/* default commit options */});

// RootShadowNode::clone() 实现
RootShadowNode::Unshared RootShadowNode::clone(
    const PropsParserContext& propsParserContext,
    const LayoutConstraints& layoutConstraints,
    const LayoutContext& layoutContext) const {

    // 创建新的 RootProps（包含新的约束）
    auto props = std::make_shared<const RootProps>(
        propsParserContext, getConcreteProps(), layoutConstraints, layoutContext);

    // 克隆根节点
    auto newRootShadowNode = std::make_shared<RootShadowNode>(
        *this,
        ShadowNodeFragment{
            /* .props = */ props,
        });

    // 关键：如果约束变化，标记布局脏
    if (layoutConstraints != getConcreteProps().layoutConstraints) {
        newRootShadowNode->dirtyLayout();
    }

    return newRootShadowNode;
}
```

---

## 二、DirectBinding 模式下的处理方案

### 2.1 问题分析

在 DirectBinding 模式下，现有代码已经在 JSI 层拦截了 `cloneNodeWithNewProps` 等接口：

```cpp
// UIManagerBinding.cpp:432-448 (当前实现)
if (directNodeManager && directNodeManager->isEnabled()) {
    // 正常调用 cloneNode（保持 Props 一致性）
    auto clonedNode = uiManager->cloneNode(...);

    // 放入 UPDATE 队列（直接应用到 ArkUI）
    directNodeManager->pushUpdateProps(
        clonedNode->getTag(), clonedNode->getProps());

    return valueFromShadowNode(runtime, clonedNode, true);
}
```

**但是**，横竖屏变化时的问题是：

1. `SurfaceHandler::constraintLayout()` 仍然会调用 `shadowTree->commit()`
2. 这会触发 Yoga 布局计算
3. 导致 ShadowNode 的 layoutMetrics 被 Yoga 更新
4. 但 ArkUI 也会自己计算布局
5. **两者可能不一致**

---

### 2.2 DirectBinding 模式下的完整处理流程

```
┌─────────────────────────────────────────────────────────────────────────────┐
│                    横竖屏切换 / 约束变化                                       │
└────────────────────────────────────┬────────────────────────────────────────┘
                                     │
                                     ▼
┌─────────────────────────────────────────────────────────────────────────────┐
│  1. ArkUISurface::updateConstraints()                                       │
│                                                                             │
│     if (isDirectBindingEnabled()) {                                         │
│         // 方案A：完全跳过 ShadowTree commit                                 │
│         directNodeManager->onConstraintsChanged(constraints);               │
│         return;  // 不调用 constraintLayout()                               │
│     }                                                                       │
│                                                                             │
│     // 或者：                                                                │
│     // 方案B：执行 commit 但跳过 mount（保持 ShadowNode 同步）               │
│     surfaceHandler.constraintLayout(constraints, layoutContext);            │
└────────────────────────────────────┬────────────────────────────────────────┘
                                     │
                                     ▼
┌─────────────────────────────────────────────────────────────────────────────┐
│  2. ArkUI 自动布局                                                           │
│     → 根节点约束变化触发布局引擎                                              │
│     → 所有子节点重新布局                                                     │
└────────────────────────────────────┬────────────────────────────────────────┘
                                     │
                                     ▼
┌─────────────────────────────────────────────────────────────────────────────┐
│  3. 布局完成后反向同步                                                       │
│                                                                             │
│     对每个布局变化的节点:                                                     │
│     ┌─────────────────────────────────────────────────────────────────────┐ │
│     │  a. 更新 ComponentInstance.m_layoutMetrics                          │ │
│     │     componentInstance->setLayout(newLayoutMetrics)                  │ │
│     │                                                                     │ │
│     │  b. 触发 onLayout 事件（如果有回调）                                  │ │
│     │     eventEmitter->onLayout(newLayoutMetrics)                        │ │
│     └─────────────────────────────────────────────────────────────────────┘ │
└────────────────────────────────────┬────────────────────────────────────────┘
                                     │
                                     ▼
┌─────────────────────────────────────────────────────────────────────────────┐
│  4. JSI clone 操作处理（现有代码已实现）                                      │
│                                                                             │
│     cloneNodeWithNewProps() / cloneNodeWithNewChildren():                   │
│       → 仍然调用 UIManager::cloneNode() 更新 ShadowNode                     │
│       → 通过 directNodeManager->pushUpdateProps() 应用到 ArkUI             │
│       → 不触发 ShadowTree commit                                           │
└─────────────────────────────────────────────────────────────────────────────┘
```

---

### 2.3 两种方案对比

| 方案 | 描述 | 优点 | 缺点 |
|------|------|------|------|
| **方案A**: 完全跳过 commit | 横竖屏变化时不调用 `shadowTree->commit()` | 避免 Yoga 重复计算 | ShadowNode 的 layoutMetrics 不更新，需要单独处理 |
| **方案B**: 执行 commit 跳过 mount | 让 Yoga 计算布局更新 ShadowNode，但不 mount | ShadowNode 和 ComponentInstance 的 layoutMetrics 保持同步 | 仍有 Yoga 计算开销 |

---

### 2.4 推荐方案：方案A + 反向同步

```cpp
// ArkUISurface.cpp
void ArkUISurface::updateConstraints(...) {
    if (m_directNodeManager && m_directNodeManager->isEnabled()) {
        // DirectBinding 模式：通知 DirectNodeManager 约束变化
        m_directNodeManager->onConstraintsChanged(
            layoutConstraints, layoutContext);

        // 不调用 constraintLayout()，让 ArkUI 自己计算布局
        return;
    }

    // 原有模式
    m_surfaceHandler.constraintLayout(layoutConstraints, layoutContext);
}

// DirectNodeManager.cpp
void DirectNodeManager::onConstraintsChanged(
    const LayoutConstraints& layoutConstraints,
    const LayoutContext& layoutContext) {

    m_layoutConstraints = layoutConstraints;
    m_layoutContext = layoutContext;

    // 更新根节点约束（ArkUI 会自动触发重新布局）
    if (m_rootArkUINode) {
        m_rootArkUINode->setConstraints(
            layoutConstraints.minimumSize,
            layoutConstraints.maximumSize);
    }

    // 注册布局完成回调
    // ArkUI 布局完成后会调用 onLayoutComplete()
}

void DirectNodeManager::onNodeLayoutComplete(
    Tag tag, float x, float y, float width, float height) {

    // 1. 更新 ComponentInstance 的 layoutMetrics
    auto componentInstance = m_componentInstanceRegistry->findByTag(tag);
    if (componentInstance) {
        LayoutMetrics newMetrics;
        newMetrics.frame = {{x, y}, {width, height}};
        newMetrics.pointScaleFactor = m_layoutContext.pointScaleFactor;
        componentInstance->setLayout(newMetrics);
    }

    // 2. 触发 onLayout 事件（如果有回调）
    auto eventEmitter = componentInstance->getEventEmitter();
    if (eventEmitter) {
        auto viewEventEmitter =
            std::static_pointer_cast<ViewEventEmitter>(eventEmitter);
        if (viewEventEmitter) {
            viewEventEmitter->onLayout(newMetrics);
        }
    }
}
```

---

## 三、关键代码位置参考

### 3.1 ShadowTree commit 流程

**文件**: `ShadowTree.cpp`

```cpp
// 第 259-375 行: tryCommit()
CommitStatus ShadowTree::tryCommit(
    const ShadowTreeCommitTransaction& transaction,
    const CommitOptions& commitOptions) const {

    // 1. 执行 transaction lambda（内部调用 clone）
    auto newRootShadowNode = transaction(*oldRevision.rootShadowNode);

    // 2. 状态协调（递归 clone 更新过时状态）
    if (commitOptions.enableStateReconciliation) {
        auto updatedNewRootShadowNode =
            progressState(*newRootShadowNode, *oldRootShadowNode);
        // ...
    }

    // 3. Yoga 布局计算
    newRootShadowNode->layoutIfNeeded(&affectedLayoutableNodes);

    // 4. 发送 onLayout 事件
    emitLayoutEvents(affectedLayoutableNodes);

    // 5. Mount（生成 mutations）
    if (commitMode == CommitMode::Normal) {
        mount(std::move(newRevision), commitOptions.mountSynchronously);
    }
}
```

### 3.2 RootShadowNode clone

**文件**: `RootShadowNode.cpp`

```cpp
// 第 40-57 行
RootShadowNode::Unshared RootShadowNode::clone(
    const PropsParserContext& propsParserContext,
    const LayoutConstraints& layoutConstraints,
    const LayoutContext& layoutContext) const {

    auto props = std::make_shared<const RootProps>(
        propsParserContext, getConcreteProps(), layoutConstraints, layoutContext);

    auto newRootShadowNode = std::make_shared<RootShadowNode>(
        *this,
        ShadowNodeFragment{
            /* .props = */ props,
        });

    if (layoutConstraints != getConcreteProps().layoutConstraints) {
        newRootShadowNode->dirtyLayout();
    }

    return newRootShadowNode;
}
```

### 3.3 UIManager cloneNode

**文件**: `UIManager.cpp`

```cpp
// 第 275-352 行
std::shared_ptr<ShadowNode> UIManager::cloneNode(
    const ShadowNode& shadowNode,
    const ShadowNode::SharedListOfShared& children,
    RawProps rawProps) const {

    // 合并 props
    if (!rawProps.isEmpty()) {
        props = componentDescriptor.cloneProps(
            propsParserContext, shadowNode.getProps(), std::move(rawProps));
    }

    // 克隆节点
    auto clonedShadowNode = componentDescriptor.cloneShadowNode(
        shadowNode,
        {
            .props = props,
            .children = children,
            .runtimeShadowNodeReference = false,
        });

    return clonedShadowNode;
}
```

### 3.4 JSI 绑定层拦截

**文件**: `UIManagerBinding.cpp`

```cpp
// 第 416-458 行: cloneNodeWithNewProps
if (methodName == "cloneNodeWithNewProps") {
    // ...
    if (directNodeManager && directNodeManager->isEnabled()) {
        // 正常调用 cloneNode（不会触发 commit！）
        auto clonedNode = uiManager->cloneNode(...);

        // 放入 UPDATE 队列
        directNodeManager->pushUpdateProps(
            clonedNode->getTag(), clonedNode->getProps());

        return valueFromShadowNode(runtime, clonedNode, true);
    }
    // ...
}
```

---

## 四、需要确认的问题

| 问题 | 说明 | 状态 |
|------|------|------|
| ArkUI 是否提供布局完成回调？ | 需要确认 `onAreaChange` 或 `onSizeChange` 的触发时机 | 待确认 |
| 是否需要更新 ShadowNode 的 layoutMetrics？ | 如果 JS 端从不直接读取 ShadowNode，可以不更新 | 待确认 |
| 批量处理优化 | 横竖屏变化时会有大量节点布局变化，需要批量收集后统一触发 onLayout 事件 | 待实现 |
| measure() API 的处理 | 当前从 ComponentInstance 读取，已被方案覆盖 | 已解决 |

---

## 五、总结

### 5.1 原有架构中 Clone 的作用

1. **JSI 层 clone**：`cloneNodeWithNewProps` 等接口用于更新 ShadowNode 的 props/children
2. **commit 层 clone**：`RootShadowNode::clone` 用于处理约束变化，标记布局脏
3. **状态协调 clone**：`progressState` 递归更新过时的 State

### 5.2 DirectBinding 模式下的处理策略

1. **JSI 层**：已拦截，通过 `pushUpdateProps` 直接应用到 ArkUI
2. **约束变化**：跳过 `shadowTree->commit()`，让 ArkUI 自己计算布局
3. **布局同步**：ArkUI 布局完成后，反向更新 ComponentInstance 的 layoutMetrics
4. **事件通知**：手动触发 onLayout 事件

### 5.3 关键差异

| 原有架构 | DirectBinding 模式 |
|----------|-------------------|
| Yoga 计算布局 | ArkUI 计算布局 |
| ShadowNode → ComponentInstance → ArkUI | ArkUI → ComponentInstance（反向同步） |
| commit 触发 mount | 跳过 mount，直接操作 ArkUI |
| layoutMetrics 来自 Yoga | layoutMetrics 来自 ArkUI |

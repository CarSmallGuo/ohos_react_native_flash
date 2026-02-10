---
title: Direct Binding 架构全览
impact: CRITICAL
tags: architecture, directbinding, overview, concepts
---

# Direct Binding 架构全览

## Quick Reference

### 核心架构图

```
┌─────────────┐    ┌─────────┐    ┌─────────────┐    ┌───────────────────┐    ┌─────────────────┐
│   React     │───►│   JSI   │───►│  UIManager  │───►│ DirectNodeManager │───►│   ArkUI C-API   │
│ (JS Layer)  │    │         │    │             │    │                   │    │                 │
└─────────────┘    └─────────┘    └─────────────┘    └───────────────────┘    └─────────────────┘
                                                              │                        │
                                                              ▼                        ▼
                                                     ┌───────────────────┐    ┌─────────────────┐
                                                     │ ComponentInstance │    │  ArkUI Native   │
                                                     │    (C++ 层)       │    │   Layout Engine │
                                                     └───────────────────┘    └─────────────────┘
```

### 关键特点

| 特性 | 传统架构 | Direct Binding |
|------|----------|----------------|
| **布局引擎** | Yoga | ArkUI Native |
| **操作方式** | ShadowTree Diff → Mutations | JSI 直接拦截 |
| **数据流向** | ShadowNode → ComponentInstance | JSI → ComponentInstance（布局反向同步） |
| **延迟** | 高（3个阶段） | 低（直接绑定） |
| **性能** | Yoga 计算 + Diff 开销 | 仅 ArkUI 计算 |

## When to Use

- **必读**: 开始任何 Direct Binding 开发前
- **参考**: 理解代码流程和调用链
- **调试**: 定位问题发生在哪个层级

## Deep Dive

### 1. 架构层级

#### Layer 1: JavaScript / React
- React 组件渲染和状态更新
- 调用 `UIManager.createNode()`, `appendChild()` 等 JSI 方法

#### Layer 2: JSI Binding (`UIManagerBinding.cpp`)
- 拦截 JSI 方法调用
- **Direct Binding 关键点**: 检查 `directNodeManager->isEnabled()`
- 如果启用，调用 `directNodeManager->pushCreate()` 等方法入队

```cpp
// UIManagerBinding.cpp 拦截示例
if (methodName == "createNode") {
    if (directNodeManager && directNodeManager->isEnabled()) {
        // Direct Binding 路径：操作入队
        directNodeManager->pushCreate(tag, componentName, ...);
        return jsi::Value::undefined();
    }
    // 传统路径：调用 UIManager
    uiManager->createNode(...);
}
```

#### Layer 3: DirectNodeOpQueue
- 存储待执行的操作（CREATE, UPDATE_PROPS, APPEND_CHILD）
- 按 JS 调用顺序入队
- 等待主线程 `flushOperations()` 批量执行

#### Layer 4: DirectNodeManager
- 主线程执行队列中的操作
- 调用 ComponentInstanceFactory 创建组件
- 管理 ComponentInstance 生命周期
- 处理布局约束变化

#### Layer 5: ComponentInstance + ArkUINode
- ComponentInstance: C++ 组件包装对象
- ArkUINode: ArkUI C-API 封装
- 实际创建和操作 ArkUI 原生节点

#### Layer 6: ArkUI Native Engine
- 原生布局计算
- 渲染和事件处理
- 布局完成后通过回调反向同步到 ComponentInstance

### 2. 操作流程

#### 创建流程
```
1. JS: UIManager.createNode(tag, "View", ...)
2. JSI: 拦截 createNode，调用 pushCreate()
3. Queue: 入队 CREATE 操作
4. DirectNodeManager: flushOperations() 时执行
5. ComponentInstance: create() → ArkUINode
6. ArkUI: 创建原生节点
```

#### 插入流程
```
1. JS: UIManager.appendChild(parentTag, childTag)
2. JSI: 拦截 appendChild，调用 uiManager->appendChild() + pushAppendChild()
3. ShadowNode: 建立父子关系（维护树结构）
4. Queue: 入队 APPEND_CHILD 操作
5. DirectNodeManager: 执行插入
6. ComponentInstance: insertChild() → ArkUINode.insertChild()
7. ArkUI: 建立原生节点父子关系
```

#### 更新流程
```
1. JS: UIManager.updateProps(tag, newProps)
2. JSI: 拦截，调用 cloneNode() + pushUpdateProps()
3. DirectNodeManager: 执行更新
4. ComponentInstance: onPropsChanged() → 应用到 ArkUINode
5. ArkUI: 更新原生属性
```

### 3. 布局同步机制

**关键**: Direct Binding 模式下，布局由 ArkUI 计算，需要反向同步到 ComponentInstance。

```cpp
// 约束变化（如横竖屏切换）
ArkUISurface::updateConstraints() 
    → 跳过 ShadowTree::commit()
    → DirectNodeManager::onConstraintsChanged()
    → 更新根节点约束
    → ArkUI 自动重新布局
    → syncLayoutMetricsFromArkUI()  // 反向同步
```

### 4. 为什么需要同时维护两个树？

```cpp
// UIManagerBinding.cpp - appendChild 实现
uiManager->appendChild(parentNode, childNode);  // ✅ 维护 ShadowNode 树
directNodeManager->pushAppendChild(parentTag, childTag);  // ✅ 维护 ComponentInstance 树
```

**原因**:
1. **ShadowNode 树**: React Native 核心依赖，用于状态协调、Props 计算等
2. **ComponentInstance 树**: 实际渲染的组件树，直接对应 ArkUI 节点

**但是**: 必须禁用 MountingManager，避免重复操作！

### 5. 与 MountingManager 的关系

| 阶段 | 传统架构 | Direct Binding |
|------|----------|----------------|
| **操作捕获** | ShadowTree commit 后 Diff | JSI 层直接拦截 |
| **操作生成** | Differentiator 计算 mutations | JSI 方法直接转换为操作 |
| **操作执行** | MountingManager | DirectNodeManager |
| **布局计算** | Yoga | ArkUI |

**重要**: Direct Binding 模式下，MountingManager 必须被完全跳过：

```cpp
// MountingManagerCAPI.cpp
void MountingManagerCAPI::handleMutation(Mutation const& mutation) {
    // ⚠️ 必须添加检查
    if (m_directNodeManager && m_directNodeManager->isEnabled()) {
        return; // 跳过，由 DirectNodeManager 处理
    }
    // 原有逻辑...
}
```

## Common Pitfalls

### ❌ Pitfall 1: 忘记禁用 MountingManager
**症状**: 组件被创建两次，布局错乱
**解决**: 在 `MountingManagerCAPI::handleMutation()` 开头添加 Direct Binding 检查

### ❌ Pitfall 2: 布局信息未反向同步
**症状**: ComponentInstance 的 layoutMetrics 为空或过期
**解决**: 在 ArkUI 布局完成后调用 `syncLayoutMetricsFromArkUI()`

### ❌ Pitfall 3: 只调用 pushAppendChild，不调用 uiManager->appendChild
**症状**: ShadowNode 树不完整，Layout 计算失败
**解决**: 同时调用两者，维护两个树的一致性

### ❌ Pitfall 4: 直接读取 ShadowNode 的 layoutMetrics
**症状**: 获取到的是 Yoga 计算的布局（可能与 ArkUI 不一致）
**解决**: 从 ComponentInstance 读取 layoutMetrics（已反向同步的）

## Related Skills

- [arch-operation-flow.md](./arch-operation-flow.md) - 详细操作流程
- [arch-vs-mounting-manager.md](./arch-vs-mounting-manager.md) - 与传统架构对比
- [component-basic-template.md](./component-basic-template.md) - 组件开发模板
- [debug-duplicate-operations.md](./debug-duplicate-operations.md) - 重复操作问题

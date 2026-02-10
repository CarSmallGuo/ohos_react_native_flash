---
title: 布局约束和横竖屏处理
impact: HIGH
tags: layout, constraints, screen-rotation, arkui
---

# 布局约束和横竖屏处理

## Quick Reference

### 约束变化流程（Direct Binding 模式）

```
横竖屏切换 / 窗口尺寸变化
    ↓
ArkUISurface::updateConstraints()
    ↓
检查 DirectBinding 是否启用
    ↓ (是)
跳过 ShadowTree::commit()  ← 关键：不使用 Yoga
    ↓
DirectNodeManager::onConstraintsChanged()
    ↓
更新根节点约束 → ArkUI 原生布局引擎
    ↓
ArkUI 自动重新布局整个子树
    ↓
syncLayoutMetricsFromArkUI()  ← 反向同步布局信息
    ↓
更新 ComponentInstance::layoutMetrics
    ↓
触发 onLayout 事件（可选）
```

### 关键差异

| 操作 | 传统架构 | Direct Binding |
|------|----------|----------------|
| **约束变化触发** | ShadowTree::commit() | 跳过 commit |
| **布局计算** | Yoga 引擎 | ArkUI 引擎 |
| **数据流向** | ShadowNode → ComponentInstance | ArkUI → ComponentInstance（反向） |
| **layoutMetrics 来源** | Yoga | ArkUI |

## When to Use

- 处理横竖屏切换
- 处理窗口尺寸变化
- 调试布局错乱问题
- 实现自适应布局
- 处理 onLayout 事件

## Deep Dive

### 1. ArkUISurface::updateConstraints() 实现

```cpp
// ArkUISurface.cpp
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

  // ⚠️ Direct Binding 模式：跳过 ShadowTree commit
  if (m_directNodeManager && m_directNodeManager->isEnabled()) {
    LOG(INFO) << "[DirectBinding] ArkUISurface::updateConstraints - using Direct Binding mode"
              << " surfaceId=" << m_surfaceId
              << " size=" << maxWidth << "x" << maxHeight;

    // 通知 DirectNodeManager 约束变化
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

    // ⚠️ 手动通知 ArkTS 端更新 rootComponentSize
    // 因为跳过了 ShadowTree commit，RootViewComponentInstance::onLayoutChanged 不会被调用
    if (m_arkTSChannel) {
      folly::dynamic payload = folly::dynamic::object
          ("surfaceId", m_surfaceId)
          ("width", maxWidth)
          ("height", maxHeight);
      m_arkTSChannel->postMessage(
          "RNOH::ROOT_COMPONENT_DIMENSIONS_CHANGED", payload);
    }

    // ⚠️ 仍需设置 layoutDirection（SurfaceHandler::start() 会断言检查）
    auto layoutConstraints = m_surfaceHandler.getLayoutConstraints();
    layoutConstraints.layoutDirection = isRTL
        ? facebook::react::LayoutDirection::RightToLeft
        : facebook::react::LayoutDirection::LeftToRight;
    layoutConstraints.maximumSize = {.width = maxWidth, .height = maxHeight};
    layoutConstraints.minimumSize = {.width = minWidth, .height = minHeight};
    
    auto layoutContext = m_surfaceHandler.getLayoutContext();
    layoutContext.viewportOffset = {viewportOffsetX, viewportOffsetY};
    layoutContext.pointScaleFactor = pixelRatio;
    
    // 使用 constraintLayout 设置约束，在 Surface 未启动时不会触发 commit
    m_surfaceHandler.constraintLayout(layoutConstraints, layoutContext);

    return;  // ⚠️ 提前返回，不走原有流程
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
```

### 2. DirectNodeManager::onConstraintsChanged() 实现

```cpp
// DirectNodeManager.cpp
void DirectNodeManager::onConstraintsChanged(
    facebook::react::SurfaceId surfaceId,
    float minWidth,
    float minHeight,
    float maxWidth,
    float maxHeight,
    float viewportOffsetX,
    float viewportOffsetY,
    float pixelRatio,
    bool isRTL) {
  
  LOG(INFO) << "[DirectBinding] onConstraintsChanged:"
            << " surfaceId=" << surfaceId
            << " size=" << maxWidth << "x" << maxHeight
            << " pixelRatio=" << pixelRatio
            << " isRTL=" << (isRTL ? "true" : "false");

  // 保存约束信息
  LayoutConstraintsInfo& constraints = m_layoutConstraints[surfaceId];

  // 检查约束是否真正变化
  bool constraintsChanged =
      constraints.maxWidth != maxWidth ||
      constraints.maxHeight != maxHeight ||
      constraints.pixelRatio != pixelRatio ||
      constraints.isRTL != isRTL;

  if (!constraintsChanged) {
    LOG(INFO) << "[DirectBinding] Constraints unchanged, skipping";
    return;
  }

  // 更新保存的约束
  constraints.minWidth = minWidth;
  constraints.minHeight = minHeight;
  constraints.maxWidth = maxWidth;
  constraints.maxHeight = maxHeight;
  constraints.viewportOffsetX = viewportOffsetX;
  constraints.viewportOffsetY = viewportOffsetY;
  constraints.pixelRatio = pixelRatio;
  constraints.isRTL = isRTL;

  // 1. 更新根节点约束 - ArkUI 会自动触发子树重新布局
  updateRootNodeConstraints(surfaceId, maxWidth, maxHeight);

  // 2. 在下一帧同步布局信息到 ComponentInstance
  // 使用 TaskExecutor 延迟执行，确保 ArkUI 布局完成后再同步
  auto weakSelf = weak_from_this();
  m_taskExecutor->runTask(TaskThread::MAIN, [weakSelf, surfaceId, pixelRatio]() {
    auto self = weakSelf.lock();
    if (self == nullptr) {
      return;
    }
    self->syncLayoutMetricsFromArkUI(surfaceId, pixelRatio);
  });
}
```

### 3. 更新根节点约束

```cpp
void DirectNodeManager::updateRootNodeConstraints(
    facebook::react::SurfaceId surfaceId,
    float maxWidth,
    float maxHeight) {
  
  auto rootInstance = m_registry->findByTag(surfaceId);
  if (rootInstance == nullptr) {
    LOG(WARNING) << "[DirectBinding] Root instance not found: " << surfaceId;
    return;
  }

  try {
    // 获取根节点的 ArkUINode
    auto& rootArkUINode = rootInstance->getLocalRootArkUINode();
    
    // 设置尺寸约束
    rootArkUINode.setWidth(maxWidth);
    rootArkUINode.setHeight(maxHeight);
    
    // ⚠️ 调用 markDirty 触发 ArkUI 重新布局
    rootArkUINode.markDirty();
    
    // 更新 ComponentInstance 的 layoutMetrics（根节点）
    facebook::react::LayoutMetrics rootMetrics;
    rootMetrics.frame.size.width = maxWidth;
    rootMetrics.frame.size.height = maxHeight;
    rootMetrics.pointScaleFactor = getPointScaleFactor();
    rootInstance->setLayout(rootMetrics);

    LOG(INFO) << "[DirectBinding] Root node constraints updated, markDirty called";
  } catch (const std::exception& e) {
    LOG(ERROR) << "[DirectBinding] updateRootNodeConstraints exception: " << e.what();
  }
}
```

### 4. 反向同步布局信息

```cpp
void DirectNodeManager::syncLayoutMetricsFromArkUI(
    facebook::react::SurfaceId surfaceId,
    float pixelRatio) {
  
  LOG(INFO) << "[DirectBinding] syncLayoutMetricsFromArkUI:"
            << " surfaceId=" << surfaceId
            << " pixelRatio=" << pixelRatio;

  // 获取根节点
  auto rootInstance = m_registry->findByTag(surfaceId);
  if (rootInstance == nullptr) {
    LOG(WARNING) << "[DirectBinding] Root instance not found";
    return;
  }

  // 递归同步所有子节点的布局信息
  syncSingleNodeLayout(rootInstance, pixelRatio);
  
  // 递归处理子节点
  for (auto& child : rootInstance->getChildren()) {
    syncNodeTreeLayout(child, pixelRatio);
  }
}

void DirectNodeManager::syncNodeTreeLayout(
    ComponentInstance::Shared componentInstance,
    float pixelRatio) {
  
  syncSingleNodeLayout(componentInstance, pixelRatio);
  
  // 递归处理子节点
  for (auto& child : componentInstance->getChildren()) {
    syncNodeTreeLayout(child, pixelRatio);
  }
}

void DirectNodeManager::syncSingleNodeLayout(
    ComponentInstance::Shared componentInstance,
    float pixelRatio) {
  
  try {
    auto& arkNode = componentInstance->getLocalRootArkUINode();
    
    // 从 ArkUI 节点读取布局信息
    auto position = arkNode.getLayoutPosition();
    auto size = arkNode.getSize();
    
    // 构造 LayoutMetrics
    facebook::react::LayoutMetrics newMetrics;
    newMetrics.frame.origin.x = position.x;
    newMetrics.frame.origin.y = position.y;
    newMetrics.frame.size.width = size.width;
    newMetrics.frame.size.height = size.height;
    newMetrics.pointScaleFactor = pixelRatio;
    
    // 更新 ComponentInstance 的 layoutMetrics
    componentInstance->setLayout(newMetrics);
    
    LOG(INFO) << "[DirectBinding] Layout synced:"
              << " tag=" << componentInstance->getTag()
              << " position=(" << position.x << "," << position.y << ")"
              << " size=(" << size.width << "x" << size.height << ")";
    
    // TODO: 触发 onLayout 事件（如果有监听器）
    // 需要获取 EventEmitter 并调用 onLayout()
    
  } catch (const std::exception& e) {
    LOG(ERROR) << "[DirectBinding] syncSingleNodeLayout exception: " << e.what();
  }
}
```

## Code Example

### 完整示例：支持横竖屏的组件

```cpp
// MyResponsiveComponentInstance.h
class MyResponsiveComponentInstance 
    : public CppComponentInstance<facebook::react::MyComponentShadowNode> {
 public:
  MyResponsiveComponentInstance(Context context);
  
  ArkUINode& getLocalRootArkUINode() override {
    return m_stackNode;
  }
  
  // 重写 setLayout 以响应布局变化
  void setLayout(facebook::react::LayoutMetrics layoutMetrics) override;
  
 private:
  StackNode m_stackNode;
  facebook::react::LayoutMetrics m_lastLayoutMetrics;
};
```

```cpp
// MyResponsiveComponentInstance.cpp
MyResponsiveComponentInstance::MyResponsiveComponentInstance(Context context)
    : CppComponentInstance(std::move(context)),
      m_stackNode(m_arkUINodeCtx) {
  m_stackNode.setStackNodeDelegate(this);
}

void MyResponsiveComponentInstance::setLayout(
    facebook::react::LayoutMetrics layoutMetrics) {
  CppComponentInstance::setLayout(layoutMetrics);
  
  // 检查布局是否变化
  bool layoutChanged = 
      m_lastLayoutMetrics.frame.size.width != layoutMetrics.frame.size.width ||
      m_lastLayoutMetrics.frame.size.height != layoutMetrics.frame.size.height;
  
  if (layoutChanged) {
    LOG(INFO) << "[MyComponent] Layout changed:"
              << " tag=" << getTag()
              << " old size=" << m_lastLayoutMetrics.frame.size.width
                  << "x" << m_lastLayoutMetrics.frame.size.height
              << " new size=" << layoutMetrics.frame.size.width
                  << "x" << layoutMetrics.frame.size.height;
    
    // 根据新尺寸调整组件
    adjustForNewSize(layoutMetrics.frame.size);
  }
  
  m_lastLayoutMetrics = layoutMetrics;
}

void MyResponsiveComponentInstance::adjustForNewSize(
    facebook::react::Size size) {
  // 根据新尺寸调整组件行为
  // 例如：横屏时显示两列，竖屏时显示一列
  bool isLandscape = size.width > size.height;
  
  if (isLandscape) {
    // 横屏布局
    m_stackNode.setFlexDirection(ARKUI_FLEX_DIRECTION_ROW);
  } else {
    // 竖屏布局
    m_stackNode.setFlexDirection(ARKUI_FLEX_DIRECTION_COLUMN);
  }
}
```

## Common Pitfalls

### ❌ Pitfall 1: 在 Direct Binding 模式下不跳过 commit

```cpp
// ❌ 错误：仍然调用 constraintLayout，触发 Yoga 计算
void ArkUISurface::updateConstraints(...) {
  if (m_directNodeManager && m_directNodeManager->isEnabled()) {
    m_directNodeManager->onConstraintsChanged(...);
    // ❌ 下面这行会触发 commit
  }
  m_surfaceHandler.constraintLayout(...);  // 仍然执行
}

// ✅ 正确：Direct Binding 模式下提前返回
void ArkUISurface::updateConstraints(...) {
  if (m_directNodeManager && m_directNodeManager->isEnabled()) {
    m_directNodeManager->onConstraintsChanged(...);
    return;  // 提前返回
  }
  m_surfaceHandler.constraintLayout(...);
}
```

### ❌ Pitfall 2: 忘记反向同步布局

```cpp
// ❌ 错误：更新了约束但没有同步布局
void DirectNodeManager::onConstraintsChanged(...) {
  updateRootNodeConstraints(...);
  // ❌ 忘记调用 syncLayoutMetricsFromArkUI
}

// ✅ 正确：在下一帧同步布局
void DirectNodeManager::onConstraintsChanged(...) {
  updateRootNodeConstraints(...);
  m_taskExecutor->runTask(TaskThread::MAIN, [weakSelf, surfaceId, pixelRatio]() {
    auto self = weakSelf.lock();
    if (self) {
      self->syncLayoutMetricsFromArkUI(surfaceId, pixelRatio);
    }
  });
}
```

### ❌ Pitfall 3: 没有调用 markDirty

```cpp
// ❌ 错误：只设置尺寸，不触发重新布局
void updateRootNodeConstraints(...) {
  rootArkUINode.setWidth(maxWidth);
  rootArkUINode.setHeight(maxHeight);
  // ❌ ArkUI 不知道需要重新布局
}

// ✅ 正确：调用 markDirty 触发重新布局
void updateRootNodeConstraints(...) {
  rootArkUINode.setWidth(maxWidth);
  rootArkUINode.setHeight(maxHeight);
  rootArkUINode.markDirty();  // ✅ 触发重新布局
}
```

### ❌ Pitfall 4: 立即同步布局（而不是延迟）

```cpp
// ❌ 错误：立即同步，ArkUI 可能还没完成布局
void onConstraintsChanged(...) {
  updateRootNodeConstraints(...);
  syncLayoutMetricsFromArkUI(...);  // ❌ 太早了
}

// ✅ 正确：延迟到下一帧执行
void onConstraintsChanged(...) {
  updateRootNodeConstraints(...);
  m_taskExecutor->runTask(TaskThread::MAIN, [...]() {
    self->syncLayoutMetricsFromArkUI(...);  // ✅ 延迟执行
  });
}
```

## Related Skills

- [arch-overview.md](./arch-overview.md) - 架构理解
- [layout-flex-properties.md](./layout-flex-properties.md) - Flex 属性应用
- [debug-layout-issues.md](./debug-layout-issues.md) - 布局问题排查

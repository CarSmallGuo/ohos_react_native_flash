---
title: 调试日志添加和分析指南
impact: HIGH
tags: debug, logging, troubleshooting
---

# 调试日志添加和分析指南

## Quick Command

### 查看 Direct Binding 日志
```bash
# 过滤 DirectBinding 相关日志
hdc shell hilog | grep -i "DirectBinding"

# 查看操作执行日志
hdc shell hilog | grep "DirectNodeManager::handleOperation"

# 查看组件创建日志
hdc shell hilog | grep "ComponentInstance.*create"

# 查看布局同步日志
hdc shell hilog | grep "syncLayoutMetricsFromArkUI"

# 查看 MountingManager 日志（检查是否被误触发）
hdc shell hilog | grep "MountingManagerCAPI"

# 实时查看所有日志
hdc shell hilog -w
```

### 日志级别
```bash
# INFO: 一般信息
LOG(INFO) << "message";

# WARNING: 警告（不致命但需要注意）
LOG(WARNING) << "message";

# ERROR: 错误（功能异常但不崩溃）
LOG(ERROR) << "message";

# DEBUG: 调试信息（仅开发时启用）
DLOG(INFO) << "message";  // Release 版本会被移除
```

## When to Use

- 调试 Direct Binding 功能问题
- 追踪操作执行流程
- 诊断组件创建、插入、更新问题
- 验证布局同步是否正确
- 检查是否有重复操作

## Step-by-Step

### 1. 在关键位置添加日志

#### JSI 拦截层日志
```cpp
// UIManagerBinding.cpp
if (methodName == "createNode") {
    if (directNodeManager && directNodeManager->isEnabled()) {
        LOG(INFO) << "[DirectBinding JSI] createNode intercepted:"
                  << " tag=" << tag
                  << " component=" << componentName;
        directNodeManager->pushCreate(tag, ...);
        return jsi::Value::undefined();
    }
}
```

#### DirectNodeManager 操作执行日志
```cpp
// DirectNodeManager.cpp
void DirectNodeManager::handleOperation(const DirectNodeOp& op) {
    LOG(INFO) << "[DirectNodeManager] handleOperation:"
              << " type=" << getOpTypeName(op.type)
              << " tag=" << op.tag;
    
    switch (op.type) {
        case DirectNodeOpType::CREATE:
            LOG(INFO) << "[DirectNodeManager] CREATE component="
                      << op.componentName;
            // 执行创建...
            break;
        // ...
    }
}
```

#### ComponentInstance 生命周期日志
```cpp
// MyComponentInstance.cpp
MyComponentInstance::MyComponentInstance(Context context)
    : CppComponentInstance(std::move(context)),
      m_stackNode(m_arkUINodeCtx) {
  LOG(INFO) << "[MyComponent] Constructor called, tag=" << getTag();
}

void MyComponentInstance::onPropsChanged(SharedConcreteProps const& props) {
  CppComponentInstance::onPropsChanged(props);
  LOG(INFO) << "[MyComponent] onPropsChanged, tag=" << getTag()
            << " backgroundColor=" << (props->backgroundColor.has_value() ? "set" : "unset");
}

void MyComponentInstance::onChildInserted(
    ComponentInstance::Shared const& childComponentInstance,
    std::size_t index) {
  CppComponentInstance::onChildInserted(childComponentInstance, index);
  LOG(INFO) << "[MyComponent] onChildInserted:"
            << " parent=" << getTag()
            << " child=" << childComponentInstance->getTag()
            << " index=" << index;
  m_stackNode.insertChild(
      childComponentInstance->getLocalRootArkUINode(), index);
}
```

#### 布局同步日志
```cpp
// DirectNodeManager.cpp
void DirectNodeManager::syncLayoutMetricsFromArkUI(
    facebook::react::SurfaceId surfaceId,
    float pixelRatio) {
  LOG(INFO) << "[DirectBinding Layout] syncLayoutMetricsFromArkUI:"
            << " surfaceId=" << surfaceId
            << " pixelRatio=" << pixelRatio;
  
  // 递归同步...
}

void DirectNodeManager::syncSingleNodeLayout(
    ComponentInstance::Shared componentInstance,
    float pixelRatio) {
  auto& arkNode = componentInstance->getLocalRootArkUINode();
  auto position = arkNode.getLayoutPosition();
  auto size = arkNode.getSize();
  
  LOG(INFO) << "[DirectBinding Layout] syncSingleNodeLayout:"
            << " tag=" << componentInstance->getTag()
            << " position=(" << position.x << "," << position.y << ")"
            << " size=(" << size.width << "x" << size.height << ")";
}
```

### 2. 添加条件日志（避免刷屏）

```cpp
// 只在特定 tag 打印详细日志
static const facebook::react::Tag DEBUG_TAG = 12;

void MyComponentInstance::onPropsChanged(SharedConcreteProps const& props) {
  CppComponentInstance::onPropsChanged(props);
  
  if (getTag() == DEBUG_TAG) {
    LOG(INFO) << "[MyComponent DEBUG] Full props dump:";
    LOG(INFO) << "  backgroundColor: " << props->backgroundColor;
    LOG(INFO) << "  borderWidth: " << props->borderWidth;
    // ... 更多详细信息
  }
}
```

```cpp
// 只在首次调用时打印
void DirectNodeManager::onConstraintsChanged(...) {
  static bool loggedOnce = false;
  if (!loggedOnce) {
    loggedOnce = true;
    LOG(INFO) << "[DirectBinding] onConstraintsChanged first call:"
              << " enabled=" << m_enabled;
  }
  
  // 其他逻辑...
}
```

### 3. 添加性能日志

```cpp
#include <cxxreact/SystraceSection.h>

void DirectNodeManager::flushOperations() {
  facebook::react::SystraceSection s(
      "DirectNodeManager::flushOperations",
      "opCount", m_opQueue->size());
  
  auto startTime = std::chrono::high_resolution_clock::now();
  
  // 执行操作...
  
  auto endTime = std::chrono::high_resolution_clock::now();
  auto duration = std::chrono::duration_cast<std::chrono::milliseconds>(
      endTime - startTime).count();
  
  LOG(INFO) << "[DirectBinding Perf] flushOperations took "
            << duration << "ms"
            << " for " << m_opQueue->size() << " operations";
}
```

## Common Patterns

### Pattern 1: 追踪操作流程

在关键位置添加统一格式的日志：

```cpp
// JSI 层
LOG(INFO) << "[DirectBinding JSI] createNode: tag=" << tag;

// Queue 层
LOG(INFO) << "[DirectBinding Queue] pushCreate: tag=" << tag;

// Manager 层
LOG(INFO) << "[DirectBinding Manager] handleCreate: tag=" << tag;

// Component 层
LOG(INFO) << "[DirectBinding Component] created: tag=" << getTag();
```

查看日志时可以追踪完整流程：
```
[DirectBinding JSI] createNode: tag=10
[DirectBinding Queue] pushCreate: tag=10
[DirectBinding Manager] handleCreate: tag=10
[DirectBinding Component] created: tag=10
```

### Pattern 2: 检查重复操作

添加计数器日志：

```cpp
static std::map<facebook::react::Tag, int> s_createCount;

void DirectNodeManager::handleCreate(const DirectNodeOp& op) {
  s_createCount[op.tag]++;
  
  if (s_createCount[op.tag] > 1) {
    LOG(ERROR) << "[DirectBinding] Duplicate CREATE detected!"
               << " tag=" << op.tag
               << " count=" << s_createCount[op.tag];
  }
  
  // 执行创建...
}
```

### Pattern 3: 验证状态一致性

```cpp
void DirectNodeManager::flushOperations() {
  // 记录操作前状态
  auto sizeBefore = m_registry->size();
  
  // 执行操作...
  
  // 验证操作后状态
  auto sizeAfter = m_registry->size();
  auto expectedDelta = countCreateOps() - countDeleteOps();
  
  if (sizeAfter - sizeBefore != expectedDelta) {
    LOG(ERROR) << "[DirectBinding] Registry size mismatch!"
               << " before=" << sizeBefore
               << " after=" << sizeAfter
               << " expected delta=" << expectedDelta;
  }
}
```

## Log Analysis Examples

### Example 1: 正常创建和插入流程

```log
[DirectBinding JSI] createNode: tag=10, component=View
[DirectBinding Queue] pushCreate: tag=10
[DirectBinding JSI] createNode: tag=12, component=ScrollView
[DirectBinding Queue] pushCreate: tag=12
[DirectBinding JSI] appendChild: parent=12, child=10
[DirectBinding Queue] pushAppendChild: parent=12, child=10
[DirectBinding Manager] flushOperations: 3 operations
[DirectBinding Manager] handleCreate: tag=10, component=View
[ViewComponentInstance] created: tag=10
[DirectBinding Manager] handleCreate: tag=12, component=ScrollView
[ScrollViewComponentInstance] created: tag=12
[DirectBinding Manager] handleAppendChild: parent=12, child=10
[ScrollViewComponentInstance] onChildInserted: parent=12, child=10, index=0
```

**分析**: 流程正常，操作按顺序执行。

### Example 2: 重复创建问题

```log
[DirectBinding Manager] handleCreate: tag=10, component=View
[ViewComponentInstance] created: tag=10
[MountingManagerCAPI] handleMutation: type=CREATE, tag=10
[ViewComponentInstance] created: tag=10  ❌ 重复！
[DirectBinding] Duplicate CREATE detected! tag=10, count=2
```

**分析**: MountingManager 没有被禁用，导致组件被创建两次。
**解决**: 在 `MountingManagerCAPI::handleMutation()` 中添加 Direct Binding 检查。

### Example 3: 布局同步缺失

```log
[DirectBinding] onConstraintsChanged: size=800x1200
[DirectBinding Manager] updateRootNodeConstraints: surfaceId=1
[ArkUI] Layout calculation triggered
// ❌ 缺少 syncLayoutMetricsFromArkUI 日志
```

**分析**: 约束变化后，没有同步布局信息到 ComponentInstance。
**解决**: 在 `onConstraintsChanged()` 后调用 `syncLayoutMetricsFromArkUI()`。

## Common Pitfalls

### ❌ Pitfall 1: 过多日志导致性能下降
```cpp
// ❌ 错误：在高频方法中无条件打印日志
void onFrame() {
  LOG(INFO) << "Frame rendered";  // 每帧都打印！
}

// ✅ 正确：使用 DLOG 或添加条件
void onFrame() {
  DLOG(INFO) << "Frame rendered";  // Release 版本自动移除
}
```

### ❌ Pitfall 2: 日志信息不足
```cpp
// ❌ 错误：信息不足，无法定位问题
LOG(ERROR) << "Operation failed";

// ✅ 正确：包含关键上下文信息
LOG(ERROR) << "Operation failed:"
           << " type=" << opType
           << " tag=" << tag
           << " component=" << componentName
           << " reason=" << errorMessage;
```

### ❌ Pitfall 3: 忘记检查指针有效性
```cpp
// ❌ 错误：可能导致崩溃
LOG(INFO) << "Child tag=" << childInstance->getTag();

// ✅ 正确：先检查指针
if (childInstance) {
  LOG(INFO) << "Child tag=" << childInstance->getTag();
} else {
  LOG(ERROR) << "Child instance is null!";
}
```

## Related Skills

- [debug-common-crashes.md](./debug-common-crashes.md) - 常见崩溃分析
- [debug-duplicate-operations.md](./debug-duplicate-operations.md) - 重复操作诊断
- [arch-overview.md](./arch-overview.md) - 架构理解

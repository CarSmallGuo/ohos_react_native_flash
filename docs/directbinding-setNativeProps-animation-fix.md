# DirectBinding 模式下 setNativeProps 动画失效问题分析与修复方案

## 1. 问题现象

在 DirectBinding 模式下，App.tsx 顶部的动画在执行时**没有任何视觉效果**。动画回调在持续触发（每帧约 16ms），但 UI 没有任何变化。

### 1.1 日志证据（log.txt）

log.txt 共 410 行，时间跨度 `20:41:01.348` → `20:41:08.026`（约 6.7 秒），内容高度单一：

```
02-10 20:41:01.348  RNOH_CPP  ShadowTree.cpp:264> [DirectNodeManager-Check] ShadowTree::tryCommit called! surfaceId=1
02-10 20:41:01.365  RNOH_CPP  ShadowTree.cpp:264> [DirectNodeManager-Check] ShadowTree::tryCommit called! surfaceId=1
02-10 20:41:01.382  RNOH_CPP  ShadowTree.cpp:264> [DirectNodeManager-Check] ShadowTree::tryCommit called! surfaceId=1
...（约 405 条重复日志，间隔 ~16ms，即 ~60fps）
02-10 20:41:08.026  RNOH_CPP  ShadowTree.cpp:264> [DirectNodeManager-Check] ShadowTree::tryCommit called! surfaceId=1
```

**关键异常**：以下 3 条诊断日志**从未出现**：
- `ShadowTree: Yoga layoutIfNeeded starting...`（ShadowTree.cpp:312）
- `ShadowTree: Yoga layout done`（ShadowTree.cpp:321）
- `mount called`（ShadowTree.cpp:385）

这意味着每次 `tryCommit` 都在 **L264（入口日志）之后、L312（Yoga 布局）之前**就提前退出了。

---

## 2. 根因分析

### 2.1 调用链追踪

动画每帧的完整调用链：

```
JS: Animated → setNativeProps(node, {opacity: 0.5, ...})
    ↓
JS → C++ (JSI): nativeFabricUIManager.setNativeProps(shadowNode, props)
    ↓
UIManagerBinding.cpp L750-770: setNativeProps 分支（❌ 无 DirectBinding 支持）
    ↓
UIManager::setNativeProps_DEPRECATED(shadowNode, rawProps)
    ↓
ShadowTree::commit(transaction_lambda)
    ↓
ShadowTree::tryCommit()
    ↓
transaction_lambda:
    oldRootShadowNode.cloneTree(family, ...) → 返回 nullptr（❗ShadowTree 为空）
    ↓
tryCommit L286-288: newRootShadowNode == nullptr → return CommitStatus::Cancelled
```

### 2.2 问题的三个关键环节

#### 环节 ①：DirectBinding 的 `completeRoot` 切断了 ShadowTree

**文件**: `UIManagerBinding.cpp` L604-673

```cpp
if (methodName == "completeRoot") {
    // ...
    if (directNodeManager && directNodeManager->isEnabled()) {
        LOG(INFO) << "[completeRoot] surfaceId=" << surfaceId;

        // ⚠️ 核心切断点：不调用 completeSurface()
        // 这样就不会触发 ShadowTree.commit() → Yoga 布局 → Diff
        auto rootChildren = shadowNodeListFromValue(runtime, arguments[1]);
        // ... 递归处理 children，通过 DirectNodeManager 入队
        directNodeManager->scheduleFlush(surfaceId);
        return jsi::Value::undefined();   // ← 直接返回，跳过 completeSurface
    }

    // 原有逻辑（非 DirectBinding 时执行）
    uiManager->completeSurface(surfaceId, shadowNodeList, {...});
}
```

**后果**：ShadowTree 的 `currentRevision_.rootShadowNode` 永远是**初始空根节点**（没有任何子节点）。

#### 环节 ②：`setNativeProps` 未适配 DirectBinding

**文件**: `UIManagerBinding.cpp` L750-770

```cpp
if (methodName == "setNativeProps") {
    LOG(INFO) << "[UIManagerBinding::get] Branch: setNativeProps (NO DirectNodeManager support)";
    //                                                            ^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^
    //                                                            明确标注：没有 DirectBinding 支持
    auto paramCount = 2;
    return jsi::Function::createFromHostFunction(
        runtime, name, paramCount,
        [uiManager, methodName, paramCount](
            jsi::Runtime& runtime, const jsi::Value&,
            const jsi::Value* arguments, size_t count) -> jsi::Value {
          validateArgumentCount(runtime, methodName, paramCount, count);
          // ⚠️ 直接调用原始路径，无 DirectBinding 分支
          uiManager->setNativeProps_DEPRECATED(
              shadowNodeFromValue(runtime, arguments[0]),
              RawProps(runtime, arguments[1]));
          return jsi::Value::undefined();
        });
}
```

**对比**：`cloneNodeWithNewProps`（L417-459）已经正确适配了 DirectBinding：

```cpp
if (methodName == "cloneNodeWithNewProps") {
    LOG(INFO) << "[UIManagerBinding::get] Branch: cloneNodeWithNewProps (has DirectNodeManager support)";
    //                                                                   ^^^^^^^^^^^^^^^^^^^^^^^^^^
    auto weakDirectNodeManager = m_directNodeManager;
    return jsi::Function::createFromHostFunction(
        runtime, name, paramCount,
        [uiManager, methodName, paramCount, weakDirectNodeManager](...) -> jsi::Value {
          // ✅ DirectBinding 分支
          auto directNodeManager = weakDirectNodeManager.lock();
          if (directNodeManager && directNodeManager->isEnabled()) {
              auto clonedNode = uiManager->cloneNode(
                  *shadowNodeFromValue(runtime, arguments[0]),
                  nullptr, RawProps(runtime, arguments[1]));
              directNodeManager->pushUpdateProps(
                  clonedNode->getTag(), clonedNode->getProps());
              return valueFromShadowNode(runtime, clonedNode, true);
          }
          // 原有逻辑...
        });
}
```

#### 环节 ③：`tryCommit` 中 transaction 返回 nullptr

**文件**: `UIManager.cpp` L598-645

```cpp
void UIManager::setNativeProps_DEPRECATED(
    const ShadowNode::Shared& shadowNode, RawProps rawProps) const {
  auto& family = shadowNode->getFamily();
  // ... 更新 nativeProps_DEPRECATED ...

  shadowTreeRegistry_.visit(
      family.getSurfaceId(), [&](const ShadowTree& shadowTree) {
        shadowTree.commit(
            [&](const RootShadowNode& oldRootShadowNode) {
              auto rootNode = oldRootShadowNode.cloneTree(
                  family, [&](const ShadowNode& oldShadowNode) {
                    // ... clone with new props ...
                  });
              // ⚠️ rootNode 为 nullptr
              // 因为 ShadowTree 为空，cloneTree 找不到目标 family 的节点
              return std::static_pointer_cast<RootShadowNode>(rootNode);
            },
            {/* default commit options */});
      });
}
```

**文件**: `ShadowTree.cpp` L259-288

```cpp
CommitStatus ShadowTree::tryCommit(...) const {
  LOG(INFO) << "[DirectNodeManager-Check] ShadowTree::tryCommit called! "
            << "surfaceId=" << surfaceId_;           // ← L264: 日志中出现

  // ... 读取 currentRevision_ ...
  auto newRootShadowNode = transaction(*oldRevision.rootShadowNode);
                                        // ↑ oldRootShadowNode 是空的
                                        //   cloneTree 返回 nullptr
                                        //   所以 newRootShadowNode == nullptr

  if (!newRootShadowNode) {
    return CommitStatus::Cancelled;      // ← 每帧都走到这里
  }

  // 以下代码从未执行：
  LOG(INFO) << "ShadowTree: Yoga layoutIfNeeded starting...";  // ← L312: 日志中从未出现
  // ...
}
```

### 2.3 因果链总结

```
DirectBinding completeRoot 跳过 completeSurface()
        ↓
ShadowTree 永远为空（无子节点）
        ↓
动画每帧调用 setNativeProps（未适配 DirectBinding）
        ↓
setNativeProps_DEPRECATED → ShadowTree::commit()
        ↓
cloneTree 在空 ShadowTree 中找不到目标节点 → 返回 nullptr
        ↓
tryCommit 返回 CommitStatus::Cancelled
        ↓
动画属性更新永远无法应用 → 无视觉动画效果
```

---

## 3. 修复方案

### 3.1 修改文件

**文件**: `UIManagerBinding.cpp`
**路径**: `packages/tester/harmony/react_native_openharmony/src/main/cpp/third-party/rn/ReactCommon/react/renderer/uimanager/UIManagerBinding.cpp`
**位置**: L750-770（`setNativeProps` 分支）

### 3.2 修改思路

参照 `cloneNodeWithNewProps`（L417-459）的已有 DirectBinding 适配模式，为 `setNativeProps` 添加 DirectBinding 分支：

1. **捕获 `m_directNodeManager`**：通过 `weakDirectNodeManager` 在 lambda 中访问
2. **检测 DirectBinding 模式**：`directNodeManager && directNodeManager->isEnabled()`
3. **通过 `cloneNode` 合并 Props**：确保 Props 正确累积（包含 `nativeProps_DEPRECATED` 合并逻辑）
4. **通过 `pushUpdateProps` 入队**：将更新后的 Props 推入 DirectNodeManager 操作队列
5. **调用 `scheduleFlush`**：触发主线程刷新

### 3.3 修改后的完整代码

```cpp
if (methodName == "setNativeProps") {
    LOG(INFO) << "[UIManagerBinding::get] Branch: setNativeProps (has DirectNodeManager support)";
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

          // RNOH patch: DirectNodeManager mode
          auto directNodeManager = weakDirectNodeManager.lock();
          if (directNodeManager && directNodeManager->isEnabled()) {
            auto shadowNode = shadowNodeFromValue(runtime, arguments[0]);

            // 1. 维护 nativeProps_DEPRECATED 的累积逻辑
            //    setNativeProps 的语义是：增量 patch，后续 cloneNode 时会合并
            auto& family = shadowNode->getFamily();
            auto rawProps = RawProps(runtime, arguments[1]);
            if (family.nativeProps_DEPRECATED) {
              family.nativeProps_DEPRECATED =
                  std::make_unique<folly::dynamic>(mergeDynamicProps(
                      *family.nativeProps_DEPRECATED,
                      (folly::dynamic)rawProps,
                      NullValueStrategy::Override));
            } else {
              family.nativeProps_DEPRECATED =
                  std::make_unique<folly::dynamic>((folly::dynamic)rawProps);
            }

            // 2. 克隆节点，将 rawProps 合并到当前 Props
            //    cloneNode 内部会处理 nativeProps_DEPRECATED 的合并
            auto clonedNode = uiManager->cloneNode(
                *shadowNode,
                nullptr,
                RawProps(runtime, arguments[1]));

            // 3. 将更新后的 Props 推入 DirectNodeManager 操作队列
            directNodeManager->pushUpdateProps(
                clonedNode->getTag(), clonedNode->getProps());

            // 4. 触发主线程刷新
            directNodeManager->scheduleFlush(
                shadowNode->getFamily().getSurfaceId());

            return jsi::Value::undefined();
          }

          // 原有逻辑（非 DirectBinding 时执行）
          uiManager->setNativeProps_DEPRECATED(
              shadowNodeFromValue(runtime, arguments[0]),
              RawProps(runtime, arguments[1]));

          return jsi::Value::undefined();
        });
}
```

### 3.4 修改前后对比

| 维度 | 修改前 | 修改后 |
|------|--------|--------|
| DirectBinding 检测 | 无 | 有 `directNodeManager->isEnabled()` 检查 |
| Props 更新路径 | `ShadowTree::commit` → `cloneTree`（空树失败） | `DirectNodeManager::pushUpdateProps` → 主线程刷新 |
| `nativeProps_DEPRECATED` 维护 | 仅在 `setNativeProps_DEPRECATED` 中维护 | DirectBinding 分支中独立维护 |
| lambda 捕获 | 仅 `[uiManager, methodName, paramCount]` | 增加 `weakDirectNodeManager` |
| 日志标注 | `(NO DirectNodeManager support)` | `(has DirectNodeManager support)` |

---

## 4. 关键设计考量

### 4.1 为什么需要维护 `nativeProps_DEPRECATED`？

`setNativeProps` 是**增量更新**：每次调用只传部分属性。RN 的设计是将所有增量累积到 `family.nativeProps_DEPRECATED` 中，后续 `cloneNode` 时会将累积的 native props 与 React props 合并（参见 `UIManager::cloneNode` L82-123）。

如果不维护这个累积逻辑，以下场景会出问题：
1. `setNativeProps({opacity: 0.5})` → props 中有 opacity
2. React 重渲染 → `cloneNodeWithNewProps({backgroundColor: 'red'})` → **opacity 丢失**

### 4.2 为什么需要 `scheduleFlush`？

与 `cloneNodeWithNewProps` 不同，`setNativeProps` 是独立的属性更新操作，不会在后续触发 `completeRoot`。因此必须主动调用 `scheduleFlush` 来确保更新能被送达主线程执行。

### 4.3 为什么不直接修改 `UIManager::setNativeProps_DEPRECATED`？

因为 `UIManager` 是 RN 上游代码，不感知 DirectBinding。所有 DirectBinding 的拦截都统一在 `UIManagerBinding::get` 层面完成，这是已有的架构约定（参照所有其他适配过的方法）。

### 4.4 `RawProps` 是否可以被多次消费？

不可以。`RawProps` 内部持有 `jsi::Value` 引用，只能在 JSI 调用上下文中使用一次。修复代码中对 `arguments[1]` 构造了两次 `RawProps`：
1. 第一次用于更新 `nativeProps_DEPRECATED`（转为 `folly::dynamic`）
2. 第二次传入 `cloneNode`（用于合并 Props）

这两次构造使用的是同一个 `arguments[1]`（`jsi::Value`），每次都会重新解析，是安全的。

---

## 5. 验证方法

### 5.1 日志验证

修复后，动画执行期间的日志应变为：

```
// 不再出现 ShadowTree::tryCommit（因为不走 ShadowTree 路径了）
[DirectNodeManager::updateProps] componentName=View, tag=XXX
[DirectNodeManager::updateProps] componentName=View, tag=XXX
...
```

### 5.2 视觉验证

动画应正常显示（如 opacity 渐变、位移变换等）。

### 5.3 回归验证

需要验证以下场景不受影响：
1. **非 DirectBinding 模式**：原有 `setNativeProps_DEPRECATED` 路径正常
2. **动画 + React 重渲染交叉**：`nativeProps_DEPRECATED` 累积逻辑正确
3. **多次 `setNativeProps` 调用**：Props 累积正确，不会丢失属性

---

## 6. 涉及文件清单

| 文件 | 角色 | 是否修改 |
|------|------|----------|
| `UIManagerBinding.cpp` | setNativeProps JSI 入口，添加 DirectBinding 分支 | **是（唯一修改文件）** |
| `UIManager.cpp` | `setNativeProps_DEPRECATED` 实现（非 DirectBinding 路径） | 否 |
| `ShadowTree.cpp` | `tryCommit` 执行与诊断日志 | 否 |
| `DirectNodeManager.h/cpp` | `pushUpdateProps` / `scheduleFlush` 实现 | 否 |
| `DirectNodeManagerInterface.h` | 接口定义（`pushUpdateProps` / `scheduleFlush`） | 否 |
| `DirectNodeOpQueue.cpp` | 操作入队实现 | 否 |

---

## 7. 架构一致性

修复后，已适配 DirectBinding 的 JSI 方法清单：

| JSI 方法 | DirectBinding 支持 | 备注 |
|----------|-------------------|------|
| `createNode` | ✅ | pushCreate |
| `cloneNodeWithNewChildren` | ✅ | - |
| `cloneNodeWithNewProps` | ✅ | pushUpdateProps |
| `cloneNodeWithNewChildrenAndProps` | ✅ | pushUpdateProps |
| `appendChild` | ✅ | pushAppendChild |
| `completeRoot` | ✅ | scheduleFlush |
| **`setNativeProps`** | **✅（修复后）** | **pushUpdateProps + scheduleFlush** |
| `dispatchCommand` | ❌ | 需后续评估 |
| `measure` | ❌ | 需后续评估 |
| `measureLayout` | ❌ | 需后续评估 |
| `registerEventHandler` | ❌ | 无需适配 |
| `createChildSet` | ❌ | 即将废弃 |
| `appendChildToSet` | ❌ | 即将废弃 |

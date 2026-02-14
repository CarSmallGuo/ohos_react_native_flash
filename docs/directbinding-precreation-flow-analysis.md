# DirectBinding 预创建流程深度分析

## 概述

DirectBinding 模式下的"预创建"（Pre-creation）是一套**异步节点创建优化机制**，核心思想是：**在 JS 线程推送 CREATE 操作时，利用主线程帧间空闲时间并行创建 ArkUI 节点，使 completeRoot 触发 flush 时只需处理少量剩余操作，从而大幅缩短首屏渲染时间（40-60%）。**

本文档分析两条预创建路径：
1. **DirectBinding 路径**：`UIManagerBinding → DirectNodeManager → 异步 UITicker 预创建`
2. **原架构路径**：`SchedulerDelegate → ComponentInstancePreallocationRequestQueue → ComponentInstanceProvider`

---

## 1. 原架构预创建流程（对照组）

### 1.1 触发入口

```
Scheduler（C++ RN 核心）
  → schedulerDidRequestPreliminaryViewAllocation(shadowNode)
    → SchedulerDelegate（RNOH 实现）
```

**源码位置**: [SchedulerDelegate::schedulerDidRequestPreliminaryViewAllocation](file:///Users/jackpan/Proj/Code/RN77DirectBinding/packages/tester/harmony/react_native_openharmony/src/main/cpp/RNOH/SchedulerDelegate.cpp#L76-L120)

原架构下，RN Fabric 的 `Scheduler` 在 ShadowTree commit 期间发现新节点时，会调用 `schedulerDidRequestPreliminaryViewAllocation` 请求预分配视图。

### 1.2 流程链路

```
JS 线程                                              主线程
─────────────────────────────────────────────────────────────────
Scheduler::commit()
  → schedulerDidRequestPreliminaryViewAllocation()
    → PreallocationRequestQueue::push({tag, handle, name})
      → onPushPreallocationRequest()          ─→  订阅 UITicker
                                                     │
                                              UITicker::onVSync()
                                                     │
                                              ComponentInstanceProvider::onUITick()
                                                     │
                                              processPreallocationRequest()
                                                     │
                                              ComponentInstanceFactory::create()
                                                     │
                                              存入 m_preallocatedComponentInstanceByTag
                                                     │
                                              ──── 等待 MountingManager 消费 ────
                                                     │
                                              getComponentInstance(tag)
                                                → 命中缓存：直接返回
                                                → 未命中：实时创建
```

### 1.3 核心类

| 类 | 文件 | 职责 |
|---|---|---|
| `ComponentInstancePreallocationRequestQueue` | [ComponentInstancePreallocationRequestQueue.h](file:///Users/jackpan/Proj/Code/RN77DirectBinding/packages/tester/harmony/react_native_openharmony/src/main/cpp/RNOH/ComponentInstancePreallocationRequestQueue.h) | 线程安全的请求队列 |
| `ComponentInstanceProvider` | [ComponentInstanceProvider.cpp](file:///Users/jackpan/Proj/Code/RN77DirectBinding/packages/tester/harmony/react_native_openharmony/src/main/cpp/RNOH/ComponentInstanceProvider.cpp) | 在 UITicker 回调中消费队列，创建并缓存 ComponentInstance |
| `ComponentInstanceFactory` | [ComponentInstanceFactory.h](file:///Users/jackpan/Proj/Code/RN77DirectBinding/packages/tester/harmony/react_native_openharmony/src/main/cpp/RNOH/ComponentInstanceFactory.h) | 工厂方法，遍历 delegates 创建实例 |

### 1.4 帧预算控制

```cpp
// ComponentInstanceProvider::shouldPausePreallocationToAvoidBlockingMainThread
constexpr int FPS = 120;
static constexpr auto FRAME_DURATION = std::chrono::nanoseconds(1000000000 / FPS);
// 当帧剩余时间 < 50% 时暂停
return timeLeftInFrame < (FRAME_DURATION / 2);
```

---

## 2. DirectBinding 预创建流程（重点分析）

### 2.1 整体架构

DirectBinding 模式**完全绕过 ShadowTree 的 commit/Yoga 布局/Diff 流程**，在 JSI 层直接捕获操作并入队，由 `DirectNodeManager` 在主线程异步消费。

```
JS 线程（JSI 拦截）                              主线程
─────────────────────────────────────────────────────────────────
UIManagerBinding::createNode()
  ↓ needsNativeNodeForDirectBinding?
  ├─ true → directNodeManager->pushCreate()  ──→  DirectNodeOpQueue（双缓冲）
  │           └── startAsyncProcessing()      ──→  订阅 UITicker
  └─ false → 跳过（非 concrete view）                │
                                              UITicker::onVSync()
UIManagerBinding::appendChild()                      │
  → directNodeManager->pushAppendChild()     DirectNodeManager::onUITick()
                                                     │
UIManagerBinding::completeRoot()              popFrontCreateBatch(50)
  → directNodeManager->scheduleFlush()               │
                                              createNodeLightweight()
         ┌─────────────────────────────────── ← 存入 m_pendingLayoutOps
         │
         │                                    ──── completeRoot 触发 flush ────
         │
         │                                    flushOperations()
         │                                      │
         │                                      ├── 1. stopAsyncProcessing()
         │                                      ├── 2. applyLayoutToNode()  ← 预创建节点补布局
         │                                      ├── 3. flush() 取出剩余操作
         │                                      └── 4. handleOperation()
         │                                            ├── CREATE（遗漏的）→ createNode()
         │                                            ├── APPEND_CHILD → appendChild()
         │                                            ├── UPDATE_PROPS → updateProps()
         │                                            └── ...
```

### 2.2 阶段一：JSI 拦截与入队

**源码位置**: [UIManagerBinding.cpp](file:///Users/jackpan/Proj/Code/RN77DirectBinding/packages/tester/harmony/react_native_openharmony/src/main/cpp/third-party/rn/ReactCommon/react/renderer/uimanager/UIManagerBinding.cpp#L314-L400)

当 JS 调用 `createNode()` 时：

```cpp
// 1. 仍然创建 ShadowNode（保留 React 的树结构）
auto shadowNode = uiManager->createNode(tag, type, surfaceId, rawProps, instanceHandle);

// 2. 判断是否需要原生节点
bool needsNativeNode = needsNativeNodeForDirectBinding(shadowNode);

// 3. 如果需要，入队 CREATE 操作
if (needsNativeNode) {
    directNodeManager->pushCreate(
        shadowNode->getTag(),
        shadowNode->getSurfaceId(),
        std::string(shadowNode->getComponentName()),
        shadowNode->getComponentHandle(),
        shadowNode->getProps(),
        shadowNode->getState(),
        shadowNode->getEventEmitter());
}
```

**`needsNativeNodeForDirectBinding` 判断逻辑**：

```cpp
static bool needsNativeNodeForDirectBinding(const ShadowNode::Shared& shadowNode) {
    // 条件1：FormsView trait（Image、Text、TextInput、ScrollView 等）
    if (shadowNode->getTraits().check(ShadowNodeTraits::Trait::FormsView))
        return true;
    // 条件2：具有容器布局属性（flexDirection/flexWrap/padding/gap/overflow:hidden）
    return hasContainerLayoutProperties(shadowNode);
}
```

### 2.3 阶段二：双缓冲入队（无锁优化）

**源码位置**: [DirectNodeOpQueue.cpp](file:///Users/jackpan/Proj/Code/RN77DirectBinding/packages/tester/harmony/react_native_openharmony/src/main/cpp/RNOH/DirectNodeOpQueue.cpp#L13-L45)

```
JS 线程写入        ┌─────────────┐         主线程读取
────────────→     │ Buffer[0]   │  ←──── popFrontCreateBatch()
pushCreate()      ├─────────────┤
   try_lock       │ Buffer[1]   │
   + yield        └─────────────┘
                  m_writeBufferIndex (atomic)
                  
交换时机：主线程读空当前 buffer 后，swap 到另一个 buffer
```

关键设计：
- **双缓冲区** `m_createBuffers[2]`：JS 线程写一个，主线程读另一个
- **`try_lock` + `yield`**：避免 JS 线程阻塞等待主线程
- **CREATE 操作单独隔离**：与 `APPEND_CHILD`/`UPDATE_PROPS` 等操作分开存储

### 2.4 阶段三：异步预创建（UITicker 驱动）

**源码位置**: [DirectNodeManager.cpp](file:///Users/jackpan/Proj/Code/RN77DirectBinding/packages/tester/harmony/react_native_openharmony/src/main/cpp/RNOH/DirectNodeManager.cpp#L67-L181)

#### 2.4.1 启动异步处理

```cpp
void DirectNodeManager::startAsyncProcessing() {
    if (m_isProcessing.exchange(true)) return;  // 防止重复订阅
    
    m_unsubscribeUITicker = m_uiTicker->subscribe(
        [weakSelf, weakTaskExecutor](auto recentVSyncTimestamp) {
            taskExecutor->runTask(TaskThread::MAIN, [weakSelf, recentVSyncTimestamp] {
                self->onUITick(recentVSyncTimestamp);  // 在主线程执行
            });
        });
}
```

#### 2.4.2 帧间空闲处理（onUITick）

```cpp
void DirectNodeManager::onUITick(UITicker::Timestamp recentVSyncTimestamp) {
    // 队列空 → 停止异步处理
    if (!m_opQueue->hasCreateOperations()) {
        stopAsyncProcessing();
        return;
    }
    
    while (true) {
        // 帧时间不足 → 暂停
        if (shouldPauseToAvoidBlockingMainThread(recentVSyncTimestamp)) break;
        
        // 批量取出（每次 50 个，减少锁竞争）
        auto batch = m_opQueue->popFrontCreateBatch(BATCH_SIZE);  // BATCH_SIZE = 50
        if (batch.empty()) break;
        
        for (size_t i = 0; i < batch.size(); ++i) {
            // 每 10 个检查一次帧时间
            if (i > 0 && (i % 10 == 0)) {
                if (shouldPauseToAvoidBlockingMainThread(recentVSyncTimestamp)) {
                    // 放回未处理的操作
                    m_opQueue->pushBackCreateBatch(remaining);
                    goto exit_loop;
                }
            }
            
            // 🔥 轻量创建（不做布局计算）
            if (createNodeLightweight(batch[i])) {
                m_pendingLayoutOps.push_back(batch[i]);  // 加入待布局队列
            }
        }
    }
    
    recordFrameUsage(recentVSyncTimestamp);
    updateAdaptiveFrameBudget();
}
```

#### 2.4.3 轻量创建 vs 完整创建

| 对比项 | `createNodeLightweight()` | `createNode()` |
|-------|--------------------------|----------------|
| 创建 ComponentInstance | ✅ | ✅ |
| 注册到 Registry | ✅ | ✅ |
| setProps / setState / setEventEmitter | ✅ | ✅（通过 `applyPropsAndStateToInstance`） |
| 布局计算 (`calculateAndApplyLayout`) | ❌（延迟） | ✅ |
| `finalizeUpdates()` | ❌（延迟） | ✅ |
| 耗时 | ~250μs | ~700μs |
| 调用场景 | 异步预创建阶段 | flush 阶段处理遗漏节点 |

**轻量创建源码**: [DirectNodeManager.cpp#L769-L809](file:///Users/jackpan/Proj/Code/RN77DirectBinding/packages/tester/harmony/react_native_openharmony/src/main/cpp/RNOH/DirectNodeManager.cpp#L769-L809)

```cpp
bool DirectNodeManager::createNodeLightweight(const DirectNodeOp& op) {
    if (m_registry->findByTag(op.tag) != nullptr) return false;  // 已存在
    
    auto componentInstance = m_factory->create(
        op.tag, op.componentHandle, op.componentName, /*isDirectBinding=*/true);
    
    m_registry->insert(componentInstance);
    
    // 仅设置属性（轻量操作）
    if (op.props)        componentInstance->setProps(op.props);
    if (op.state)        componentInstance->setState(op.state);
    if (op.eventEmitter) componentInstance->setEventEmitter(op.eventEmitter);
    
    // 🔥 不执行布局计算，延迟到 flush 阶段
    return true;
}
```

### 2.5 阶段四：帧预算控制

**源码位置**: [DirectNodeManager.cpp#L183-L244](file:///Users/jackpan/Proj/Code/RN77DirectBinding/packages/tester/harmony/react_native_openharmony/src/main/cpp/RNOH/DirectNodeManager.cpp#L183-L244)

```cpp
// 固定 4ms 预算（120Hz 约半帧，60Hz 约 1/4 帧）
static constexpr int64_t TARGET_FRAME_TIME_NS = 4000000;  // 4ms

bool shouldPauseToAvoidBlockingMainThread(UITicker::Timestamp recentVSyncTimestamp) {
    auto timeUsed = std::chrono::steady_clock::now() - recentVSyncTimestamp;
    return timeUsed >= std::chrono::nanoseconds(TARGET_FRAME_TIME_NS);
}
```

与原架构对比：

| 维度 | 原架构 (`ComponentInstanceProvider`) | DirectBinding (`DirectNodeManager`) |
|------|--------------------------------------|-------------------------------------|
| 帧预算计算 | 动态：`FRAME_DURATION / 2` (120Hz = 4.17ms) | 固定：4ms |
| 批量处理 | 逐个 pop | 批量 pop (BATCH_SIZE=50) |
| 中途检查 | 每个节点都检查 | 每 10 个检查一次 |
| 自适应调节 | 无 | 有 `updateAdaptiveFrameBudget` 监控 |

### 2.6 阶段五：flush 阶段（completeRoot 触发）

**源码位置**: [DirectNodeManager.cpp#L341-L394](file:///Users/jackpan/Proj/Code/RN77DirectBinding/packages/tester/harmony/react_native_openharmony/src/main/cpp/RNOH/DirectNodeManager.cpp#L341-L394)

当 JS 调用 `completeRoot()` 时，触发 `scheduleFlush(surfaceId)` → 主线程执行 `flushOperations()`：

```cpp
void DirectNodeManager::flushOperations() {
    // 1️⃣ 停止异步处理
    stopAsyncProcessing();
    
    // 2️⃣ 处理待布局队列（预创建节点的延迟布局）
    for (const auto& op : pendingLayouts) {
        applyLayoutToNode(op);  // → calculateAndApplyLayout() + finalizeUpdates()
    }
    
    // 3️⃣ flush 剩余操作
    auto operations = m_opQueue->flush();
    
    // 4️⃣ 统计命中率
    LOG(INFO) << "asyncCreated=" << asyncCreated
              << ", remainingCreates=" << remainingCreates
              << ", hitRate=" << hitRate << "%";
    
    // 5️⃣ 处理所有操作
    for (const auto& op : operations) {
        handleOperation(op);
        // CREATE（遗漏的）→ createNode()（完整创建）
        // APPEND_CHILD → appendChild()
        // UPDATE_PROPS → updateProps()
        // ...
    }
}
```

**flush 处理顺序**：
1. 预创建节点补布局 → `applyLayoutToNode()`
2. 遗漏的 CREATE → `createNode()`（完整创建含布局）
3. APPEND_CHILD → 建立父子关系
4. UPDATE_PROPS / UPDATE_STATE → 属性更新

### 2.7 completeRoot 的切断点

**源码位置**: [UIManagerBinding.cpp#L706-L784](file:///Users/jackpan/Proj/Code/RN77DirectBinding/packages/tester/harmony/react_native_openharmony/src/main/cpp/third-party/rn/ReactCommon/react/renderer/uimanager/UIManagerBinding.cpp#L706-L784)

```cpp
if (directNodeManager && directNodeManager->isEnabled()) {
    // 🔥 核心切断点：不调用 completeSurface()
    // 不触发 ShadowTree.commit() → Yoga 布局 → Diff
    
    // 递归查找需要原生节点的 children 并添加到 RootView
    for (const auto& child : *rootChildren) {
        addConcreteChildren(child, surfaceId);
    }
    
    // 调度 flush 到主线程
    directNodeManager->scheduleFlush(surfaceId);
    return jsi::Value::undefined();
}
```

---

## 3. SchedulerDelegate 中的分流逻辑

**源码位置**: [SchedulerDelegate.cpp#L76-L120](file:///Users/jackpan/Proj/Code/RN77DirectBinding/packages/tester/harmony/react_native_openharmony/src/main/cpp/RNOH/SchedulerDelegate.cpp#L76-L120)

```cpp
void SchedulerDelegate::schedulerDidRequestPreliminaryViewAllocation(
    const ShadowNode& shadowNode) {
    
    auto directNodeManager = m_weakDirectNodeManager.lock();
    
    if (directNodeManager && directNodeManager->isEnabled()) {
        // DirectBinding 路径 → pushPreallocationRequest()（当前是 No-op）
        directNodeManager->pushPreallocationRequest(tag, surfaceId, name, handle);
        return;
    }
    
    // 原架构路径 → PreallocationRequestQueue
    preallocationRequestQueue->push({tag, handle, name});
}
```

**注意**：`DirectNodeManager::pushPreallocationRequest()` 当前实现为**空操作（No-op）**，因为 DirectBinding 使用了**更优的 UITicker 异步预创建机制**，不依赖 `SchedulerDelegate` 的预分配请求。

```cpp
void pushPreallocationRequest(...) override {
    // No-op: 使用新的 UITicker 异步预创建机制
    (void)tag; (void)surfaceId; (void)componentName; (void)componentHandle;
}
```

---

## 4. 两条路径完整对比

| 维度 | 原架构预创建 | DirectBinding 预创建 |
|------|------------|---------------------|
| **触发时机** | Scheduler::commit 期间 | JSI `createNode()` 调用时 |
| **触发源** | `schedulerDidRequestPreliminaryViewAllocation` | `UIManagerBinding::createNode` → `pushCreate` |
| **入队方式** | `PreallocationRequestQueue::push` (mutex) | `DirectNodeOpQueue::pushCreate` (双缓冲 try_lock) |
| **消费者** | `ComponentInstanceProvider::onUITick` | `DirectNodeManager::onUITick` |
| **创建方式** | `ComponentInstanceFactory::create()` | `createNodeLightweight()`（轻量） |
| **布局时机** | 由 Yoga 布局引擎计算 | 延迟到 `flush` 阶段 (`applyLayoutToNode`) |
| **Props 来源** | 仅 tag + componentHandle + name | 完整 Props + State + EventEmitter |
| **帧预算** | 50% 帧时间 | 固定 4ms + 自适应监控 |
| **最终消费** | `MountingManager::didMount` → `getComponentInstance(tag)` | `flushOperations()` → `handleOperation()` |
| **是否跳过 Yoga** | 否（仍走 ShadowTree commit） | 是（`completeRoot` 切断 `completeSurface`） |
| **预创建内容** | 完整 ComponentInstance（含 ArkUI Node） | 完整 ComponentInstance + Props/State（无布局） |

---

## 5. 关键数据流时序图

```
时间线 →
─────────────────────────────────────────────────────────────────────────

JS 线程:  createNode(2) ─── createNode(4) ─── createNode(6) ─── ... ─── completeRoot()
              │                   │                   │                        │
              ├─pushCreate(2)     ├─pushCreate(4)     ├─pushCreate(6)          │
              │                   │                   │                        │
              ▼                   ▼                   ▼                        │
DirectNodeOpQueue:  [CREATE:2] [CREATE:4] [CREATE:6] ... [CREATE:N]           │
              │                                                               │
              └── startAsyncProcessing() → 订阅 UITicker                     │
                                                                              │
主线程:  ──── VSync ────── VSync ────── VSync ──────────────── scheduleFlush ──
              │              │              │                        │
         onUITick()     onUITick()     onUITick()              flushOperations()
              │              │              │                        │
         lightweight(2) lightweight(8) lightweight(14)    ├─ applyLayout(2,4,6,8,...)
         lightweight(4) lightweight(10)                   ├─ createNode(剩余的)
         lightweight(6) lightweight(12)                   ├─ appendChild(所有)
              │                                           └─ finalizeUpdates()
        ~4ms 暂停    ~4ms 暂停                           
```

---

## 6. 性能优化要点总结

1. **轻量创建分离**：`createNodeLightweight` 将布局计算延迟 60% 耗时降低（700μs → 250μs）
2. **双缓冲队列**：JS 线程和主线程几乎无锁竞争
3. **批量处理**：每次取 50 个操作，减少锁获取次数
4. **帧时间控制**：固定 4ms 预算，每 10 个节点检查一次
5. **自适应监控**：记录帧使用率历史，动态报警
6. **核心切断**：`completeRoot` 不调用 `completeSurface`，跳过 Yoga + Diff

---

## 7. 涉及源码文件索引

| 文件 | 关键作用 |
|------|---------|
| [UIManagerBinding.cpp](file:///Users/jackpan/Proj/Code/RN77DirectBinding/packages/tester/harmony/react_native_openharmony/src/main/cpp/third-party/rn/ReactCommon/react/renderer/uimanager/UIManagerBinding.cpp) | JSI 层拦截 `createNode`/`appendChild`/`completeRoot` |
| [DirectNodeManager.h](file:///Users/jackpan/Proj/Code/RN77DirectBinding/packages/tester/harmony/react_native_openharmony/src/main/cpp/RNOH/DirectNodeManager.h) | DirectNodeManager 声明，异步预创建配置参数 |
| [DirectNodeManager.cpp](file:///Users/jackpan/Proj/Code/RN77DirectBinding/packages/tester/harmony/react_native_openharmony/src/main/cpp/RNOH/DirectNodeManager.cpp) | 核心实现：pushCreate、onUITick、flushOperations |
| [DirectNodeOpQueue.h/cpp](file:///Users/jackpan/Proj/Code/RN77DirectBinding/packages/tester/harmony/react_native_openharmony/src/main/cpp/RNOH/DirectNodeOpQueue.h) | 双缓冲操作队列 |
| [DirectNodeManagerInterface.h](file:///Users/jackpan/Proj/Code/RN77DirectBinding/packages/tester/harmony/react_native_openharmony/src/main/cpp/RNOH/DirectNodeManagerInterface.h) | 接口定义 |
| [SchedulerDelegate.cpp](file:///Users/jackpan/Proj/Code/RN77DirectBinding/packages/tester/harmony/react_native_openharmony/src/main/cpp/RNOH/SchedulerDelegate.cpp) | 预创建分流：DirectBinding vs 原架构 |
| [ComponentInstanceProvider.cpp](file:///Users/jackpan/Proj/Code/RN77DirectBinding/packages/tester/harmony/react_native_openharmony/src/main/cpp/RNOH/ComponentInstanceProvider.cpp) | 原架构预创建消费者 |
| [ComponentInstanceFactory.h](file:///Users/jackpan/Proj/Code/RN77DirectBinding/packages/tester/harmony/react_native_openharmony/src/main/cpp/RNOH/ComponentInstanceFactory.h) | 工厂方法，`isDirectBinding` 参数 |
| [ComponentInstance.h](file:///Users/jackpan/Proj/Code/RN77DirectBinding/packages/tester/harmony/react_native_openharmony/src/main/cpp/RNOH/ComponentInstance.h) | Context 中 `isDirectBinding` 标记 |

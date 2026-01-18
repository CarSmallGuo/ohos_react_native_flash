# React 到 ArkUI C-API 完整流程分析

## 1. 整体架构图

```
┌─────────────────────────────────────────────────────────────────────────────────┐
│                           React Native Harmony 渲染架构                          │
├─────────────────────────────────────────────────────────────────────────────────┤
│                                                                                 │
│  ┌─────────────────────────────────────────────────────────────────────────┐   │
│  │                        JavaScript 层 (JS Thread)                         │   │
│  ├─────────────────────────────────────────────────────────────────────────┤   │
│  │                                                                          │   │
│  │  React Component                                                         │   │
│  │       │                                                                  │   │
│  │       ▼                                                                  │   │
│  │  ┌──────────────┐     ┌──────────────┐     ┌──────────────┐             │   │
│  │  │ JSX/Elements │────▶│  Fiber Tree  │────▶│ Reconciler   │             │   │
│  │  └──────────────┘     │ (Current/WIP)│     │ (beginWork/  │             │   │
│  │                       └──────────────┘     │  completeWork│             │   │
│  │                                            └──────┬───────┘             │   │
│  │                                                   │                      │   │
│  │                                            ┌──────▼───────┐             │   │
│  │                                            │  Effect List │             │   │
│  │                                            │ (mutations)  │             │   │
│  │                                            └──────┬───────┘             │   │
│  └───────────────────────────────────────────────────┼─────────────────────┘   │
│                                                      │                          │
│  ┌───────────────────────────────────────────────────┼─────────────────────┐   │
│  │                      Fabric 层 (JS Thread)        │                      │   │
│  ├───────────────────────────────────────────────────┼─────────────────────┤   │
│  │                                                   │                      │   │
│  │  ┌────────────┐     ┌───────────────┐      ┌─────▼─────┐                │   │
│  │  │ UIManager  │◀───▶│ComponentDesc. │      │ShadowNode │                │   │
│  │  │            │     │  Registry     │      │  创建     │                │   │
│  │  └──────┬─────┘     └───────────────┘      └─────┬─────┘                │   │
│  │         │                                        │                       │   │
│  │         ▼                                        ▼                       │   │
│  │  ┌──────────────┐     clone()            ┌──────────────┐               │   │
│  │  │  ShadowTree  │◀───────────────────────│  ShadowNode  │               │   │
│  │  │  (版本管理)  │                         │  (不可变)    │               │   │
│  │  └──────┬───────┘                         └──────────────┘               │   │
│  │         │                                                                │   │
│  │         │ commit() → 递增版本号                                          │   │
│  │         ▼                                                                │   │
│  │  ┌─────────────────────┐                                                 │   │
│  │  │   Scheduler         │ ← RuntimeExecutor                               │   │
│  │  │ (事务协调/调度)      │                                                 │   │
│  │  └─────────┬───────────┘                                                 │   │
│  │            │                                                             │   │
│  └────────────┼─────────────────────────────────────────────────────────────┘   │
│               │ schedulerDidFinishTransaction()                                 │
│               │                                                                 │
│  ┌────────────┼─────────────────────────────────────────────────────────────┐   │
│  │            │            挂载层 (Mounting Layer)                           │   │
│  ├────────────┼─────────────────────────────────────────────────────────────┤   │
│  │            ▼                                                              │   │
│  │  ┌─────────────────────┐                                                  │   │
│  │  │ MountingCoordinator │ → calculateShadowViewMutations()                │   │
│  │  │ (Diff 计算)          │                                                  │   │
│  │  └─────────┬───────────┘                                                  │   │
│  │            │ ShadowViewMutation[]                                         │   │
│  │            ▼                                                              │   │
│  │  ┌─────────────────────┐      ┌─────────────────────┐                    │   │
│  │  │ MountingManagerCAPI │◀────▶│DirectMountingManager│                    │   │
│  │  │  (handleMutation)   │      │  (直接绑定优化)      │                    │   │
│  │  └─────────┬───────────┘      └─────────────────────┘                    │   │
│  └────────────┼──────────────────────────────────────────────────────────────┘   │
│               │                                                                 │
│  ─────────────┼───────────── 线程边界 (JS → MAIN) ──────────────────────────   │
│               │                                                                 │
│  ┌────────────┼─────────────────────────────────────────────────────────────┐   │
│  │            ▼           RNOH C++ 层 (MAIN Thread)                         │   │
│  ├──────────────────────────────────────────────────────────────────────────┤   │
│  │                                                                          │   │
│  │  ┌─────────────────────┐      ┌─────────────────────┐                   │   │
│  │  │ ComponentInstance   │◀────▶│ComponentInstanceReg.│                   │   │
│  │  │ (React 组件映射)     │      │    (Tag 注册表)     │                   │   │
│  │  └─────────┬───────────┘      └─────────────────────┘                   │   │
│  │            │                                                             │   │
│  │            │ getLocalRootArkUINode()                                     │   │
│  │            ▼                                                             │   │
│  │  ┌─────────────────────┐                                                 │   │
│  │  │     ArkUINode       │ ← C++ Wrapper                                   │   │
│  │  │  (CustomNode etc.)  │                                                 │   │
│  │  └─────────┬───────────┘                                                 │   │
│  │            │                                                             │   │
│  │            │ NodeApi::setAttribute() / insertChild()                     │   │
│  │            ▼                                                             │   │
│  │  ┌─────────────────────┐                                                 │   │
│  │  │ ArkUI_NodeHandle    │ ← ArkUI C-API                                   │   │
│  │  │ (原生 ArkUI 节点)    │                                                 │   │
│  │  └─────────────────────┘                                                 │   │
│  │                                                                          │   │
│  └──────────────────────────────────────────────────────────────────────────┘   │
│                                                                                 │
└─────────────────────────────────────────────────────────────────────────────────┘
```

---

## 2. 线程模型与切换时机

```
┌─────────────────────────────────────────────────────────────────────────────────┐
│                              线程切换时序图                                       │
├─────────────────────────────────────────────────────────────────────────────────┤
│                                                                                 │
│  JS Thread                          │                    MAIN Thread            │
│  (Hermes Runtime)                   │                    (ArkTS Event Loop)     │
│                                     │                                           │
│  ┌───────────────────┐              │                                           │
│  │ 1. React setState │              │                                           │
│  └─────────┬─────────┘              │                                           │
│            ↓                        │                                           │
│  ┌───────────────────┐              │                                           │
│  │ 2. Fiber 协调     │              │                                           │
│  │   (Reconciliation)│              │                                           │
│  └─────────┬─────────┘              │                                           │
│            ↓                        │                                           │
│  ┌───────────────────┐              │                                           │
│  │ 3. ShadowNode创建 │──────────────┼──▶ [直接绑定] runSyncTask() ───────┐      │
│  │   (clone)         │              │                                    ↓      │
│  └─────────┬─────────┘              │    ┌─────────────────────────────────┐    │
│            │                        │    │ ComponentInstance::onCreate()   │    │
│            │                        │    │ registry->insert()              │    │
│            │ ◀──────────────────────┼────┤ (阻塞等待完成)                  │    │
│            ↓                        │    └─────────────────────────────────┘    │
│  ┌───────────────────┐              │                                           │
│  │ 4. ShadowTree     │              │                                           │
│  │   commit()        │              │                                           │
│  │   版本号: N → N+1 │              │                                           │
│  └─────────┬─────────┘              │                                           │
│            ↓                        │                                           │
│  ┌───────────────────┐              │                                           │
│  │ 5. 布局计算       │              │                                           │
│  │   (Yoga)          │              │                                           │
│  └─────────┬─────────┘              │                                           │
│            ↓                        │                                           │
│  ┌───────────────────────────┐      │                                           │
│  │ 6. MountingCoordinator    │      │                                           │
│  │   push(revision)          │      │                                           │
│  │   calculateShadowViewMut..│      │                                           │
│  └─────────┬─────────────────┘      │                                           │
│            │                        │                                           │
│            │ schedulerShouldRenderTransactions()                                │
│            │ (mountSynchronously=false 时异步)                                  │
│            ↓                        │                                           │
│  ┌───────────────────┐              │                                           │
│  │ 7. performOnMain  │──────────────┼──────────────────────────────────┐        │
│  │    Thread()       │              │                                  ↓        │
│  └───────────────────┘              │    ┌─────────────────────────────────┐    │
│                                     │    │ 8. MountingManagerCAPI          │    │
│                                     │    │    didMount()                   │    │
│                                     │    │    ├─ doMount()                 │    │
│                                     │    │    ├─ handleMutation() ──────────────┤
│                                     │    │    │  ├─ CREATE                 │    │
│                                     │    │    │  ├─ INSERT                 │    │
│                                     │    │    │  ├─ UPDATE                 │    │
│                                     │    │    │  ├─ REMOVE                 │    │
│                                     │    │    │  └─ DELETE                 │    │
│                                     │    │    └─ finalizeMutationUpdates() │    │
│                                     │    └─────────────┬───────────────────┘    │
│                                     │                  ↓                        │
│                                     │    ┌─────────────────────────────────┐    │
│                                     │    │ 9. ComponentInstance            │    │
│                                     │    │    setLayout() / setProps()     │    │
│                                     │    │    finalizeUpdates()            │    │
│                                     │    └─────────────┬───────────────────┘    │
│                                     │                  ↓                        │
│                                     │    ┌─────────────────────────────────┐    │
│                                     │    │ 10. ArkUINode                   │    │
│                                     │    │     setLayoutRect()             │    │
│                                     │    │     setBackgroundColor()        │    │
│                                     │    │     insertChild()               │    │
│                                     │    └─────────────┬───────────────────┘    │
│                                     │                  ↓                        │
│                                     │    ┌─────────────────────────────────┐    │
│                                     │    │ 11. ArkUI C-API                 │    │
│                                     │    │     NodeApi::setAttribute()     │    │
│                                     │    │     触发 ArkUI 布局和渲染       │    │
│                                     │    └─────────────────────────────────┘    │
│                                     │                                           │
└─────────────────────────────────────┴───────────────────────────────────────────┘
```

---

## 3. React Fiber 协调流程

### 3.1 Fiber 节点结构

```typescript
interface Fiber {
  // 标识信息
  type: any;              // 组件类型或标签名
  key: string | null;     // React key
  tag: Tag;               // 内部标记（0-26）

  // 树结构
  parent: Fiber | null;
  child: Fiber | null;
  sibling: Fiber | null;
  return: Fiber | null;

  // Props & State
  props: Props;
  state: State;
  pendingProps: Props;
  memoizedProps: Props;
  memoizedState: State;

  // 副作用
  effectTag: SideEffect;   // Placement, Update, Deletion
  effects: Fiber[];
}
```

### 3.2 Reconciliation 两阶段

```
┌─────────────────────────────────────────────────────────────────────────────────┐
│                           React Fiber 协调流程                                   │
├─────────────────────────────────────────────────────────────────────────────────┤
│                                                                                 │
│  Current Tree (已渲染)              Work-in-Progress Tree (构建中)              │
│                                                                                 │
│       A                                    A'                                   │
│      / \                                  / \                                   │
│     B   C                                B'  D (新增)                           │
│         |                                                                       │
│         E                                                                       │
│                                                                                 │
│  ═══════════════════════════════════════════════════════════════════════════   │
│                                                                                 │
│  1. RENDER PHASE (可中断)                                                       │
│     ┌──────────────────────────────────────────────────────────────────────┐   │
│     │                                                                       │   │
│     │  beginWork(A) → 对比 A 和 A' 的 props/type                           │   │
│     │       ↓                                                               │   │
│     │  reconcileChildren() → 对比子节点                                     │   │
│     │       │                                                               │   │
│     │       ├─ B 无变化 → 复用                                             │   │
│     │       ├─ C 不存在于新树 → 标记 DELETE                                │   │
│     │       └─ D 是新节点 → 标记 PLACEMENT                                 │   │
│     │                                                                       │   │
│     │  beginWork(B') → 处理 B 的子树                                        │   │
│     │       ↓                                                               │   │
│     │  completeWork(B') → 收集副作用                                        │   │
│     │       ↓                                                               │   │
│     │  beginWork(D) → 新节点，标记 PLACEMENT                                │   │
│     │       ↓                                                               │   │
│     │  completeWork(D)                                                      │   │
│     │       ↓                                                               │   │
│     │  completeWork(A') → 构建 Effect List                                 │   │
│     │                                                                       │   │
│     └──────────────────────────────────────────────────────────────────────┘   │
│                                                                                 │
│  2. COMMIT PHASE (不可中断)                                                     │
│     ┌──────────────────────────────────────────────────────────────────────┐   │
│     │                                                                       │   │
│     │  Effect List: [C: DELETE, D: PLACEMENT, E: DELETE]                   │   │
│     │       ↓                                                               │   │
│     │  commitBeforeMutation()                                               │   │
│     │       ↓                                                               │   │
│     │  commitMutation()                                                     │   │
│     │       │                                                               │   │
│     │       ├─ DELETE C → 生成 DELETE mutation                             │   │
│     │       ├─ DELETE E → 生成 DELETE mutation                             │   │
│     │       └─ PLACEMENT D → 生成 CREATE + INSERT mutations                │   │
│     │                                                                       │   │
│     │       ↓                                                               │   │
│     │  commitAfterMutation() → 调用生命周期钩子                             │   │
│     │                                                                       │   │
│     └──────────────────────────────────────────────────────────────────────┘   │
│                                                                                 │
└─────────────────────────────────────────────────────────────────────────────────┘
```

### 3.3 Diff 算法核心策略

React 的 diff 算法基于两个假设：
1. **不同类型的元素产生不同的树**
2. **开发者可以使用 key 标识稳定的子元素**

```javascript
function reconcileChildFibers(returnFiber, currentFirstChild, newChildren, lanes) {
  // 第一轮遍历: 同时对比旧新子节点
  for (; oldFiber !== null && newIdx < newChildren.length; newIdx++) {
    const newFiber = updateSlot(returnFiber, oldFiber, newChild, lanes);
    if (newFiber === null) break;  // 无法复用
    // ...
  }

  // 第二轮遍历: 处理剩余新子节点（创建新 Fiber）
  for (; newIdx < newChildren.length; newIdx++) {
    const newFiber = createChild(returnFiber, newChildren[newIdx], lanes);
    // ...
  }

  // 第三轮遍历: 删除剩余旧子节点
  if (oldFiber !== null) {
    deleteRemainingChildren(returnFiber, oldFiber);
  }
}
```

---

## 4. ShadowNode/ShadowView/ShadowTree

### 4.1 ShadowNode 创建

**方式一：创建新的 ShadowNode**
```cpp
ShadowNode::ShadowNode(
    const ShadowNodeFragment& fragment,
    ShadowNodeFamily::Shared family,
    ShadowNodeTraits traits)
    : revision_(1),  // 初始版本号为1
      props_(fragment.props),
      children_(fragment.children),
      state_(fragment.state),
      family_(std::move(family)),
      traits_(traits) {
  traits_.set(ShadowNodeTraits::Trait::ChildrenAreShared);
  family_->setMostRecentState(state_);
}
```

**方式二：克隆现有 ShadowNode**
```cpp
ShadowNode::ShadowNode(
    const ShadowNode& sourceShadowNode,
    const ShadowNodeFragment& fragment)
    : revision_(sourceShadowNode.revision_ + 1),  // 递增版本号
      props_(propsForClonedShadowNode(sourceShadowNode, fragment.props)),
      children_(fragment.children ? fragment.children : sourceShadowNode.children_),
      state_(fragment.state ? fragment.state : sourceShadowNode.getMostRecentState()),
      family_(sourceShadowNode.family_),  // 继承相同的 family
      traits_(sourceShadowNode.traits_) {}
```

### 4.2 ShadowTree 版本管理

```
┌─────────────────────────────────────────────────────────────────────────────────┐
│                          ShadowTree 版本号管理                                   │
├─────────────────────────────────────────────────────────────────────────────────┤
│                                                                                 │
│  初始化:                                                                        │
│  ┌─────────────────────────────────────────────────────────────────────────┐   │
│  │ ShadowTree 创建 → currentRevision_ = {rootNode, number=0, telemetry}   │   │
│  └─────────────────────────────────────────────────────────────────────────┘   │
│                                                                                 │
│  Commit 流程:                                                                   │
│  ┌─────────────────────────────────────────────────────────────────────────┐   │
│  │                                                                          │   │
│  │  tryCommit() - 可能多次重试                                              │   │
│  │                                                                          │   │
│  │  1. std::shared_lock(commitMutex_)                                      │   │
│  │     读取 oldRevision = currentRevision_ (版本号 N)                       │   │
│  │                                                                          │   │
│  │  2. 执行 transaction() 回调                                              │   │
│  │     └─ ShadowNode::clone() → revision++                                 │   │
│  │                                                                          │   │
│  │  3. 状态协调 (如果启用)                                                  │   │
│  │                                                                          │   │
│  │  4. 布局计算 layoutIfNeeded()                                           │   │
│  │                                                                          │   │
│  │  5. std::unique_lock(commitMutex_)                                      │   │
│  │     ├─ 检查版本冲突                                                     │   │
│  │     │  if (currentRevision_.number != oldRevision.number)               │   │
│  │     │      return CommitStatus::Failed  // 重试!                        │   │
│  │     │                                                                    │   │
│  │     ├─ newRevisionNumber = currentRevision_.number + 1  // N+1          │   │
│  │     │                                                                    │   │
│  │     ├─ newRootShadowNode->sealRecursive()  // 密封                      │   │
│  │     │                                                                    │   │
│  │     └─ currentRevision_ = {newRootNode, N+1, telemetry}                 │   │
│  │                                                                          │   │
│  │  6. mount() → MountingCoordinator::push(revision)                       │   │
│  │                                                                          │   │
│  └─────────────────────────────────────────────────────────────────────────┘   │
│                                                                                 │
│  版本号时间线:                                                                  │
│  ┌─────┬─────┬─────┬─────┬─────┬─────┬─────┐                                  │
│  │  0  │  1  │  2  │  3  │ ... │  N  │ N+1 │                                  │
│  └──┬──┴──┬──┴──┬──┴──┬──┴─────┴──┬──┴──┬──┘                                  │
│     │     │     │     │           │     │                                       │
│   初始  首次  第二次         ...    当前  下一次                                │
│   化    渲染  更新                 版本  提交                                   │
│                                                                                 │
└─────────────────────────────────────────────────────────────────────────────────┘
```

### 4.3 ShadowView 结构

```cpp
struct ShadowView final {
  ComponentName componentName{};
  ComponentHandle componentHandle{};
  SurfaceId surfaceId{};
  Tag tag{};
  ShadowNodeTraits traits{};
  Props::Shared props{};
  EventEmitter::Shared eventEmitter{};
  LayoutMetrics layoutMetrics{EmptyLayoutMetrics};
  State::Shared state{};
};

// 从 ShadowNode 构造
ShadowView::ShadowView(const ShadowNode& shadowNode)
    : componentName(shadowNode.getComponentName()),
      tag(shadowNode.getTag()),
      props(shadowNode.getProps()),
      layoutMetrics(layoutMetricsFromShadowNode(shadowNode)),
      state(shadowNode.getState()) {}
```

---

## 5. Scheduler 调度机制

### 5.1 RuntimeExecutor

```cpp
// 定义
using RuntimeExecutor =
    std::function<void(std::function<void(jsi::Runtime& runtime)>&& callback)>;

// 作用：确保回调在正确的线程上安全执行
// 通常是 JS Thread
```

### 5.2 事务提交流程

```
React Component Update
    │
    ├─→ setStateData()
    │
    ├─→ UIManager.updateState()
    │   │
    │   └─→ ShadowTree.commit()
    │       │
    │       ├─→ transaction() [User Lambda]
    │       │   ├─ Create new RootShadowNode
    │       │   └─ Return cloned tree
    │       │
    │       ├─→ shadowTreeWillCommit() [CommitHooks]
    │       │
    │       ├─→ layout()
    │       │
    │       ├─→ updateMountedFlag()
    │       │
    │       └─→ mount() [JS Thread 最后一步]
    │           │
    │           ├─→ MountingCoordinator::push()
    │           │
    │           └─→ delegate_.shadowTreeDidFinishTransaction()
    │               │
    │               └─→ UIManager::shadowTreeDidFinishTransaction()
    │                   │
    │                   └─→ delegate_.uiManagerDidFinishTransaction()
    │                       │
    │                       └─→ Scheduler::uiManagerDidFinishTransaction()
    │                           │
    │                           ├─→ schedulerDidFinishTransaction()
    │                           │
    │                           └─→ if (mountSynchronously):
    │                               │   schedulerShouldRenderTransactions()  [同步]
    │                               │
    │                               else:
    │                                   runtimeScheduler_->scheduleRenderingUpdate()  [异步]
    │                                       │
    │                                       └─→ [Vsync Callback - UI Thread]
    │                                           schedulerShouldRenderTransactions()
    │                                               │
    │                                               └─→ MountingCoordinator::pullTransaction()
    │                                                   │
    │                                                   ├─→ calculateShadowViewMutations()
    │                                                   │
    │                                                   └─→ return MountingTransaction
    │
    └─→ Platform Mount Updates (Native 层)
```

### 5.3 MountingCoordinator Diff

```
┌─────────────────────────────────────────────────────────────────────────────────┐
│                    MountingCoordinator Diff 计算                                 │
├─────────────────────────────────────────────────────────────────────────────────┤
│                                                                                 │
│  pullTransaction() 流程:                                                        │
│                                                                                 │
│  baseRevision_ (已装载)          lastRevision_ (待装载)                          │
│        │                               │                                        │
│        ▼                               ▼                                        │
│   RootShadowNode                  RootShadowNode                                │
│       / \                             /|\                                       │
│      A   B                           A B C                                      │
│      |   |                           |   |                                      │
│      D   E                           D'  F                                      │
│                                                                                 │
│                     ↓ calculateShadowViewMutations()                            │
│                                                                                 │
│  Mutations 生成:                                                                │
│  1. CREATE C  (新节点)                                                          │
│  2. INSERT C into Root at index 2                                               │
│  3. DELETE E  (被移除)                                                          │
│  4. REMOVE E from B                                                             │
│  5. CREATE F  (新节点)                                                          │
│  6. INSERT F into C at index 0                                                  │
│  7. UPDATE D → D' (props 变化)                                                  │
│                                                                                 │
│  return MountingTransaction{surfaceId, number, mutations, telemetry}            │
│                                                                                 │
│  更新: baseRevision_ = lastRevision_                                            │
│                                                                                 │
└─────────────────────────────────────────────────────────────────────────────────┘
```

---

## 6. handleMutation 处理流程

### 6.1 Mutation 类型

```typescript
enum MutationType {
  CREATE = 1,              // 创建新组件实例
  DELETE = 2,              // 删除组件及其子树
  INSERT = 4,              // 插入子组件到父组件
  REMOVE = 8,              // 从父组件移除子组件
  UPDATE = 16,             // 更新组件的 props/state
  REMOVE_DELETE_TREE = 32, // 批量删除
}
```

### 6.2 handleMutation 详细流程

```
┌─────────────────────────────────────────────────────────────────────────────────┐
│                       handleMutation 详细处理流程                                │
├─────────────────────────────────────────────────────────────────────────────────┤
│                                                                                 │
│  MountingManagerCAPI::didMount()                                                │
│       │                                                                         │
│       ├─ 1. doMount() [MountingManagerArkTS]                                   │
│       │      └─ 更新 ShadowViewRegistry                                        │
│       │                                                                         │
│       ├─ 2. handleMutation() [遍历每个 mutation]                               │
│       │      │                                                                  │
│       │      ├─ CREATE ──────────────────────────────────────────────────────┐ │
│       │      │                                                                │ │
│       │      │  ┌─────────────────────────────────────────────────────────┐  │ │
│       │      │  │ if (DirectMountingManager::isDirectBound(tag))          │  │ │
│       │      │  │     → 使用预创建的 ComponentInstance                    │  │ │
│       │      │  │     → initializeDirectBoundComponent()                  │  │ │
│       │      │  │ else                                                     │  │ │
│       │      │  │     → ComponentInstanceProvider::getComponentInstance() │  │ │
│       │      │  │     → updateComponentWithShadowView()                   │  │ │
│       │      │  │     → ComponentInstanceRegistry::insert()               │  │ │
│       │      │  └─────────────────────────────────────────────────────────┘  │ │
│       │      │                                                                │ │
│       │      ├─ INSERT ──────────────────────────────────────────────────────┤ │
│       │      │                                                                │ │
│       │      │  ┌─────────────────────────────────────────────────────────┐  │ │
│       │      │  │ if (bothDirectBound(parent, child))                      │  │ │
│       │      │  │     → 跳过 (已在 schedulerDidAppendChild 处理)          │  │ │
│       │      │  │ else                                                     │  │ │
│       │      │  │     → parentInstance->insertChild(childInstance, index) │  │ │
│       │      │  └─────────────────────────────────────────────────────────┘  │ │
│       │      │                                                                │ │
│       │      ├─ UPDATE ──────────────────────────────────────────────────────┤ │
│       │      │                                                                │ │
│       │      │  ┌─────────────────────────────────────────────────────────┐  │ │
│       │      │  │ if (isDirectBound(tag))                                  │  │ │
│       │      │  │     → 仅更新 layout (props 已在回调中更新)              │  │ │
│       │      │  │ else                                                     │  │ │
│       │      │  │     → updateComponentWithShadowView() (全量更新)        │  │ │
│       │      │  └─────────────────────────────────────────────────────────┘  │ │
│       │      │                                                                │ │
│       │      ├─ REMOVE ──────────────────────────────────────────────────────┤ │
│       │      │                                                                │ │
│       │      │  ┌─────────────────────────────────────────────────────────┐  │ │
│       │      │  │ if (bothDirectBound(parent, child))                      │  │ │
│       │      │  │     → 跳过                                               │  │ │
│       │      │  │ else                                                     │  │ │
│       │      │  │     → parentInstance->removeChild(childInstance)        │  │ │
│       │      │  └─────────────────────────────────────────────────────────┘  │ │
│       │      │                                                                │ │
│       │      └─ DELETE ──────────────────────────────────────────────────────┘ │
│       │                                                                         │
│       │         ┌─────────────────────────────────────────────────────────┐    │
│       │         │ DirectMountingManager::clearTracking(tag)               │    │
│       │         │ ComponentInstanceRegistry::deleteByTag(tag)             │    │
│       │         └─────────────────────────────────────────────────────────┘    │
│       │                                                                         │
│       └─ 3. finalizeMutationUpdates()                                          │
│              │                                                                  │
│              └─ 对每个受影响的 ComponentInstance:                              │
│                     componentInstance->finalizeUpdates()                       │
│                         └─ onFinalizeUpdates()                                 │
│                             └─ ArkUINode.markDirty()                           │
│                                                                                 │
└─────────────────────────────────────────────────────────────────────────────────┘
```

---

## 7. ShadowView → ArkUI Node 映射

```
┌─────────────────────────────────────────────────────────────────────────────────┐
│                   ShadowView 到 ArkUI Node 映射                                  │
├─────────────────────────────────────────────────────────────────────────────────┤
│                                                                                 │
│  ┌─────────────────────────────────────────────────────────────────────────┐   │
│  │  ShadowView (Fabric 层)                                                  │   │
│  │  ┌─────────────────────────────────────────────────────────────────────┐│   │
│  │  │ componentName: "View"                                                ││   │
│  │  │ tag: 42                                                              ││   │
│  │  │ props: ViewProps (backgroundColor, opacity, ...)                    ││   │
│  │  │ layoutMetrics: {origin: {x,y}, size: {width,height}}               ││   │
│  │  │ state: ViewState                                                    ││   │
│  │  │ eventEmitter: ViewEventEmitter                                      ││   │
│  │  └─────────────────────────────────────────────────────────────────────┘│   │
│  └─────────────────────────────────────────────────────────────────────────┘   │
│                               ↓                                                 │
│                   updateComponentWithShadowView()                               │
│                               ↓                                                 │
│  ┌─────────────────────────────────────────────────────────────────────────┐   │
│  │  ComponentInstance (RNOH 层)                                             │   │
│  │  ┌─────────────────────────────────────────────────────────────────────┐│   │
│  │  │ m_tag: 42                                                            ││   │
│  │  │ m_componentName: "View"                                              ││   │
│  │  │ m_props: facebook::react::Props::Shared                             ││   │
│  │  │ m_layoutMetrics: LayoutMetrics                                      ││   │
│  │  │ m_state: State::Shared                                              ││   │
│  │  │ m_eventEmitter: SharedEventEmitter                                  ││   │
│  │  │ m_children: vector<ComponentInstance::Shared>                       ││   │
│  │  └─────────────────────────────────────────────────────────────────────┘│   │
│  │                                                                          │   │
│  │  方法调用:                                                               │   │
│  │  ├─ setLayout() → onLayoutChanged()                                     │   │
│  │  ├─ setProps() → onPropsChanged()                                       │   │
│  │  ├─ setState() → onStateChanged()                                       │   │
│  │  ├─ insertChild() → onChildInserted()                                   │   │
│  │  └─ finalizeUpdates() → onFinalizeUpdates()                             │   │
│  └─────────────────────────────────────────────────────────────────────────┘   │
│                               ↓                                                 │
│                   getLocalRootArkUINode()                                       │
│                               ↓                                                 │
│  ┌─────────────────────────────────────────────────────────────────────────┐   │
│  │  ArkUINode (C++ Wrapper)                                                 │   │
│  │  ┌─────────────────────────────────────────────────────────────────────┐│   │
│  │  │ m_nodeHandle: ArkUI_NodeHandle                                       ││   │
│  │  │                                                                      ││   │
│  │  │ 方法:                                                                ││   │
│  │  │ ├─ setLayoutRect(origin, size, scale)                               ││   │
│  │  │ │      └─ NodeApi::setAttribute(LAYOUT, ...)                        ││   │
│  │  │ ├─ setBackgroundColor(color)                                        ││   │
│  │  │ │      └─ NodeApi::setAttribute(BACKGROUND_COLOR, ...)              ││   │
│  │  │ ├─ setOpacity(opacity)                                              ││   │
│  │  │ │      └─ NodeApi::setAttribute(OPACITY, ...)                       ││   │
│  │  │ ├─ insertChild(child, index)                                        ││   │
│  │  │ │      └─ NodeApi::insertChildAt(...)                               ││   │
│  │  │ └─ removeChild(child)                                               ││   │
│  │  │        └─ NodeApi::removeChild(...)                                 ││   │
│  │  └─────────────────────────────────────────────────────────────────────┘│   │
│  └─────────────────────────────────────────────────────────────────────────┘   │
│                               ↓                                                 │
│                   ArkUI C-API 调用                                              │
│                               ↓                                                 │
│  ┌─────────────────────────────────────────────────────────────────────────┐   │
│  │  ArkUI_NativeNodeAPI_1 (原生 API)                                        │   │
│  │  ┌─────────────────────────────────────────────────────────────────────┐│   │
│  │  │ createNode(ARKUI_NODE_STACK)  → ArkUI_NodeHandle                    ││   │
│  │  │ setAttribute(handle, ARKUI_NODE_BACKGROUND_COLOR, &item)            ││   │
│  │  │ setAttribute(handle, ARKUI_NODE_OPACITY, &item)                     ││   │
│  │  │ setMeasuredSize(handle, width, height)                              ││   │
│  │  │ setLayoutPosition(handle, x, y)                                     ││   │
│  │  │ insertChildAt(parent, child, index)                                 ││   │
│  │  │ removeChild(parent, child)                                          ││   │
│  │  │ disposeNode(handle)                                                 ││   │
│  │  └─────────────────────────────────────────────────────────────────────┘│   │
│  └─────────────────────────────────────────────────────────────────────────┘   │
│                                                                                 │
└─────────────────────────────────────────────────────────────────────────────────┘
```

---

## 8. 直接绑定（Direct Binding）优化

### 8.1 传统流程 vs 直接绑定

| 阶段 | 传统流程 | 直接绑定流程 |
|------|----------|--------------|
| ShadowNode 创建 | JS: 仅创建 ShadowNode | JS→MAIN: 同时创建 ComponentInstance |
| commit | 生成 CREATE mutation | 跳过 CREATE mutation |
| INSERT | 生成 INSERT mutation | 跳过 INSERT mutation (已处理) |
| UPDATE | 全量更新 | 仅更新 layout |

### 8.2 直接绑定流程图

```
┌─────────────────────────────────────────────────────────────────────────────────┐
│                         Direct Binding 优化流程                                  │
├─────────────────────────────────────────────────────────────────────────────────┤
│                                                                                 │
│  传统流程 (多次线程切换)          直接绑定流程 (同步创建)                        │
│                                                                                 │
│  JS: ShadowNode 创建             JS: ShadowNode 创建                            │
│        ↓                               ↓                                        │
│  JS: commit()                    JS: schedulerDidRequestPreliminary             │
│        ↓                               ViewAllocation()                         │
│  JS: 生成 CREATE mutation              ↓                                        │
│        ↓                         JS→MAIN: runSyncTask() {                       │
│  →MAIN: handleMutation(CREATE)       ComponentInstance 创建                     │
│        ↓                               registry.insert()                        │
│  MAIN: ComponentInstance 创建    } ← 阻塞等待                                   │
│        ↓                               ↓                                        │
│  MAIN: ArkUI Node 创建           JS: schedulerDidAppendChild()                  │
│                                        ↓                                        │
│                                  JS→MAIN: runSyncTask() {                       │
│                                       parent.insertChild()                      │
│                                  }                                              │
│  缺点:                                 ↓                                        │
│  - 多次线程切换开销              JS: commit()                                   │
│  - mutation 序列化/反序列化            ↓                                        │
│  - 延迟较高                      →MAIN: handleMutation()                        │
│                                       ├─ CREATE: 跳过 (已创建)                  │
│                                       ├─ INSERT: 跳过 (已插入)                  │
│                                       └─ UPDATE: 仅更新 layout                  │
│                                                                                 │
│                                  优点:                                          │
│                                  - 减少 mutation 数量                           │
│                                  - 更快的初始渲染                               │
│                                  - 1500+ 视图可显著提升                         │
│                                                                                 │
└─────────────────────────────────────────────────────────────────────────────────┘
```

---

## 9. 关键数据结构总结

| 层级 | 数据结构 | 作用 | 线程 |
|------|----------|------|------|
| **React** | Fiber | 可中断的工作单位 | JS |
| **React** | Effect List | 待提交的副作用列表 | JS |
| **Fabric** | ShadowNode | 不可变的 UI 节点描述 | JS |
| **Fabric** | ShadowTree | 版本化的 Shadow 树 | JS |
| **Fabric** | ShadowTreeRevision | 版本快照 (number, rootNode) | JS |
| **Mounting** | ShadowView | ShadowNode 的轻量表示 | JS |
| **Mounting** | ShadowViewMutation | UI 变更指令 | JS→MAIN |
| **Mounting** | MountingTransaction | 打包的变更事务 | MAIN |
| **RNOH** | ComponentInstance | React 组件的 C++ 映射 | MAIN |
| **RNOH** | ArkUINode | ArkUI 节点的 C++ 包装 | MAIN |
| **ArkUI** | ArkUI_NodeHandle | 原生 ArkUI 节点句柄 | MAIN |

---

## 10. 线程模型总结

| 阶段 | 线程 | 关键操作 |
|------|------|----------|
| React 协调 | JS Thread | Fiber diff, beginWork/completeWork |
| ShadowTree 构建 | JS Thread | ShadowNode clone, commit |
| 布局计算 | JS Thread | Yoga 布局 |
| Diff 计算 | JS Thread | calculateShadowViewMutations |
| Mutation 应用 | MAIN Thread | handleMutation, ComponentInstance 更新 |
| ArkUI 渲染 | MAIN Thread | NodeApi 调用 |

### 关键切换点

1. **JS → MAIN**: `performOnMainThread()` 或 `runSyncTask()`
2. **Commit → Mount**: `MountingCoordinator::push()` + `pullTransaction()`
3. **ComponentInstance → ArkUI**: `getLocalRootArkUINode()` + `NodeApi`

---

## 11. 版本号管理总结

| 组件 | 版本类型 | 初始值 | 递增时机 | 作用 |
|------|--------|--------|---------|------|
| **ShadowTreeRevision** | `number` (int64_t) | 0 | commit 时 | 版本控制、冲突检测 |
| **ShadowNode** | `revision_` | 1 | clone 时 | 调试追踪 |
| **State** | `revision` | 1 | 创建新 State | 状态追踪 |

---

## 12. 关键文件位置

| 模块 | 文件 | 路径 |
|------|------|------|
| **ShadowNode** | ShadowNode.h/cpp | `ReactCommon/react/renderer/core/` |
| **ShadowTree** | ShadowTree.h/cpp | `ReactCommon/react/renderer/mounting/` |
| **ShadowView** | ShadowView.h/cpp | `ReactCommon/react/renderer/mounting/` |
| **Scheduler** | Scheduler.h/cpp | `ReactCommon/react/renderer/scheduler/` |
| **MountingCoordinator** | MountingCoordinator.h/cpp | `ReactCommon/react/renderer/mounting/` |
| **UIManager** | UIManager.h/cpp | `ReactCommon/react/renderer/uimanager/` |
| **MountingManager** | MountingManagerCAPI.h/cpp | `RNOH/` |
| **DirectMounting** | DirectMountingManager.h/cpp | `RNOH/` |
| **ComponentInstance** | ComponentInstance.h/cpp | `RNOH/` |
| **ArkUINode** | ArkUINode.h | `RNOH/arkui/` |
| **NodeApi** | NodeApi.h | `RNOH/arkui/` |

---

## 13. 性能优化要点

### 13.1 React 层优化
- 使用 `React.memo` 避免不必要的重渲染
- 正确使用 `key` 提高 Diff 效率
- 使用 `useMemo`/`useCallback` 缓存计算结果

### 13.2 Fabric 层优化
- ShadowNode 不可变性保证并发安全
- 版本号机制避免冲突
- 布局计算在 JS 线程完成

### 13.3 RNOH 层优化
- 直接绑定减少 mutation 数量
- `runSyncTask` 阻塞式同步确保创建顺序
- `finalizeMutationUpdates` 批量应用更新

### 13.4 ArkUI 层优化
- 使用 C-API 直接操作原生节点
- 避免频繁的属性设置
- 利用 `markDirty` 延迟布局计算

---

## 14. Fiber 节点类型 vs ShadowNode 节点类型对比

### 14.1 核心区别

| 维度 | Fiber Node | ShadowNode |
|------|------------|------------|
| **类型系统** | WorkTag (数字 0-27) | ComponentName (字符串) |
| **层级** | React Reconciler (JS) | Fabric Renderer (C++) |
| **数量** | 28 种类型 | 约 20+ 种具体组件 |
| **分类方式** | 按功能分类 | 按 UI 组件分类 |
| **定义位置** | ReactFabric-dev.js | C++ 头文件 (.h) |

### 14.2 Fiber WorkTag 类型 (完整 28 种)

```
┌────────────────────────────────────────────────────────────────────────────┐
│                         Fiber WorkTag 类型                                 │
├────────────────────────────────────────────────────────────────────────────┤
│                                                                            │
│  ★ Host 类型 (会生成 ShadowNode)                                           │
│  ├─ 3  HostRoot          → RootShadowNode                                 │
│  ├─ 5  HostComponent     → ViewShadowNode, ImageShadowNode, 等            │
│  ├─ 6  HostText          → RawTextShadowNode                              │
│  ├─ 26 HostHoistable     → (Web 特有)                                     │
│  └─ 27 HostSingleton     → (Web 特有)                                     │
│                                                                            │
│  ✗ 用户组件类型 (不生成 ShadowNode)                                        │
│  ├─ 0  FunctionComponent                                                  │
│  ├─ 1  ClassComponent                                                     │
│  ├─ 2  IndeterminateComponent                                             │
│  └─ 17 IncompleteClassComponent                                           │
│                                                                            │
│  ✗ 包装/优化类型 (不生成 ShadowNode)                                       │
│  ├─ 11 ForwardRef                                                         │
│  ├─ 14 MemoComponent                                                      │
│  ├─ 15 SimpleMemoComponent                                                │
│  └─ 16 LazyComponent                                                      │
│                                                                            │
│  ✗ 容器/结构类型 (不生成 ShadowNode)                                       │
│  ├─ 4  HostPortal                                                         │
│  ├─ 7  Fragment                                                           │
│  ├─ 8  Mode (StrictMode)                                                  │
│  └─ 21 ScopeComponent                                                     │
│                                                                            │
│  ✗ Context 类型 (不生成 ShadowNode)                                        │
│  ├─ 9  ContextConsumer                                                    │
│  └─ 10 ContextProvider                                                    │
│                                                                            │
│  ✗ 特殊功能类型 (不生成 ShadowNode)                                        │
│  ├─ 12 Profiler                                                           │
│  ├─ 13 SuspenseComponent                                                  │
│  ├─ 19 SuspenseListComponent                                              │
│  ├─ 22 OffscreenComponent                                                 │
│  ├─ 23 LegacyHiddenComponent                                              │
│  ├─ 24 CacheComponent                                                     │
│  └─ 25 TracingMarkerComponent                                             │
│                                                                            │
└────────────────────────────────────────────────────────────────────────────┘
```

### 14.3 ShadowNode 类型 (按 ComponentName)

```
┌────────────────────────────────────────────────────────────────────────────┐
│                    ShadowNode 类型 (ComponentName)                         │
├────────────────────────────────────────────────────────────────────────────┤
│                                                                            │
│  ★ 基础容器类                                                              │
│  ├─ "RootView"           → RootShadowNode                                 │
│  ├─ "View" / "RCTView"   → ViewShadowNode                                 │
│  └─ "SafeAreaView"       → SafeAreaViewShadowNode                         │
│                                                                            │
│  ★ 文本类                                                                  │
│  ├─ "Text"               → TextShadowNode                                 │
│  ├─ "Paragraph"          → ParagraphShadowNode                            │
│  ├─ "RawText"            → RawTextShadowNode (对应 HostText)              │
│  └─ "RCTVirtualText"     → (虚拟文本节点)                                 │
│                                                                            │
│  ★ 输入类                                                                  │
│  ├─ "TextInput"          → TextInputShadowNode                            │
│  ├─ "RCTSinglelineTextInputView"                                          │
│  ├─ "RCTMultilineTextInputView"                                           │
│  ├─ "AndroidTextInput"   → AndroidTextInputShadowNode                     │
│  └─ "Switch" / "AndroidSwitch" → SwitchShadowNode                         │
│                                                                            │
│  ★ 滚动类                                                                  │
│  ├─ "ScrollView" / "RCTScrollView" → ScrollViewShadowNode                 │
│  ├─ "RCTScrollContentView"                                                │
│  └─ "AndroidHorizontalScrollContentView"                                  │
│                                                                            │
│  ★ 媒体类                                                                  │
│  ├─ "Image" / "RCTImageView" → ImageShadowNode                            │
│  └─ "ActivityIndicatorView" / "RCTActivityIndicatorView"                  │
│                                                                            │
│  ★ 弹窗/覆盖类                                                             │
│  ├─ "ModalHostView" / "RCTModalHostView" → ModalHostViewShadowNode        │
│  └─ "InputAccessoryView" → InputAccessoryShadowNode                       │
│                                                                            │
│  ★ 其他                                                                    │
│  ├─ "PullToRefreshView" / "RCTRefreshControl"                             │
│  ├─ "AndroidProgressBar" → AndroidProgressBarShadowNode                   │
│  └─ "UnimplementedView"  → UnimplementedViewShadowNode                    │
│                                                                            │
└────────────────────────────────────────────────────────────────────────────┘
```

### 14.4 Fiber → ShadowNode 映射关系

```
┌─────────────────────────────────────────────────────────────────────────────┐
│                    Fiber → ShadowNode 类型映射                              │
├─────────────────────────────────────────────────────────────────────────────┤
│                                                                             │
│  Fiber (JS)                      ShadowNode (C++)                           │
│  ═══════════                     ═══════════════                            │
│                                                                             │
│  HostRoot (tag=3)                                                           │
│      └──────────────────────────→ RootShadowNode                           │
│                                   componentName: "RootView"                 │
│                                                                             │
│  HostComponent (tag=5)                                                      │
│      ├─ type="View" ────────────→ ViewShadowNode                           │
│      │                            componentName: "View"                     │
│      ├─ type="Text" ────────────→ ParagraphShadowNode                      │
│      │                            componentName: "Paragraph"                │
│      ├─ type="Image" ───────────→ ImageShadowNode                          │
│      │                            componentName: "Image"                    │
│      ├─ type="ScrollView" ──────→ ScrollViewShadowNode                     │
│      │                            componentName: "ScrollView"               │
│      ├─ type="TextInput" ───────→ TextInputShadowNode                      │
│      │                            componentName: "TextInput"                │
│      └─ type="XXX" ─────────────→ XXXShadowNode                            │
│                                   componentName: "XXX"                      │
│                                                                             │
│  HostText (tag=6)                                                           │
│      └──────────────────────────→ RawTextShadowNode                        │
│                                   componentName: "RawText"                  │
│                                                                             │
│  ─────────────────────────────────────────────────────────────────────────  │
│                                                                             │
│  FunctionComponent (tag=0)  ──╳──→ (不生成)                                │
│  ClassComponent (tag=1)     ──╳──→ (不生成)                                │
│  Fragment (tag=7)           ──╳──→ (不生成)                                │
│  ContextProvider (tag=10)   ──╳──→ (不生成)                                │
│  MemoComponent (tag=14)     ──╳──→ (不生成)                                │
│  SuspenseComponent (tag=13) ──╳──→ (不生成)                                │
│                                                                             │
└─────────────────────────────────────────────────────────────────────────────┘
```

### 14.5 ShadowNode 类继承结构

```
ShadowNode (基类)
    │
    ├── LayoutableShadowNode
    │       │
    │       └── YogaLayoutableShadowNode
    │               │
    │               └── ConcreteViewShadowNode<Name, Props, EventEmitter>
    │                       │
    │                       ├── ViewShadowNode
    │                       ├── ImageShadowNode
    │                       ├── ScrollViewShadowNode
    │                       ├── TextInputShadowNode
    │                       ├── ModalHostViewShadowNode
    │                       ├── SafeAreaViewShadowNode
    │                       ├── ParagraphShadowNode
    │                       └── ... (其他可视组件)
    │
    └── ConcreteShadowNode<Name, Props>
            │
            ├── RootShadowNode
            ├── RawTextShadowNode (无布局)
            └── TextShadowNode
```

### 14.6 映射规则总结

| Fiber WorkTag | 是否生成 ShadowNode | 映射结果 |
|---------------|---------------------|----------|
| **3 (HostRoot)** | ✅ 是 | `RootShadowNode` |
| **5 (HostComponent)** | ✅ 是 | 根据 `type` 属性映射到对应 `XXXShadowNode` |
| **6 (HostText)** | ✅ 是 | `RawTextShadowNode` |
| 0 (FunctionComponent) | ❌ 否 | - |
| 1 (ClassComponent) | ❌ 否 | - |
| 7 (Fragment) | ❌ 否 | - |
| 10 (ContextProvider) | ❌ 否 | - |
| 14 (MemoComponent) | ❌ 否 | - |
| 其他 22 种类型 | ❌ 否 | - |

**核心规则**：只有 3 种 Fiber 类型 (HostRoot, HostComponent, HostText) 会生成 ShadowNode，其余 25 种类型只是 React 内部的逻辑节点。

### 14.7 数量关系示例

```
示例组件树:
<App>                        ← FunctionComponent (无 ShadowNode)
  <ThemeProvider>            ← ContextProvider (无 ShadowNode)
    <View>                   ← HostComponent → ViewShadowNode ✓
      <Header />             ← FunctionComponent (无 ShadowNode)
        <View>               ← HostComponent → ViewShadowNode ✓
          <Text>Hello</Text> ← HostComponent + HostText → 2 个 ShadowNode ✓
      <Content />            ← FunctionComponent (无 ShadowNode)
        <Fragment>           ← Fragment (无 ShadowNode)
          <Image />          ← HostComponent → ImageShadowNode ✓
          <Button />         ← FunctionComponent (无 ShadowNode)
            <Pressable>      ← HostComponent → ViewShadowNode ✓
              <Text>OK</Text>← HostComponent + HostText → 2 个 ShadowNode ✓

Fiber 节点总数: 14 个
ShadowNode 总数: 8 个 (View, View, Text, RawText, Image, Pressable, Text, RawText)
比例约: 1.75:1 (取决于组件结构)
```

---

## 15. JS 动画与 Shadow Tree 更新分析

### 15.1 动画模式概述

React Native 提供两种动画驱动模式：

| 模式 | 配置 | 执行线程 | Shadow Tree 更新 |
|------|------|----------|------------------|
| **Native 驱动** | `useNativeDriver: true` | Native (Choreographer) | ❌ 不更新 |
| **JS 驱动** | `useNativeDriver: false` | JS (requestAnimationFrame) | ⚠️ 取决于架构 |

### 15.2 老架构 (Paper) JS 动画流程

```
┌─────────────────────────────────────────────────────────────────────────────────┐
│                    老架构 JS 动画流程 (useNativeDriver=false)                     │
├─────────────────────────────────────────────────────────────────────────────────┤
│                                                                                 │
│  JS Thread:                                                                     │
│  ┌────────────────────────────────────────────────────────────────────────┐    │
│  │  requestAnimationFrame (60fps)                                          │    │
│  │       ↓                                                                 │    │
│  │  TimingAnimation.onUpdate()                                             │    │
│  │       ↓                                                                 │    │
│  │  AnimatedValue._updateValue(value, flush=true)                          │    │
│  │       ↓                                                                 │    │
│  │  flushValue(rootNode) → 遍历 AnimatedNode 图                            │    │
│  │       ↓                                                                 │    │
│  │  AnimatedProps.update()                                                 │    │
│  │       ↓                                                                 │    │
│  │  setNativeProps(animatedValues) ────────────────────────────────────────┼───┐│
│  └─────────────────────────────────────────────────────────────────────────┘   ││
│                                                                                 ││
│  Native Thread:                                                                 ││
│  ┌─────────────────────────────────────────────────────────────────────────┐   ││
│  │                                                                          │◀──┘│
│  │  UIImplementation.synchronouslyUpdateViewOnUIThread()                   │    │
│  │       ↓                                                                  │    │
│  │  NativeViewHierarchyManager.updateProperties()                          │    │
│  │       ↓                                                                  │    │
│  │  ❌ 不经过 Shadow Tree！直接更新 Native View                            │    │
│  │                                                                          │    │
│  └──────────────────────────────────────────────────────────────────────────┘   │
│                                                                                 │
│  关键点:                                                                        │
│  • setNativeProps() 绕过 React 协调和 Shadow Tree                              │
│  • 直接调用 ViewManager.updateProperties() 更新原生视图                        │
│  • 动画期间 Fiber 状态与 Native 状态不同步（设计如此）                         │
│                                                                                 │
└─────────────────────────────────────────────────────────────────────────────────┘
```

**关键代码位置：**
- `Libraries/Animated/useAnimatedProps.js:134-137`
- `ReactAndroid/.../uimanager/UIImplementation.java:304-307`

### 15.3 新架构 (Fabric) JS 动画流程

```
┌─────────────────────────────────────────────────────────────────────────────────┐
│                    新架构 JS 动画流程 (useNativeDriver=false)                     │
├─────────────────────────────────────────────────────────────────────────────────┤
│                                                                                 │
│  JS Thread:                                                                     │
│  ┌────────────────────────────────────────────────────────────────────────┐    │
│  │  requestAnimationFrame (60fps)                                          │    │
│  │       ↓                                                                 │    │
│  │  TimingAnimation.onUpdate()                                             │    │
│  │       ↓                                                                 │    │
│  │  AnimatedValue._updateValue(value, flush=true)                          │    │
│  │       ↓                                                                 │    │
│  │  flushValue(rootNode) → AnimatedProps.update()                          │    │
│  │       ↓                                                                 │    │
│  │  ┌─────────────────────────────────────────────────────────────────┐    │    │
│  │  │  混合更新策略:                                                    │    │    │
│  │  │                                                                   │    │    │
│  │  │  每帧 (60fps):                                                    │    │    │
│  │  │  instance.setNativeProps(animatedValues) ─────────────────────────┼────┼───┐
│  │  │       ↓ 更新 Shadow Tree (C++)                                   │    │   │
│  │  │                                                                   │    │   │
│  │  │  每 48ms (~3帧):                                                  │    │   │
│  │  │  scheduleUpdate() → React Commit                                  │    │   │
│  │  │       ↓ 同步 Fiber 状态                                          │    │   │
│  │  └─────────────────────────────────────────────────────────────────┘    │   │
│  └─────────────────────────────────────────────────────────────────────────┘   │
│                                                                                 │
│  Native Thread:                                                                 │
│  ┌─────────────────────────────────────────────────────────────────────────┐   │
│  │                                                                          │◀──┘
│  │  FabricUIManager.synchronouslyUpdateViewOnUIThread()                    │
│  │       ↓                                                                  │
│  │  MountingManager.updateProps()                                          │
│  │       ↓                                                                  │
│  │  ✅ 更新 Shadow Tree (C++)                                              │
│  │       ↓                                                                  │
│  │  同步到 Native View                                                      │
│  │                                                                          │
│  └──────────────────────────────────────────────────────────────────────────┘   │
│                                                                                 │
└─────────────────────────────────────────────────────────────────────────────────┘
```

**关键代码（useAnimatedProps.js:145-167）：**
```javascript
// Fabric 实例 + setNativeProps 启用时的混合策略
instance.setNativeProps(node.__getAnimatedValue());  // 每帧直接更新

// 每 48ms 触发一次 React commit 保持 Fiber/Shadow 同步
if (timerRef.current != null) {
  clearTimeout(timerRef.current);
}
timerRef.current = setTimeout(() => {
  timerRef.current = null;
  scheduleUpdate();  // 触发 React 重渲染
}, 48);
```

**源码注释说明：**
> "React commit is not fast enough to drive animations. This is where setNativeProps comes in handy but the state between Fiber tree and Shadow tree needs to be kept in sync."

### 15.4 新旧架构 JS 动画性能对比

| 方面 | 老架构 (Paper) | 新架构 (Fabric) |
|------|---------------|-----------------|
| **每帧更新方式** | `setNativeProps()` 直接更新 View | `setNativeProps()` 更新 Shadow Tree |
| **Shadow Tree** | ❌ 完全不更新 | ✅ 每帧更新 (通过 setNativeProps) |
| **React 重渲染** | ❌ 无 | ⚠️ 每 48ms 一次 |
| **Fiber 同步** | 不需要 | 需要定期同步 |
| **额外开销** | 无 | Shadow Tree + 定期 React Commit |

### 15.5 Fabric JS 动画额外开销分析

```
老架构流程 (每帧):
  AnimatedValue 变化
  └── setNativeProps() → 直接更新 Native View
      └── 完成 ✅

新架构流程 (每帧):
  AnimatedValue 变化
  ├── setNativeProps() → 更新 Shadow Tree (C++)
  │   └── 同步到 Native View
  └── (每48ms) scheduleUpdate() → React Commit
      └── Fiber Reconciliation
      └── Shadow Tree Diff
      └── Mount Instructions
```

**额外开销来源：**
1. `setNativeProps` 需要更新 C++ Shadow Tree 节点
2. 每 48ms 触发一次完整的 React 重渲染
3. Fiber 和 Shadow Tree 需要保持同步

### 15.6 Native 驱动动画流程（新旧架构一致）

```
┌─────────────────────────────────────────────────────────────────────────────────┐
│                 Native 驱动动画流程 (useNativeDriver=true)                       │
├─────────────────────────────────────────────────────────────────────────────────┤
│                                                                                 │
│  Native Thread (Choreographer):                                                 │
│  ┌────────────────────────────────────────────────────────────────────────┐    │
│  │  NativeAnimatedModule.runUpdates(frameTimeNanos)                        │    │
│  │       ↓                                                                 │    │
│  │  AnimationDriver.runAnimationStep() → 计算当前帧值                      │    │
│  │       ↓                                                                 │    │
│  │  updateNodes() → BFS 遍历动画节点图                                     │    │
│  │       ↓                                                                 │    │
│  │  PropsAnimatedNode.updateView()                                         │    │
│  │       ↓                                                                 │    │
│  │  UIManager.synchronouslyUpdateViewOnUIThread()                          │    │
│  │       ↓                                                                 │    │
│  │  ❌ 不经过 Shadow Tree！直接更新 Native View                            │    │
│  └─────────────────────────────────────────────────────────────────────────┘    │
│                                                                                 │
│  关键代码 (PropsAnimatedNode.kt:85-113):                                        │
│  ┌────────────────────────────────────────────────────────────────────────┐    │
│  │  public fun updateView() {                                              │    │
│  │      // 构建属性 map                                                    │    │
│  │      for ((key, value) in propNodeMapping) {                            │    │
│  │          // ... 收集动画值                                              │    │
│  │      }                                                                  │    │
│  │      // 直接更新 View，不经过 Shadow Tree                               │    │
│  │      connectedViewUIManager?.synchronouslyUpdateViewOnUIThread(         │    │
│  │          connectedViewTag, propMap                                      │    │
│  │      )                                                                  │    │
│  │  }                                                                      │    │
│  └─────────────────────────────────────────────────────────────────────────┘    │
│                                                                                 │
└─────────────────────────────────────────────────────────────────────────────────┘
```

### 15.7 Fabric 特殊优化：跳过 Shadow Tree 恢复

**PropsAnimatedNode.kt:72-82：**
```kotlin
public fun restoreDefaultValues() {
    if (connectedViewTag == -1) {
        return
    }
    // Don't restore default values in Fabric.
    // "synchronouslyUpdateViewOnUIThread" will not have that impact
    // on Fabric, because the FabricUIManager doesn't have access
    // to the ShadowNode layer.
    if (getUIManagerType(connectedViewTag) == UIManagerType.FABRIC) {
        return  // ← Fabric 直接跳过 Shadow Tree 操作
    }
    // ... 老架构才需要处理 Shadow Tree 恢复
}
```

### 15.8 动画性能建议

| 场景 | 推荐方案 | 原因 |
|------|---------|------|
| **transform/opacity 动画** | `useNativeDriver: true` | 完全绕过 Shadow Tree，性能最优 |
| **布局属性动画** | Reanimated 3 (worklet) | UI 线程运行，无 JS↔Native 通信开销 |
| **必须用 JS 动画** | 接受性能开销 | Fabric 的 Shadow Tree 同步是架构要求 |
| **大量动画场景** | 考虑降低帧率或简化动画 | 减少每帧计算量 |

### 15.9 Shadow Tree 同步机制

**为什么 Fabric 需要同步？**
- Fabric 的 C++ Shadow Tree 是 UI 状态的唯一真实来源
- 动画绕过 Shadow Tree 会导致状态不一致
- 布局计算依赖 Shadow Tree 的准确状态

**同步时机：**
- Native 动画结束：`userDrivenScrollEnded()` 触发同步
- JS 动画：每 48ms 通过 `scheduleUpdate()` 触发 React Commit

**NativeAnimatedModule.java:267-271 注释：**
> "This method is used to notify the JS side that the user has stopped scrolling. With natively driven animation, we might have to force a resync between the Shadow Tree and the Native Tree. This is because with natively driven animation, the Shadow Tree is bypassed and it can have stale information on the layout of the native views."

### 15.10 动画相关关键文件

| 模块 | 文件 | 作用 |
|------|------|------|
| **JS 动画驱动** | `Libraries/Animated/animations/TimingAnimation.js` | requestAnimationFrame 驱动 |
| **动画值** | `Libraries/Animated/nodes/AnimatedValue.js` | 值更新与 flush |
| **属性映射** | `Libraries/Animated/nodes/AnimatedProps.js` | 动画值到组件属性 |
| **React Hook** | `Libraries/Animated/useAnimatedProps.js` | Fabric 混合更新策略 |
| **Native 模块** | `ReactAndroid/.../animated/NativeAnimatedModule.java` | Native 动画协调 |
| **节点管理** | `ReactAndroid/.../animated/NativeAnimatedNodesManager.java` | 动画图遍历更新 |
| **属性应用** | `ReactAndroid/.../animated/PropsAnimatedNode.kt` | 属性更新到 View |
| **Fabric 更新** | `ReactAndroid/.../fabric/FabricUIManager.java` | synchronouslyUpdateViewOnUIThread |

### 15.11 总结：JS 动画是否更新 Shadow Tree

| 架构 | 动画模式 | Shadow Tree 更新 | 性能影响 |
|------|----------|------------------|----------|
| **老架构 (Paper)** | `useNativeDriver: false` | ❌ 不更新 | 较好 |
| **老架构 (Paper)** | `useNativeDriver: true` | ❌ 不更新 | 最好 |
| **新架构 (Fabric)** | `useNativeDriver: false` | ✅ 每帧更新 + 每48ms React Commit | 较差 |
| **新架构 (Fabric)** | `useNativeDriver: true` | ❌ 不更新 | 最好 |

**结论：**
- 老架构 JS 动画 **不更新** Shadow Tree，通过 `setNativeProps` 直接操作 Native View
- 新架构 JS 动画 **会更新** Shadow Tree，并且每 48ms 触发一次 React Commit 同步 Fiber 状态
- 新架构 JS 动画性能比老架构差，这是架构一致性的代价
- **生产环境应尽量使用 `useNativeDriver: true` 或 Reanimated**

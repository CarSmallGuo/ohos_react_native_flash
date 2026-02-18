# DirectBinding 端到端渲染性能瓶颈分析

## 端到端流水线全景

```
[JS Thread]                      [Main Thread / UITicker]              [Main Thread / flush]
─────────────────────────────── ──────────────────────────────────── ───────────────────────────────
① JSI createNode lambda          ③ onUITick 帧间空闲                  ⑤ flushOperations
   ├─ instanceHandleFromValue       ├─ popFrontCreateBatch               ├─ stopAsyncProcessing
   ├─ uiManager->createNode ★★★    ├─ createNodeLightweight ★★          ├─ applyLayoutToNode (预创建)
   │   ├─ descriptorRegistry.at     │   ├─ factory->create ★★★          ├─ flush() 缓冲区交换
   │   ├─ createFamily              │   │   └─ FlexNode() ★★            ├─ handleOperation (剩余)
   │   ├─ cloneProps ★★★★           │   ├─ registry->insert             │   ├─ createNode (full) ★★★
   │   └─ createShadowNode          │   ├─ setProps                     │   ├─ appendChild ★
   ├─ needsNativeNode (轻)          │   ├─ setState                     │   └─ updateProps
   ├─ DEBUG LOG ★★                  │   └─ setEventEmitter              └─ [首屏渲染完成]
   ├─ pushCreate → 双缓冲           └─ pushBackCreateBatch (帧不足)
   ├─ startAsyncProcessing
   └─ valueFromShadowNode
```

## 各阶段耗时拆解（以 View 组件为例，单节点）

### 阶段 1: JSI 层 createNode（JS 线程，~300-800μs/节点）

| 步骤 | 耗时估算 | 瓶颈等级 | 说明 |
|------|:---:|:---:|------|
| `instanceHandleFromValue` | ~5μs | 低 | JSI 值提取 |
| **`uiManager->createNode()`** | **~200-500μs** | **★★★★** | 最大瓶颈 |
| → `descriptorRegistry.at(name)` | ~5μs | 低 | 哈希表查找 |
| → `createFamily()` | ~10μs | 低 | shared_ptr 分配 |
| → **`cloneProps(RawProps)`** | **~150-400μs** | **★★★★** | RawProps 解析 → ViewProps 构造 |
| → `createInitialState()` | ~5μs | 低 | |
| → `createShadowNode()` | ~20μs | 低 | ShadowNode 分配 |
| `needsNativeNodeForDirectBinding` | ~0.1μs | 忽略 | FormsView 快速路径 |
| **DEBUG LOG 块 (L356-371)** | **~20-50μs** | **★★** | `dynamic_pointer_cast` + 字符串格式化 |
| `pushCreate()` → 双缓冲 | ~1μs | 忽略 | try_lock + vector push |
| `valueFromShadowNode` | ~10μs | 低 | JSI 对象包装 |

**瓶颈 #1：`cloneProps(RawProps)` 是 JS 线程上最大的开销**，它遍历 JS 传入的所有属性并逐个解析为 C++ 结构（UIManager.cpp L84）。这是 React Native Fabric 架构的固有开销，DirectBinding 也无法绕过。

### 阶段 2: 异步预创建（主线程 UITicker，~250μs/节点）

| 步骤 | 耗时估算 | 瓶颈等级 | 说明 |
|------|:---:|:---:|------|
| `popFrontCreateBatch()` | ~2μs | 忽略 | 无锁读 or 短暂 swap |
| **`factory->create()`** | **~100-200μs** | **★★★** | 第二大瓶颈 |
| → delegate 遍历 | ~5μs | 低 | 工厂模式分派 |
| → **`ViewComponentInstance()`** | **~80-150μs** | **★★★** | 构造函数 |
| → → **`FlexNode()`** | **~50-100μs** | **★★** | ArkUI C-API 节点创建 |
| → → → `ARKUI_NODE_FLEX` 创建 | ~30-60μs | ★★ | C-API `OH_ArkUI_NodeAPI->createNode` |
| → → → `OH_ArkUI_NodeUtils_GetNodeUniqueId` | ~10μs | ★ | Inspector ID |
| → → → `applyFlexOptions` | ~5μs | 低 | `setAttribute(NODE_FLEX_OPTION)` |
| → → → `registerNodeEvent` x2 | ~10μs | 低 | Hover + ZIndex |
| → `onCreate()` | ~5μs | 低 | 虚函数回调 |
| `registry->insert()` | ~2μs | 忽略 | 哈希表插入 |
| `setProps()` | ~30-50μs | ★ | Props 应用到组件 |
| `setState()` | ~5μs | 低 | |
| `setEventEmitter()` | ~2μs | 忽略 | |

**瓶颈 #2：`FlexNode` 构造 = ArkUI C-API 节点创建**，每次创建都要跨 FFI 调用 ArkUI 内核分配原生节点。

### 阶段 3: flush 阶段（主线程，依赖预创建命中率）

| 步骤 | 耗时估算 | 瓶颈等级 | 说明 |
|------|:---:|:---:|------|
| `applyLayoutToNode()` x N | ~50-100μs/节点 | ★★ | 预创建节点的延迟布局 |
| `flush()` 缓冲区交换 | ~5μs | 忽略 | 原子操作 + swap |
| **剩余 CREATE** (miss 的) | **~700μs/节点** | **★★★** | 完整 createNode（含布局） |
| `appendChild` | ~30-50μs/节点 | ★ | `insertChild` + ArkUI 树操作 |
| `updateProps` | ~30-100μs/节点 | ★ | 属性更新 |

### 阶段 4: 日志开销（全流程，★★ 显著）

热路径上的 `LOG(INFO)` 数量统计：

| 文件 | 热路径 LOG(INFO) | 影响 |
|------|:---:|------|
| UIManagerBinding.cpp createNode | **3-4条**/节点 | DEBUG 块含 `dynamic_pointer_cast` |
| DirectNodeManager handleOperation | **1条**/操作 | 每个操作都有字符串格式化 |
| FlexNode 构造 | **1条**/节点 | 含 `reinterpret_cast` 格式化 |
| ViewComponentInstance 构造 | **1条**/节点 | |

对 100 节点的首屏：约 **500-700 条 LOG(INFO)**，估算额外开销 **5-15ms**。

## 100 节点首屏渲染总耗时估算

| 阶段 | 位置 | 耗时 | 占比 |
|------|------|:---:|:---:|
| ShadowNode 创建（含 cloneProps） | JS 线程 | ~40-60ms | **35-40%** |
| ComponentInstance 预创建 | 主线程 UITicker | ~25-35ms | **20-25%** |
| flush 布局 + 剩余操作 | 主线程 | ~15-25ms | **15-20%** |
| appendChild 树组装 | 主线程 | ~5-8ms | **5%** |
| LOG(INFO) 日志开销 | 全流程 | ~5-15ms | **10-15%** |
| 其他（队列/锁/调度） | 全流程 | ~2-5ms | **3%** |
| **总计** | | **~90-150ms** | |

## 优化建议（按投入产出比排序）

### P0: 清理热路径日志（预计收益 10-15%，改动极小）

UIManagerBinding.cpp 的 DEBUG 块（L356-371）在**每个 createNode** 上执行 `dynamic_pointer_cast` + 多次字符串格式化：

```cpp
// 🔥 这个 DEBUG 块应该用 DLOG 或完全移除
auto viewProps = std::dynamic_pointer_cast<const ViewProps>(props);  // 10-50ns RTTI
if (viewProps) {
    LOG(INFO) << "[UIManagerBinding::pushCreate] tag=" << ...  // ~10-20μs 字符串格式化
}
```

DirectNodeManager 的 `handleOperation` 每个操作都打 LOG(INFO)。

**建议**：将热路径的 `LOG(INFO)` 全部改为 `DLOG(INFO)`（仅 debug 构建输出），或加 `VLOG(1)` 等级控制。

### P1: 消除 JS 线程上 ShadowNode 的冗余开销（预计收益 15-25%）

#### 1.1 问题背景

当前 DirectBinding 模式下，`UIManagerBinding::createNode` lambda 仍然调用完整的 `uiManager->createNode()`，而该方法内部执行了一系列 **在 DirectBinding 模式下永远不会被使用** 的操作。

DirectBinding 的核心切断点在 `completeRoot` — 它**不调用 `completeSurface()`**，因此：
- 不会触发 `ShadowTree.commit()` → 不会执行 Yoga 布局
- 不会触发 Diff → 不会走 MountingManager 挂载流程
- ShadowNode 树仅用于 `node->getChildren()` 递归遍历和 `needsNativeNodeForDirectBinding` 判断

#### 1.2 当前 `UIManager::createNode` 完整调用链分析

```cpp
// UIManager.cpp L219-265
std::shared_ptr<ShadowNode> UIManager::createNode(...) {
  // ① 组件描述符查找（必须保留）
  auto& componentDescriptor = componentDescriptorRegistry_->at(name);      // ~5μs

  // ② 创建 ShadowNodeFamily（DirectBinding 不需要）
  auto family = componentDescriptor.createFamily(                          // ~30-50μs ★
      {tag, surfaceId, std::move(instanceHandle)});
    // └─ make_shared<ConcreteEventEmitter>                                // ~10μs
    //     └─ make_shared<EventTarget>(instanceHandle, surfaceId)          // ~5μs
    // └─ make_shared<ShadowNodeFamily>(fragment, eventEmitter, ...)       // ~15μs

  // ③ 解析 Props（必须保留 - DirectBinding 需要 Props）
  const auto props = componentDescriptor.cloneProps(                       // ~150-400μs ★★★★
      propsParserContext, nullptr, std::move(rawProps));

  // ④ 创建初始 State（大多数组件返回 nullptr）
  const auto state = componentDescriptor.createInitialState(props, family);// ~5μs

  // ⑤ 创建 ShadowNode（DirectBinding 不需要完整构造）
  auto shadowNode = componentDescriptor.createShadowNode(                  // ~40-80μs ★★
      ShadowNodeFragment{.props = props, .children = ..., .state = state},
      family);
    // └─ make_shared<ViewShadowNode>(fragment, family, traits)
    //     └─ ConcreteViewShadowNode → BaseShadowNode
    //         └─ YogaLayoutableShadowNode 构造:                           // ~30-60μs ★★
    //             ├─ yogaConfig_ 初始化 + initializeYogaConfig             // ~5μs
    //             ├─ yogaNode_ 初始化（yoga::Node 构造）                    // ~10μs
    //             ├─ YGNodeSetContext / MeasureFunc / BaselineFunc          // ~3μs
    //             ├─ updateYogaProps()                                      // ~10μs
    //             │   └─ applyAliasedProps → yogaNode_.setStyle()
    //             └─ updateYogaChildren() + ensureConsistency()             // ~2μs
    //     └─ initialize()
    //         └─ display/zIndex traits 设置                                // ~1μs
    // └─ adopt(*shadowNode)                                               // ~1μs

  // ⑥ 委托通知（DirectBinding 不需要）
  if (delegate_) delegate_->uiManagerDidCreateShadowNode(*shadowNode);     // ~2μs
  if (leakChecker_) leakChecker_->uiManagerDidCreateShadowNodeFamily(...); // ~1μs

  return shadowNode;
}
```

#### 1.3 DirectBinding 实际使用的数据

从 `UIManagerBinding.cpp` 的 createNode lambda (L342-388) 中，DirectBinding 从 ShadowNode 提取以下数据传入 `pushCreate`：

```cpp
directNodeManager->pushCreate(
    shadowNode->getTag(),              // ← Tag（来自入参）
    shadowNode->getSurfaceId(),        // ← SurfaceId（来自入参）
    shadowNode->getComponentName(),    // ← 来自 ComponentDescriptor
    shadowNode->getComponentHandle(),  // ← 来自 ComponentDescriptor
    shadowNode->getProps(),            // ← 来自 cloneProps() ★ 必须保留
    shadowNode->getState(),            // ← 来自 createInitialState()
    shadowNode->getEventEmitter());    // ← 来自 createFamily() 内部创建
```

此外，`appendChild` 和 `completeRoot` 中使用了：
- `node->getTag()` — 获取 Tag
- `node->getChildren()` — 递归遍历子节点（由 `appendChild` 建立）
- `needsNativeNodeForDirectBinding(node)` — 检查 ShadowNodeTraits（FormsView）+ Props（容器布局属性）
- `valueFromShadowNode()` — 将 ShadowNode 包装为 JSI 对象返回给 JS（JS 侧后续 clone/appendChild 操作依赖这个引用）

`cloneNodeWithNewProps` (L532-546) 中：
```cpp
auto clonedNode = uiManager->cloneNode(*shadowNodeFromValue(...), nullptr, RawProps(runtime, arguments[1]));
directNodeManager->pushUpdateProps(clonedNode->getTag(), clonedNode->getProps());
```
这里依赖 `cloneNode` 正确累积 Props。

#### 1.4 不可消除的部分

| 步骤 | 原因 | 耗时 |
|------|------|:---:|
| `componentDescriptorRegistry_->at(name)` | 获取 ComponentDescriptor，所有后续操作依赖它 | ~5μs |
| `cloneProps(RawProps)` | DirectBinding 必须有 Props 才能 `pushCreate` | ~150-400μs |
| `createInitialState()` | 部分组件有初始 State（如 ScrollView/TextInput）| ~5μs |
| ShadowNode Traits 获取 | `needsNativeNodeForDirectBinding` 需要 `FormsView` trait | ~0.1μs |
| `valueFromShadowNode()` 返回值 | JS 侧后续 clone/appendChild 操作需要持有 ShadowNode 引用 | ~10μs |
| `appendChild` 建立父子关系 | `completeRoot` 中 `node->getChildren()` 递归遍历依赖此关系 | - |

#### 1.5 可消除的部分（冗余开销）

| 步骤 | 在 DirectBinding 中为何冗余 | 可节省耗时 |
|------|------|:---:|
| **`createFamily()`** | Family 用于 ShadowTree commit/diff 流程，DirectBinding 不 commit | **~30-50μs** |
| → `make_shared<EventTarget>` | commit 时用于事件路由，DirectBinding 通过 ComponentInstance 路由事件 | ~5μs |
| → `make_shared<ConcreteEventEmitter>` | 同上，但注意 `pushCreate` 传了 `getEventEmitter()`... | ~10μs |
| → `make_shared<ShadowNodeFamily>` | 包含 parent 指针、mounted 标记等，均不使用 | ~15μs |
| **Yoga 节点初始化** | DirectBinding 用 ArkUI FlexNode 做布局，不走 Yoga | **~30-60μs** |
| → `yoga::Config` 初始化 | Yoga 专用配置 | ~5μs |
| → `yoga::Node` 构造 | Yoga 布局节点 | ~10μs |
| → `updateYogaProps()` | 将 Props 同步到 Yoga style | ~10μs |
| → `updateYogaChildren()` | Yoga 子节点同步 | ~2μs |
| `delegate_->uiManagerDidCreateShadowNode` | 用于原有 MountingManager 流程 | ~2μs |
| `leakChecker_` 注册 | debug 功能 | ~1μs |
| **fallbackDescriptor 二次 cloneProps** | 仅 UnimplementedView 场景才触发 | 通常 0μs |

**每节点可节省：~60-110μs（占 createNode 总耗时的 20-35%）**

#### 1.6 关键难点：EventEmitter 的来源问题

`pushCreate` 需要传入 `eventEmitter`，当前 EventEmitter 是在 `createFamily()` 内部创建的：

```cpp
// ConcreteComponentDescriptor::createFamily() (ConcreteComponentDescriptor.h L168-176)
ShadowNodeFamily::Shared createFamily(const ShadowNodeFamilyFragment& fragment) const override {
    auto eventEmitter = std::make_shared<const ConcreteEventEmitter>(
        std::make_shared<EventTarget>(fragment.instanceHandle, fragment.surfaceId),
        eventDispatcher_);
    return std::make_shared<ShadowNodeFamily>(fragment, std::move(eventEmitter), eventDispatcher_, *this);
}
```

如果要跳过 `createFamily()`，需要单独创建 EventEmitter，或者确认 DirectBinding 是否真正使用了来自 ShadowNode 的 EventEmitter（而非 ComponentInstance 自己创建的）。

#### 1.7 关键难点：cloneNode 对 ShadowNode 完整性的依赖

`cloneNodeWithNewProps` (L535-538) 调用 `uiManager->cloneNode()`，内部执行：

```cpp
// UIManager::cloneNode
auto& componentDescriptor = componentDescriptorRegistry_->at(
    sourceShadowNode.getComponentHandle());
// ...
return componentDescriptor.cloneShadowNode(sourceShadowNode, fragment);
```

`cloneShadowNode` 内部 (ConcreteComponentDescriptor.h L76-84)：
```cpp
auto shadowNode = std::make_shared<ShadowNodeT>(sourceShadowNode, fragment);
```

这调用 `YogaLayoutableShadowNode` 的**拷贝构造函数** (L94-160)，它会：
- 拷贝 `yogaNode_`（从源节点）
- `updateYogaChildrenOwnersIfNeeded()`
- 如有新 Props：`updateYogaProps()`
- 如有新 children：`updateYogaChildren()`

如果 `createNode` 阶段就跳过了 Yoga 初始化，后续 `cloneNode` 的拷贝构造也会出问题（拷贝一个未初始化的 Yoga 节点）。

#### 1.8 方案选型

##### 方案 A：轻量 `createNodeForDirectBinding()`（推荐度 ★★★）

在 `UIManager` 中新增轻量版创建方法，只做 `cloneProps` + 最小化 ShadowNode 构造：

```cpp
// UIManager.h 新增
std::shared_ptr<ShadowNode> createNodeForDirectBinding(
    Tag tag, const std::string& name, SurfaceId surfaceId,
    RawProps rawProps, InstanceHandle::Shared instanceHandle) const;
```

**优点**：收益最大，可跳过 Yoga 初始化
**缺点**：需要修改 UIManager 层（RN 核心代码），维护成本高；需要处理 cloneNode 兼容性问题
**风险**：`cloneNode` 依赖完整的 ShadowNode；`measure/getBoundingClientRect` 等 DOM API 可能在 DirectBinding 模式下被调用（虽然当前 `getCurrentRevision` 会返回 nullptr）

##### 方案 B：条件跳过 `createFamily` + Yoga 初始化（推荐度 ★★★★）

在 `ConcreteComponentDescriptor` 层面引入 DirectBinding 标志，创建时跳过部分初始化：

```cpp
// 修改 UIManager::createNode，传入 isDirectBinding 标志
auto family = isDirectBinding
    ? createMinimalFamily(tag, surfaceId, instanceHandle, componentDescriptor)  // 轻量版
    : componentDescriptor.createFamily({tag, surfaceId, std::move(instanceHandle)});

auto shadowNode = componentDescriptor.createShadowNode(fragment, family);
// ShadowNode 构造内部通过 trait 判断是否跳过 Yoga
```

**优点**：更细粒度控制，ShadowNode 仍然是完整的对象（cloneNode 安全）
**缺点**：需要修改 ShadowNode 构造逻辑，引入条件分支
**风险**：中等，Yoga 节点虽未初始化但仍存在（占用内存）

##### 方案 C：延迟 ShadowNode 创建到需要时（推荐度 ★★）

在 `UIManagerBinding` 的 createNode lambda 中，DirectBinding 模式下只解析 Props，不创建 ShadowNode。用一个轻量包装对象替代，仅在 `appendChild`/`cloneNode` 需要时才 lazily 创建完整 ShadowNode。

**优点**：理论收益最大
**缺点**：需要大量改造 JSI 绑定层，`valueFromShadowNode` 等依赖完整 ShadowNode；所有消费 ShadowNode 的地方都要改
**风险**：高，改动面太广

##### 方案 D：跳过 Yoga 布局属性同步（推荐度 ★★★★★ — 最佳性价比）

保持 ShadowNode 完整创建流程不变，但在 `YogaLayoutableShadowNode` 构造函数中，通过 trait 或标志跳过 `updateYogaProps()` 和 `updateYogaChildren()`：

```cpp
YogaLayoutableShadowNode::YogaLayoutableShadowNode(
    const ShadowNodeFragment& fragment,
    const ShadowNodeFamily::Shared& family,
    ShadowNodeTraits traits)
    : LayoutableShadowNode(fragment, family, traits),
      yogaConfig_(FabricDefaultYogaLog),
      yogaNode_(&initializeYogaConfig(yogaConfig_)) {
  YGNodeSetContext(&yogaNode_, this);

  // ... MeasureFunc / BaselineFunc 设置 ...

  // 🔥 DirectBinding 优化：跳过 Yoga props/children 同步
  // 因为 DirectBinding 使用 ArkUI FlexNode 做布局，Yoga 节点永远不会被 layout
  if (!traits.check(ShadowNodeTraits::Trait::DirectBindingMode)) {  // 新增 trait
    updateYogaProps();     // ~10μs
    updateYogaChildren();  // ~2μs
  }

  ensureConsistency();
}
```

同时在 clone 构造函数中做同样跳过。

**优点**：
- 改动极小（仅 YogaLayoutableShadowNode 构造函数 + trait 定义）
- ShadowNode 对象完整存在，`cloneNode`/`appendChild`/`getChildren()` 全部正常
- 不影响 `cloneProps` 流程（Props 仍然正确解析）
- 单节点可节省 ~12μs（updateYogaProps + updateYogaChildren），100 节点 ~1.2ms

**缺点**：收益相对有限（仅占 Yoga 初始化的一部分）
**风险**：极低

##### 方案 E：完全绕过 `createFamily` 中的 EventEmitter（推荐度 ★★★）

DirectBinding 模式下 `pushCreate` 传入的 `eventEmitter` 来自 `ShadowNodeFamily`，但 ComponentInstance 实际使用自己的 EventEmitter（通过 `setEventEmitter` 设置）。可以验证后传 nullptr。

**每节点可节省**：~20-30μs（`EventTarget + ConcreteEventEmitter` 的 make_shared）

#### 1.9 推荐实施路径

| 阶段 | 方案 | 节省/节点 | 100节点节省 | 改动量 | 风险 |
|:---:|------|:---:|:---:|:---:|:---:|
| **第一步** | **方案 D: 跳过 Yoga 布局同步** | ~12μs | ~1.2ms | 极小 | 极低 |
| 第二步 | 方案 E: 轻量 EventEmitter | ~25μs | ~2.5ms | 小 | 低 |
| 第三步 | 方案 B: 条件跳过 createFamily | ~35μs | ~3.5ms | 中 | 中 |
| 合计 | D + E + B | **~72μs** | **~7.2ms** | 中 | 中 |

**注意**：上述节省是相对于 `createNode` 中 `cloneProps` 之外的部分（~100-200μs）而言。`cloneProps` 本身占 150-400μs，是无法跳过的（DirectBinding 需要 Props）。因此 P1 的实际总收益约为 JS 线程 createNode 总耗时的 **10-20%**，折合首屏总耗时的 **4-8%**。

与之前粗估的 15-25% 相比有所收窄，原因是：
1. `cloneProps` 占比太大且不可跳过
2. `createFamily` + Yoga 初始化虽然冗余，但绝对值不算巨大（~70μs vs cloneProps 的 ~250μs）
3. ShadowNode 仍需保留（JSI 引用、getChildren 遍历），无法完全消除

### P1.5: cloneProps 管线深度分析 — 与原生 C-API 协同优化（预计收益 15-30%）

`cloneProps` 占 `createNode` 总耗时的 **50-60%**（~150-400μs），是 **整条管线中最大的单点瓶颈**。前述 P1 方案无法优化此部分。本节深入剖析其内部处理内容，分析与原生 C-API 层协同优化的可能性。

#### 1.5.1 cloneProps 完整处理链路

```
ConcreteComponentDescriptor::cloneProps(context, nullptr, rawProps)
│
├─ 快速路径：props==null && rawProps.isEmpty() → return defaultSharedProps()  // ~0μs
│
├─ filterRawProps (如果组件实现了 RawPropsFilterable)                         // ~1μs
│
├─ ★★★ rawProps.parse(rawPropsParser_)                                       // ~60-150μs
│   └─ RawPropsParser::preparse(rawProps)    [JSI 模式]
│       ├─ object = rawProps.value_.asObject(runtime)                         // 1次 JSI 调用
│       ├─ names = object.getPropertyNames(runtime)                          // 1次 JSI 调用
│       └─ for each property (i = 0..count):                                 // N次循环
│           ├─ name = names.getValueAtIndex(runtime, i)                      // 1次 JSI
│           │       .getString(runtime)                                      // 1次 JSI
│           │       .utf8(runtime)                                           // 1次 JSI
│           ├─ keyIndex = nameToIndex_.at(name)                              // 哈希查找 O(1)
│           ├─ value = object.getProperty(runtime, nameValue)                // 1次 JSI
│           └─ ★★ jsi::dynamicFromValue(runtime, value)                      // 递归转换
│               ├─ 基本类型(bool/number/string): 直接转换                     // ~0.5μs
│               └─ 对象/数组: getPropertyNames + 逐属性递归                    // ~5-20μs
│
├─ ★★★ ShadowNodeT::Props(context, rawProps, props)  构造函数链                // ~80-250μs
│   │
│   │  [新模式 enableCppPropsIteratorSetter=true]:
│   │  ├─ 先用 sourceProps 拷贝构造 Props 空壳                                // ~5μs
│   │  ├─ 遍历 folly::dynamic items:
│   │  │   for (auto& pair : dynamic.items()):
│   │  │       setProp(context, HASH(name), name, RawValue(pair.second))
│   │  │       └─ BaseViewProps::setProp                                     // hash switch 分发
│   │  │           ├─ YogaStylableProps::setProp → Props::setProp            // 链式调用
│   │  │           ├─ AccessibilityProps::setProp
│   │  │           └─ switch(hash): opacity/backgroundColor/shadow/...
│   │  └─ return props
│   │
│   │  [旧模式 enableCppPropsIteratorSetter=false]:
│   │  └─ ViewProps → BaseViewProps → YogaStylableProps → Props 构造函数链
│   │      └─ YogaStylableProps 构造函数:                                     // ★★★ 最重
│   │          ├─ ~60+ 个 convertRawProp() 调用                               // 每个 ~1-3μs
│   │          │   direction, flexDirection, justifyContent, alignContent,
│   │          │   alignItems, alignSelf, position, flexWrap, overflow, display,
│   │          │   flex, flexGrow, flexShrink, flexBasis,
│   │          │   margin × 12 变体, padding × 12 变体, position × 12 变体,
│   │          │   width, height, minWidth, maxWidth, minHeight, maxHeight,
│   │          │   aspectRatio, boxSizing, ...
│   │          └─ convertRawPropAliases()                                    // 别名处理
│   │      └─ BaseViewProps: ~20 个 convertRawProp()
│   │          opacity, backgroundColor, shadow*, transform, border*, ...
│   │      └─ AccessibilityProps: ~10 个 convertRawProp()
│   │
│   └─ return shared_ptr<Props>
│
└─ 总计: ~150-400μs/节点
```

#### 1.5.2 各子阶段耗时拆解

| 子阶段 | 耗时估算 | 占比 | 说明 |
|--------|:---:|:---:|------|
| **preparse: JSI 属性遍历** | ~30-60μs | 20-25% | 每属性 ~5 次 JSI round-trip |
| **preparse: `dynamicFromValue`** | ~30-80μs | 20-30% | JSI→`folly::dynamic` 递归转换 |
| **Props 构造: YogaStylableProps** | ~40-100μs | 25-35% | ~60+ 个 `convertRawProp`，即使大部分未设置也要查找 |
| **Props 构造: BaseViewProps** | ~15-40μs | 10-15% | ~20 个视觉属性解析 |
| **Props 构造: AccessibilityProps** | ~5-15μs | 5% | ~10 个无障碍属性 |
| `shared_ptr` 分配 / 析构 | ~5-10μs | 3% | Props 对象本身 |

**关键发现**：

1. **JSI 调用次数**：一个典型 View 有 ~10-15 个 JS 属性，但 preparse 阶段需要 **~50-75 次 JSI 调用**（每个属性 5 次：getValueAtIndex + getString + utf8 + getProperty + dynamicFromValue 内部）
2. **YogaStylableProps 空转问题**（旧模式）：即使 JS 只传了 3 个 yoga 属性（如 `flex: 1, padding: 10, margin: 5`），构造函数仍然执行 **60+ 次 `convertRawProp`** 查找，大部分返回默认值但有查找开销
3. **重复数据转换**：JS 属性值经历 `JSI Value → folly::dynamic → Props C++ struct → ArkUI C-API` 共 **3 次格式转换**

#### 1.5.3 原生端消费方式分析

DirectBinding 原生端消费 Props 有两条路径：

**路径 A — 视觉属性** (`CppComponentInstance::onPropsChanged`):
```cpp
// 从 typed ViewProps 字段读取，diff old vs new，调用 ArkUI Node setter
if (*(props->backgroundColor) != *(old->backgroundColor))
    localRoot.setBackgroundColor(props->backgroundColor);   // → ArkUI C-API
if (props->shadowColor != old->shadowColor || ...)
    localRoot.setShadow(props->shadowColor, ...);           // → ArkUI C-API
localRoot.setOpacity(props->opacity);                       // → ArkUI C-API
localRoot.setTransform(transform, ...);                     // → ArkUI C-API
// ... 约 15 个属性的 diff + apply
```

**路径 B — 布局属性** (`DirectNodeLayoutHelper`):
```cpp
// 从 ViewProps::yogaStyle (yoga::Style) 读取，直接调用 ArkUI Flex 属性
const auto& yogaStyle = viewProps->yogaStyle;
// margin, padding, flexDirection, justifyContent, alignItems, flexGrow, flexShrink, ...
DirectNodeLayoutHelper::applyMarginToNode(arkNode, *viewProps);    // → ArkUI C-API
DirectNodeLayoutHelper::applyPaddingToNode(arkNode, *viewProps);   // → ArkUI C-API
DirectNodeLayoutHelper::applyFlexItemPropertiesToNode(arkNode, *viewProps); // → ArkUI C-API
DirectNodeLayoutHelper::applyFlexContainerPropertiesToNode(arkNode, *viewProps); // → ArkUI C-API
```

**问题**：整条数据流经历了 **不必要的中间层**：

```
当前管线（3次转换）:
JSI Value ──[dynamicFromValue]──→ folly::dynamic ──[convertRawProp]──→ ViewProps C++ struct ──[onPropsChanged/LayoutHelper]──→ ArkUI C-API

理想管线（1次转换）:
JSI Value ──[直接映射]──→ ArkUI C-API
```

#### 1.5.4 协同优化方案

##### 方案 F：props 选择性解析 — 跳过 DirectBinding 不消费的属性（推荐度 ★★★★）

**原理**：RawPropsParser::preparse 在 JSI 模式下，如果一个 property name 不在 `nameToIndex_` 中（即 Props 构造函数没有注册该 key），会被 `skip`。但所有已注册的 key 都会被 `dynamicFromValue` 转换。

DirectBinding 模式下，部分 Props 字段实际上**从未被原生端消费**（例如 `collapsable`、`collapsableChildren`、`removeClippedSubviews`、`shouldRasterize`、`needsOffscreenAlphaCompositing` 等）。

**做法**：
1. 统计原生端实际消费的 Props 字段白名单（约 25-30 个）
2. 在 `ConcreteComponentDescriptor::cloneProps` 中，DirectBinding 模式下使用一个**精简版 RawPropsParser**，只注册原生端需要的 key
3. 未注册的 key 在 preparse 时直接跳过 `dynamicFromValue`

**预估收益**：可跳过 ~30-40% 的属性解析 → preparse 阶段节省 ~20-30μs/节点
**改动量**：中（需要新的 Parser 注册路径）
**风险**：中（需要维护白名单，新增原生端消费属性时需同步更新）

##### 方案 G：JSI 直通桥 — 绕过 folly::dynamic 中间层（推荐度 ★★★★★ — 最大潜在收益）

**原理**：当前 `dynamicFromValue` 将 JSI Value 递归转为 `folly::dynamic`，然后 Props 构造函数再从 `folly::dynamic` 提取为 C++ 类型。对于 DirectBinding，可以**跳过 `folly::dynamic` 中间层**，直接从 JSI Value 提取为目标类型。

**做法**：
```
// 新增 DirectBinding 专用的 Props 解析路径
// 不经过 RawPropsParser::preparse（不产生 folly::dynamic）
// 直接从 JSI Object 读取所需属性

struct DirectBindingPropsExtractor {
    static void extract(
        jsi::Runtime& runtime,
        const jsi::Object& propsObj,
        ViewProps& outProps,       // 视觉属性输出
        yoga::Style& outYogaStyle  // 布局属性输出
    ) {
        // 布局属性 → 直接填充 yoga::Style
        if (auto val = tryGetProperty(runtime, propsObj, "flexDirection"))
            outYogaStyle.setFlexDirection(jsiToFlexDirection(runtime, *val));
        if (auto val = tryGetProperty(runtime, propsObj, "margin"))
            outYogaStyle.setMargin(Edge::All, jsiToStyleLength(runtime, *val));
        // ...

        // 视觉属性 → 直接填充 ViewProps 字段
        if (auto val = tryGetProperty(runtime, propsObj, "backgroundColor"))
            outProps.backgroundColor = jsiToColor(runtime, *val);
        if (auto val = tryGetProperty(runtime, propsObj, "opacity"))
            outProps.opacity = val->asNumber();
        // ...
    }
};
```

**预估收益**：
- 消除 preparse 整个阶段（~60-140μs）
- 消除 Props 构造函数链中的间接查找（~40-80μs）
- 总计节省 ~100-200μs/节点，100 节点 **~10-20ms**（首屏 10-15%）

**改动量**：大（需要实现完整的 JSI→Props 直接映射，维护两套解析路径）
**风险**：中高（需要与 Props 结构保持同步；`cloneNode` 仍需完整 Props 对象用于 diff）

##### 方案 H：原生端增量属性应用 — 消除 old/new diff 开销（推荐度 ★★★★）

**原理**：当前 `onPropsChanged` 对 ~15 个属性做 `if (new != old)` diff 后调用 ArkUI setter。在 `createNode` 场景（首次创建），old 是默认值，这个 diff 是浪费的。在 `updateProps` 场景，JS 只传了变化的属性，但 `cloneProps` 会重建完整 Props 对象。

**做法**：
1. 在 `DirectNodeManager::handleOperation(CREATE)` 时，标记为 **全量应用模式**，跳过 diff 直接调用所有 setter
2. 在 `DirectNodeManager::updateProps` 时，直接解析传入的增量 RawProps 的 key 列表，仅调用变化属性对应的 setter

**与 C-API 协同**：
```cpp
// DirectNodeManager 侧新增增量应用方法
void DirectNodeManager::applyPropsIncremental(
    ComponentInstance::Shared instance,
    const std::vector<std::string>& changedKeys,  // 从 RawProps 提取
    const ViewProps& newProps) {
    auto& arkNode = instance->getLocalRootArkUINode();
    for (const auto& key : changedKeys) {
        if (key == "backgroundColor")
            arkNode.setBackgroundColor(newProps.backgroundColor);
        else if (key == "opacity")
            arkNode.setOpacity(newProps.opacity);
        else if (key == "margin" || key == "marginTop" || ...)
            DirectNodeLayoutHelper::applyMarginToNode(arkNode, newProps);
        // ... 按需映射
    }
}
```

**预估收益**：createNode 场景节省 ~5-10μs/节点（消除 diff），updateProps 场景节省更多（跳过无关属性重新应用布局）
**改动量**：中
**风险**：低

##### 方案 I：Props 构造 + C-API 调用合并 — "边解析边应用"（推荐度 ★★★ — 远期理想方案）

**原理**：最激进的优化思路。在 JSI 层解析每个属性时，**立即将结果推入 DirectNodeOpQueue**，而非先构建完整 Props 对象再在主线程消费。

**等价于**：将 `cloneProps` + `onPropsChanged` + `DirectNodeLayoutHelper` 三步合并为一步。

```
当前: [JS线程] cloneProps(150-400μs) → [主线程] setProps(30-50μs) → applyLayout(20-30μs)
优化: [JS线程] parseAndEnqueue(80-150μs) → [主线程] batchApply(10-20μs)
```

**预估收益**：理论上可节省 50-70% 的 cloneProps 耗时
**改动量**：极大
**风险**：高（完全重构了 Props 流转架构；需要处理 cloneNode 等依赖完整 Props 的场景）

#### 1.5.5 推荐实施路径

| 阶段 | 方案 | 节省/节点 | 100节点 | 改动量 | 风险 |
|:---:|------|:---:|:---:|:---:|:---:|
| **第一步** | **方案 H: 原生端增量属性应用** | ~5-10μs | ~0.5-1ms | 中 | 低 |
| **第二步** | **方案 F: props 选择性解析** | ~20-30μs | ~2-3ms | 中 | 中 |
| **第三步** | **方案 G: JSI 直通桥** | ~100-200μs | ~10-20ms | 大 | 中高 |
| 远期 | 方案 I: 边解析边应用 | ~200-300μs | ~20-30ms | 极大 | 高 |

**务实路线**：**F + H** 组合（改动适中、风险可控）可节省 ~25-40μs/节点 → 100 节点 ~2.5-4ms。

**激进路线**：**G** 方案（JSI 直通桥）可节省 ~100-200μs/节点 → 100 节点 ~10-20ms，但需要较大重构。

#### 1.5.6 与原生 C-API 对接层的协同修改要点

无论选择哪个方案，原生 C-API 对接层需要配合以下修改：

1. **`DirectNodeLayoutHelper` 接受增量更新**：当前 `applyMarginToNode` 等方法每次重新应用所有边距，可改为接受 changedKeys 参数仅更新变化的部分

2. **`CppComponentInstance::onPropsChanged` 支持首次全量模式**：新增 `applyAllProps()` 方法，首次创建时跳过 diff 直接全量应用

3. **ArkUI C-API 批量调用**：将多个 `setAttribute` 调用合并为一次批量设置（如果 API 支持），减少 FFI 开销

4. **Props → ArkUI 映射表**：维护一份 `propName → ArkUI setter` 的静态映射表，用于方案 G/H 中直接分发

```cpp
// 映射表示例
static const std::unordered_map<std::string, std::function<void(ArkUINode&, const RawValue&)>>
    propSetterMap = {
    {"backgroundColor", [](ArkUINode& node, const RawValue& val) {
        SharedColor color;
        fromRawValue(val, color);
        node.setBackgroundColor(color);
    }},
    {"opacity", [](ArkUINode& node, const RawValue& val) {
        float opacity = (float)val;
        node.setOpacity(opacity);
    }},
    {"margin", [](ArkUINode& node, const RawValue& val) {
        // 直接设置 ArkUI margin，跳过 yoga::Style 中间层
        float margin = (float)val;
        node.setMargin(margin, margin, margin, margin);
    }},
    // ...
};
```

### P2: FlexNode 对象池（预计收益 10-15%）

每个 `ViewComponentInstance` 构造时都 `new FlexNode()` → ArkUI C-API `createNode(ARKUI_NODE_FLEX)` → FFI 调用。

**建议**：预分配 FlexNode 池，`createNodeLightweight` 时从池中取出已创建的 ArkUI 节点，避免重复的 FFI 创建开销。页面销毁时回收到池中。

### P3: 批量 ArkUI C-API 调用（预计收益 5-10%）

当前 `applyFlexOptions` + `registerNodeEvent` + `setAttribute(NODE_Z_INDEX)` 是逐个 FFI 调用。

**建议**：在 FlexNode 构造中合并为单次批量属性设置（如果 ArkUI C-API 支持 batch setAttribute）。

### P4: 去除 `OH_ArkUI_NodeUtils_GetNodeUniqueId`（预计收益 2-3%）

FlexNode 构造中的 `OH_ArkUI_NodeUtils_GetNodeUniqueId` 仅用于日志，正式版本可移除。

### 优化汇总

| 优化项 | 预计收益 | 改动量 | 风险 |
|--------|:---:|:---:|:---:|
| **P0: 清理热路径 LOG** | 10-15% | 极小 | 无 |
| **P1: 轻量 ShadowNode** (D+E+B) | 4-8% | 中等 | 中（需验证 cloneNode/measure 兼容性） |
| **P1.5: cloneProps 协同优化** (F+H) | 2-4% | 中等 | 中 |
| **P1.5: cloneProps JSI 直通桥** (G) | 10-15% | 大 | 中高（需较大重构） |
| **P2: FlexNode 对象池** | 10-15% | 中等 | 低 |
| P3: 批量 C-API | 5-10% | 大 | 依赖 ArkUI API 支持 |
| P4: 去除 UniqueId | 2-3% | 极小 | 无 |

**务实路线**：P0 + P1(D+E+B) + P1.5(F+H) + P2 → 100 节点首屏从 ~120ms 降至 ~80-95ms。
**激进路线**：P0 + P1(D+E+B) + P1.5(G) + P2 → 100 节点首屏从 ~120ms 降至 ~65-85ms（需较大重构投入）。

## 关键源文件

| 文件 | 职责 |
|------|------|
| `UIManagerBinding.cpp` | JSI 拦截层，createNode/appendChild/completeRoot |
| `UIManager.cpp` | ShadowNode 创建，cloneProps |
| `ConcreteComponentDescriptor.h` | cloneProps 入口，createFamily，createShadowNode |
| `RawPropsParser.cpp` | preparse: JSI→folly::dynamic 属性解析 |
| `JSIDynamic.cpp` | dynamicFromValue: JSI Value 递归转换 |
| `YogaStylableProps.cpp` | ~60+ yoga 布局属性解析（构造函数 / setProp） |
| `BaseViewProps.cpp` | ~20 视觉属性解析 + setProp hash 分发 |
| `CppComponentInstance.h` | onPropsChanged: Props diff → ArkUI setter |
| `DirectNodeLayoutHelper.cpp` | yogaStyle → ArkUI Flex 布局属性映射 |
| `DirectNodeOpQueue.h/.cpp` | 双缓冲队列 |
| `DirectNodeManager.cpp` | 预创建、flush、布局、updateProps |
| `ComponentInstanceFactory.h` | 组件实例工厂 |
| `ViewComponentInstance.cpp` | View 组件构造（FlexNode/CustomNode） |
| `FlexNode.cpp` | ArkUI FLEX 节点封装 |

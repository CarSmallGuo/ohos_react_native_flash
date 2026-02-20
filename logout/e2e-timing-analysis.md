# DirectBinding 端到端耗时分析

> 日志来源：`ailog.txt`（2026-02-20 13:05:21 ~ 13:05:37）  
> 应用：`com.rnoh.tester`，设备分辨率 1260×2844px，pixelRatio=3.375

---

## 一、场景总览

日志中包含两个完整场景：

| 场景 | 起止时间 | 端到端耗时 |
|---|---|---|
| 冷启动 → 初始 UI 上屏 | 21.572 → 22.263 | **~691ms** |
| 点击 "Render 1500 Views" | 34.205 → (日志截断) | **>2.5s**（含 jank） |

---

## 二、冷启动端到端耗时分解

### 时间线

```
21.572                    22.052    22.126  22.144   22.243 22.254 22.263
  │────── 进程启动 ──────│─ RN ──│─ JS ──│─ create ─│flush │layout│
  │   480ms              │ init  │ exec  │ 99ms     │ 11ms │ 9ms │
  │                      │ 105ms │ 18ms  │          │      │      │
```

### 详细阶段

| # | 阶段 | 时间戳 | 耗时 | 说明 |
|---|---|---|---|---|
| 1 | 进程 fork → 主线程启动 | 21.572 → 21.647 | **75ms** | AppSpawn sandbox mount |
| 2 | 主线程 → ArkCompiler JS 环境初始化 | 21.647 → 21.808 | **161ms** | JsRuntime + ArkCompiler init，含 asmint/jit 配置 |
| 3 | UIAbility attach → onWindowStageCreate | 21.808 → 21.838 | **30ms** | Ability 生命周期 |
| 4 | RN Worker 创建 + 字体注册 + RNInstance 初始化 | 21.838 → 21.947 | **109ms** | Worker 环境、DisplayMetrics、DirectNodeManager 创建 |
| 5 | 字体加载 (Pacifico + StintUltraCondensed) | 21.970 → 21.972 | **2ms** | RegisterTypeface 到 RS |
| 6 | JS Bundle 加载（非 HBC） | 21.986 → 22.042 | **56ms** | HTTP 连接失败后 fallback 到本地 bundle |
| 7 | RootView 创建 + Constraints 设置 | 22.052 → 22.055 | **3ms** | CustomNode 创建、onConstraintsChanged、首次 FlexMeasure(空) |
| 8 | TurboModule 创建 | 22.095 → 22.125 | **30ms** | DeviceInfo、NativeAnimatedTurboModule 等 |
| 9 | **JS 应用启动 ("Running app_name")** | **22.126** | - | ReactFabric 开始渲染 |
| 10 | JS createNode 批量创建 | 22.144 → 22.243 | **99ms** | JS 线程(TID=43239)，18 个节点，含 completeRoot |
| 11 | **flushOperations** (Native 节点创建) | 22.243 → 22.254 | **11ms** | 主线程创建 CustomNode + ViewCI + TextCI，setAttribute，appendChild |
| 12 | **ArkUI 布局 (FlexMeasure 递归)** | 22.254 → 22.263 | **~9ms** | RootView → View(50) → View(48) → ScrollView(46) → View(44) → 7 个子按钮 |

### 冷启动关键发现

1. **ArkCompiler 初始化占比最大**（161ms / 691ms = 23%），这是系统层面开销
2. **JS createNode 耗时 99ms**，18 个实际节点 + 7 个 RawText，平均 5.5ms/节点（JS 线程，含 props 序列化）
3. **flushOperations 仅 11ms** — 流式预创建成效显著，仅 asyncCreated=1, remainingCreates=17
4. **FlexMeasure 递归 ~9ms** — 7 个按钮容器各含 1 个 Text 子节点，Text pre-measure cache 全部命中

---

## 三、"Render 1500 Views" 端到端耗时分解

用户在 `13:05:34.205` 点击按钮，触发创建 1500 个固定尺寸 View (100×100dp)。

### 时间线

```
34.205          34.268  34.279          34.308     34.610      35.047  36.7+
  │── Touch ──│──│── JS pushCreate ──│──│── 日志截断 ──│── jank ──│──│
  │   63ms    │  │ (streaming)  29ms+ │  │             │  165ms   │  │
  │           │  │                    │  │             │          │  │
  │        click │ Main:并发创建原生节点│  │ XCollie检测  │ JankFrame│
```

### 详细阶段

| # | 阶段 | 时间戳 | 耗时 | 说明 |
|---|---|---|---|---|
| 1 | Touch DOWN → UP → Click 识别 | 34.205 → 34.268 | **63ms** | findTarget: tag=4 (Paragraph "Render 1500 Views") |
| 2 | JS setState → 首批 pushCreate | 34.268 → 34.279 | **11ms** | JS 处理事件 + React reconciler diff |
| 3 | JS pushCreate (流式) | 34.279 → 34.308+ | **29ms+** | 已创建到 tag=376 (~159个)，仍在继续 |
| 4 | 主线程并发: 首批 flush | 34.282 | - | 新 TextCI(54)、ViewCI(56) 创建并 appendChild |
| 5 | 主线程并发: 预创建 | 34.282 → 34.308+ | **26ms+** | CustomNode 批量创建 (index=11~96)，tag=56~224 |
| 6 | ArkUI 布局触发 | 34.294 → 34.306+ | **12ms+** | onCustomMeasure/Layout 批量触发，大量 cachedSize=0×0 |
| 7 | 主线程 Jank | 34.610 | **165ms** | XCollie 检测到主线程卡顿 |
| 8 | 多帧 Jank | 35.047, 35.115 | - | JankFrameMonitor 持续报告 |
| 9 | Jank 报告输出 | 36.336 | - | MAIN_THREAD_JANK 文件写入 |

### 日志截断时的进度

| 线程 | 最后可见 tag | 预计总 tag 数 | 进度 |
|---|---|---|---|
| JS 线程 (pushCreate) | tag=376 | ~3054 (1500 View × 2 + 容器) | **~12%** |
| 主线程 (CustomNode 创建) | tag=224 (index=96) | ~1500 | **~6%** |

### 1500 Views 关键发现

1. **JS 线程与主线程并发工作**：日志明显显示两个线程交替输出
   - JS 线程 (TID=43239): `pushCreate` 持续推送
   - 主线程 (TID=43076): `CustomNode` 创建 + `onCustomMeasure/Layout`
   
2. **固定尺寸节点 (100×100)** — 所有 1500 个子 View 都是 `width: unit=1 defined=Y value=100 | height: unit=1 defined=Y value=100`，fast path 应生效

3. **onCustomLayout cachedSize=0×0 问题** — 大量节点 `onCustomLayout tag=XXX wrap=0 children=0 cachedSize=0x0`，说明 layout 触发时节点还没有子节点挂载，这是布局浪费

4. **主线程被阻塞 165ms** — 1500 个 CustomNode 的创建 + ArkUI 属性设置 + 布局回调集中在主线程，导致卡帧

---

## 四、各子系统耗时占比

### 冷启动 (691ms)

| 子系统 | 耗时 | 占比 |
|---|---|---|
| 进程启动 + 系统初始化 | 236ms | 34% |
| ArkCompiler + JS 环境 | 161ms | 23% |
| RN Instance + Worker 初始化 | 109ms | 16% |
| JS Bundle 加载 | 56ms | 8% |
| TurboModule 创建 | 30ms | 4% |
| JS createNode (18 节点) | 99ms | 14% |
| flushOperations + ArkUI 布局 | 20ms | 3% |

### 1500 Views 创建（预估总耗时 ~2.5s）

| 子系统 | 预估耗时 | 说明 |
|---|---|---|
| Touch 事件处理 + JS dispatch | ~75ms | Touch 链路 63ms + JS 事件处理 |
| JS pushCreate (1500 节点) | ~250ms | 日志 29ms 完成 ~159 个，线性外推 |
| 主线程 CustomNode 创建 | ~500ms | 日志 26ms 创建 96 个节点，线性外推 |
| 主线程 setAttribute + layout | ~800ms | 属性设置 + flushOperations + appendChild |
| ArkUI FlushMessages (布局回调) | ~500ms | 1500+ 次 onCustomMeasure/Layout 回调 |
| 多帧渲染稳定 | ~375ms | 从 Jank 检测到稳定 |

---

## 五、性能瓶颈总结

| 优先级 | 瓶颈 | 现象 | 影响 |
|---|---|---|---|
| P0 | **CustomNode 创建开销** | 每个 View 创建 CustomNode + 注册 Measure 回调 ~0.3ms | 1500 个 = ~500ms |
| P0 | **无效布局回调** | 大量 `onCustomLayout cachedSize=0×0` | 布局被白白触发，FlexMeasure 没有意义 |
| P1 | **onCustomMeasure 二次触发** | tag=44 被 ThirdPass 重新测量 | 有 7 个子节点的容器 measure 执行两次 |
| P1 | **JS Bundle 非 HBC 格式** | 日志 Warning: "recommended to use HBC" | JS 执行性能未达最优 |
| P2 | **TextComponentInstance scaleFactor=1 初始值** | `onStateChanged tag=X contentSize=0×0 scaleFactor=1` | 文字首次测量 fallback 到 10000×10000 |
| P2 | **冷启动 TurboModule 按需加载** | 4 个 TurboModule 加载失败 (RedBox/BugReporting 等) | 每次失败 ~2ms 的无效查找 |

---

## 六、优化建议

1. **固定尺寸叶子节点避免注册 Measure 回调** — 1500 个 100×100 View 不需要 CustomNode 的 onCustomMeasure/onCustomLayout，可直接用 StackNode + 固定尺寸
2. **抑制无效布局回调** — 节点创建后、挂载子节点前，应延迟 markDirty，避免 `cachedSize=0×0` 的空布局
3. **使用 HBC 格式 Bundle** — 消除 JS 解析开销
4. **TextComponentInstance 初始 scaleFactor 修正** — 在创建时从父链获取正确值，避免 fallback 到 10000×10000

---

## 七、抑制无效布局回调 — 方案设计与实施状态

### 7.1 问题根因

```
调用链：
ViewComponentInstance() 构造函数
  → setCustomMeasureEnabled(true)
    → registerMeasureEvents()  // 立即注册 ON_MEASURE + ON_LAYOUT

flushOperations() 执行顺序：
  1. handleOperation(CREATE)   → ViewCI 构造 → 回调已注册
  2. handleOperation(CREATE)   → ...
  3. handleOperation(APPEND_CHILD) → insertChildAt() → ArkUI 标记父脏
  4. handleOperation(APPEND_CHILD) → ...
  5. ─ VSync 或内联布局 ─
  6. ArkUI layout pass → 触发 onCustomMeasure/onCustomLayout
```

**根因**：CREATE 阶段节点尚无子节点（APPEND_CHILD 还未执行），但 ArkUI 回调已注册。当 APPEND_CHILD 触发 ArkUI 布局时，父节点以 0 个子节点执行 FlexMeasure/FlexLayout，产出 `cachedSize=0×0`，全部白做。

**影响量级**：1500 Views 场景下，约 50%+ 的 measure/layout 回调是无效的，浪费数百毫秒。

### 7.2 三层递进方案

#### 方案 A：onCustomLayout early-return 守卫（已实施 ✅）

**改动位置**：`ViewComponentInstance.cpp` → `onCustomLayout()` 开头

**逻辑**：当 `m_flexCtx.children` 为空 **且** `cachedSize ≤ 0×0` 时，直接 return，跳过 `FlexLayout` 和 metrics 回写。

```cpp
// onCustomLayout 开头
if (m_flexCtx.children.empty() &&
    m_flexCtx.cachedWidth <= 0 && m_flexCtx.cachedHeight <= 0) {
  DLOG(INFO) << "[FlexDbg] onCustomLayout SKIP: tag=" << getTag()
             << " no children, cachedSize=0x0";
  return;
}
```

| 属性 | 值 |
|---|---|
| 改动量 | 3 行 |
| 消除范围 | 跳过 FlexLayout 空循环 + metrics 回写 |
| 风险 | 极低（children=0 + cachedSize=0 时 FlexLayout 本来就无操作） |

#### 方案 B：onCustomMeasure 扩展叶子快速路径（已实施 ✅）

**改动位置**：`ViewComponentInstance.cpp` → `onCustomMeasure()` 在已有 "fixed-size leaf" 快速路径之后

**逻辑**：已有快速路径仅覆盖 "叶子 + 固定宽高(Point unit)" 的情况。方案 B 扩展覆盖**所有叶子节点**——无子节点时，FlexMeasure (0 children) 无意义，直接用 constraint max 作为 measured size。覆盖 `flex:1`、百分比尺寸等非固定尺寸的叶子。

```cpp
// 在已有 fixed-size leaf fast path 之后
if (m_children.empty()) {
  auto* leafConstraint =
      OH_ArkUI_NodeCustomEvent_GetLayoutConstraintInMeasure(event);
  if (leafConstraint) {
    int32_t w = OH_ArkUI_LayoutConstraint_GetMaxWidth(leafConstraint);
    int32_t h = OH_ArkUI_LayoutConstraint_GetMaxHeight(leafConstraint);
    nodeApi->setMeasuredSize(containerHandle, w, h);
  }
  return;
}
```

| 属性 | 值 |
|---|---|
| 改动量 | ~10 行 |
| 消除范围 | 叶子节点完全跳过 FlexMeasure 全路径（属性收集 ~200 行 + FlexMeasure 调用） |
| 风险 | 低（0 个子节点的 FlexMeasure 结果由 constraint 决定，等价于 constraint max） |

#### 方案 C：延迟注册 measure 事件（待实施 ⏳）

**核心思想**：将 `setCustomMeasureEnabled(true)` 从 ViewComponentInstance **构造函数**推迟到 `flushOperations()` **树完整构建之后**，彻底消除树构建期间的所有无效回调。

**实施步骤**：

1. **ViewComponentInstance 构造函数**：移除 `setCustomMeasureEnabled(true)` 调用
2. **ComponentInstance 新增虚方法** `activateLayout()`：
   ```cpp
   // ComponentInstance.h
   virtual void activateLayout() {}
   
   // ViewComponentInstance.cpp
   void ViewComponentInstance::activateLayout() {
     if (m_isDirectBinding && m_customNode &&
         !m_customNode->isCustomMeasureEnabled()) {
       m_customNode->setCustomMeasureEnabled(true);
     }
   }
   ```
3. **DirectNodeManager::flushOperations()** 末尾：
   ```cpp
   // 收集新建节点 tags
   std::vector<Tag> newlyCreated;
   for (const auto& op : operations) {
     if (op.type == DirectNodeOpType::CREATE)
       newlyCreated.push_back(op.tag);
   }
   // 处理所有操作（CREATE → UPDATE_PROPS → APPEND_CHILD）
   for (auto& op : operations) handleOperation(op);
   
   // 树构建完成后，一次性激活 custom measure
   for (auto tag : newlyCreated) {
     auto inst = m_registry->findByTag(tag);
     if (inst) inst->activateLayout();
   }
   // ArkUI 在下一帧 VSync 自动触发唯一一次 layout pass
   ```

| 属性 | 值 |
|---|---|
| 改动量 | ~30 行 |
| 消除范围 | **彻底消除**树构建期所有无效 measure/layout 回调 |
| 风险 | 中（需验证非 DirectBinding 路径不受影响；需验证 ArkUI 在 enable 后触发完整 layout） |

### 7.3 效果对比

| 方案 | 消除无效回调 | 减少代码路径执行 | 对 1500 Views 预估节省 |
|---|---|---|---|
| A: onCustomLayout guard | FlexLayout 空循环 | ~5 行/次 | ~10ms |
| B: onCustomMeasure leaf | FlexMeasure 全路径 | ~200 行/次 | ~100-200ms |
| C: 延迟注册 | **全部** measure+layout 回调 | 回调不触发 | ~300-500ms |
| **A+B 组合（已实施）** | 叶子节点全覆盖 | measure+layout 均跳过 | **~150-250ms** |
| **A+B+C 全量** | 所有节点全覆盖 | 零无效回调 | **~400-600ms** |

---

## 八、`calculateAndApplyLayout` 流程分析与优化

### 8.1 函数定位

**文件**：`DirectNodeManager.cpp` line 594-831

**调用方**（3 处）：

| 调用者 | 场景 |
|---|---|
| `createNode()` (line 862) | 每个新节点创建时 |
| `applyLayoutToNode()` (line 925) | 异步预创建节点的延迟布局 |
| `updateProps()` (line 972-1051) | **未调用此函数**，内联了一套类似但不同的逻辑 |

### 8.2 执行流程

```
calculateAndApplyLayout(componentInstance, op)
│
├── Guard: op.props / ViewProps cast
│
├── Step 1: 分析尺寸来源
│   ├── widthDim / heightDim → hasExplicitWidth/Height
│   ├── hasPercentWidth / hasPercentHeight
│   ├── flexGrow / flex → hasFlexGrow / hasFlex
│   └── isAbsolutePosition
│
├── Step 2: 按尺寸来源分支（5 路）
│   ├── 分支1: Absolute → calculateLayoutMetrics + setLayout(position+size)
│   ├── 分支2: Explicit W+H → setSize + updateLayoutMetricsSizeOnly
│   ├── 分支3: Percent → setWidthPercent / setHeightPercent + 混合处理
│   ├── 分支4: Flex → setFlexGrow + 可选 setWidth/Height
│   └── 分支5: Auto → 无操作
│
└── Step 3: 通用布局属性
    ├── applyMarginToNode()                                    // 始终
    ├── applyPaddingToNode()                                   // ⚠️ View only
    ├── applyFlexItemPropertiesToNode(isCustomNode=true)        // ⚠️ 空操作
    └── applyFlexContainerPropertiesToNode(isCustomNode=true)   // ⚠️ 仅 stackAlign
```

### 8.3 辅助函数

| 函数 | 文件 | 作用 | CustomNode 模式下的状态 |
|---|---|---|---|
| `calculateLayoutMetrics` | DirectNodeLayoutHelper.cpp:16 | 从 yogaStyle 计算 LayoutMetrics（size+origin） | 仅 Absolute 分支使用 |
| `applyMarginToNode` | DirectNodeLayoutHelper.cpp:324 | 设置 ArkUI margin 属性 | **有效** — margin 由 ArkUI 层消费 |
| `applyPaddingToNode` | DirectNodeLayoutHelper.cpp:342 | 设置 ArkUI padding 属性 | **有害** — 与 FlexMeasure padding 双重计算 |
| `applyFlexItemPropertiesToNode` | DirectNodeLayoutHelper.cpp:135 | 设置 flexGrow/Shrink/Basis/alignSelf | **空操作** — isCustomNode=true 直接 return |
| `applyFlexContainerPropertiesToNode` | DirectNodeLayoutHelper.cpp:204 | 设置 stackAlign + flex 容器属性 | **部分冗余** — stackAlign 不被 CustomNode 消费 |

### 8.4 问题清单

#### 问题 1：`applyPaddingToNode` 与 FlexMeasure padding 双重计算

- `applyPaddingToNode` → `node.setPadding(l,t,r,b)` → ArkUI 在 `measureNode()` 时从 constraint 中扣除 padding
- `onCustomMeasure` → `m_flexCtx.paddingLeft/Top/Right/Bottom` → FlexMeasure 从可用空间中扣除 padding
- **结果**：padding 被扣除两次，子节点可用空间偏小
- **影响**：布局错误（按钮高度异常等）
- **建议**：CustomNode 模式下移除 `applyPaddingToNode` 调用

#### 问题 2：`applyFlexItemPropertiesToNode(isCustomNode=true)` 是空操作

- 函数在 `isCustomNode=true` 时（line 142-144）直接 `return`
- 但每次调用仍有函数调用 + 参数传递开销
- 1500 Views 场景调用 1500 次
- **建议**：在调用侧删除该调用

#### 问题 3：分支 4 `setFlexGrow` 对 CustomNode 无效

- `arkNode.setFlexGrow(value)` 是 ArkUI Flex 引擎（`ARKUI_NODE_FLEX`）的子节点属性
- CustomNode 不参与 ArkUI Flex 引擎布局，该属性不被消费
- FlexMeasure 从 `yogaStyle.flexGrow()` 直接读取
- **建议**：CustomNode 模式下跳过 `setFlexGrow` 调用

#### 问题 4：分支 3 `setWidthPercent`/`setHeightPercent` 与 FlexMeasure 冲突

- CustomFlexLayout 的 FlexMeasure First Pass 已发现该问题：需要 `resetWidthPercent` 来防止 ArkUI percent 属性干扰 parent 对子节点的 tight constraint
- `calculateAndApplyLayout` 中设置的 percent 属性是 FlexMeasure 干扰的来源
- **建议**：CustomNode 模式下跳过百分比分支的 ArkUI 属性设置

#### 问题 5：`applyFlexContainerPropertiesToNode` StackAlignment 冗余

- 函数在 CustomNode 模式下仍执行 `setStackAlignment` 计算和设置
- CustomNode 的 FlexLayout 自行通过 `layoutNode(child, x, y)` 定位子节点
- ArkUI 的 StackAlignment 不被 CustomNode 消费
- **建议**：CustomNode 模式下跳过 `setStackAlignment`

#### 问题 6：`updateProps` 与 `calculateAndApplyLayout` 代码重复

- `updateProps`（line 972-1051）内联了布局逻辑，与此函数大量重复但有差异：
  - Absolute 路径用 `setOffset` 而非 `setLayout` 内的 position
  - Relative 路径构造了不同的 `sizeOnlyMetrics`
- 维护成本高，两处代码容易不一致
- **建议**：统一为一个入口函数

#### 问题 7：日志过多

- 函数内约 20 条 `LOG(INFO)` 语句
- 1500 Views 场景产生 ~30000 条日志，挤占 HiLog 缓冲区
- **建议**：非关键日志降级为 `DLOG(INFO)`

### 8.5 核心结论

`calculateAndApplyLayout` 是**早期 FlexNode 方案的遗产**。在 CustomNode + 自实现 Flex 模式下，其大部分操作要么**无效**要么**有害**：

| 操作 | 状态 |
|---|---|
| Absolute 分支 → setLayout | ✅ 需要保留 |
| Explicit 分支 → setSize + updateMetrics | ✅ 需要保留 |
| Percent 分支 → setWidthPercent/HeightPercent | ❌ 有害 — 与 FlexMeasure 冲突 |
| Flex 分支 → setFlexGrow | ❌ 无效 — CustomNode 不消费 |
| Auto 分支 → 无操作 | ✅ 无问题 |
| applyMarginToNode | ✅ 需要保留 — ArkUI 层消费 |
| applyPaddingToNode | ❌ 有害 — 双重计算 |
| applyFlexItemProperties(isCustomNode=true) | ❌ 空操作 |
| applyFlexContainerProperties(isCustomNode=true) | ⚠️ stackAlign 冗余 |

**优化方向**：CustomNode 模式下精简为：
1. **Absolute** → `calculateLayoutMetrics` + `setLayout`
2. **Explicit Size** → `setSize` + `updateLayoutMetricsSizeOnly`
3. **其余** → 仅 `applyMarginToNode`（margin 是唯一由 ArkUI 层正确消费的属性）
4. **移除** `applyPaddingToNode`、`applyFlexItemProperties`、`applyFlexContainerProperties`、`setFlexGrow`、`setWidthPercent`/`setHeightPercent`

预估 1500 Views 场景收益：减少 ~5ms ArkUI 属性设置 + 消除 padding 双重计算的布局正确性问题 + 减少 ~30000 条日志。

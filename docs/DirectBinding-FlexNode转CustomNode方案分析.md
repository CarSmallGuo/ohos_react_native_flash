# DirectBinding FlexNode 转 CustomNode 方案分析

## 文档说明

**目标：** 分析在 DirectBinding 模式下，将 View 组件的底层节点从 `FlexNode`（`ARKUI_NODE_FLEX`）替换为 `CustomNode`（`ARKUI_NODE_CUSTOM`），并在 CustomNode 上自实现 Flex 布局算法，以解决 JS 布局动画时的 measure 级联性能问题，同时保留完整的 Flex 布局能力。

**生成时间：** 2026-02-16  
**参考文档：**
- [CustomNode-Flex 布局完整技术方案](./CustomNode-Flex%20布局完整技术方案.md) — CustomNode 自定义测量与布局的完整实现方案
- [FlexNode Measure 级联性能问题分析](./FlexNode-Measure-Cascade-Analysis.md) — measure 级联根因分析
- [DirectBinding 组件全量 Measure 根因分析与解决方案](./measure-cascade-solution.md) — 现有优化方案汇总

---

## 实施规则

> **以下规则在代码实施阶段必须遵守：**

1. **RootView 也使用 CustomNode**：不仅普通 View，RootView 也统一替换为 CustomNode，确保整棵树一致使用 CustomNode + 自实现 Flex 布局，避免混合节点类型带来的兼容性问题。

2. **CustomNode 的 measure/layout 实现单独文件**：CustomNode 的 onMeasure、onLayout 回调中涉及的自实现 Flex 布局算法（三遍测量、Grow/Shrink 分配、子节点放置等）代码量大且逻辑复杂，必须放在**独立的源文件**中实现（如 `CustomFlexLayout.h` / `CustomFlexLayout.cpp`），不要内联到 `CustomNode.cpp` 或 `ViewComponentInstance.cpp` 中。

3. **修改代码量较大的模块单独文件或单独函数**：对于其他改动较多的模块（如容器属性解析、布局缓存管理、动画场景优化等），也应拆分为**独立文件或独立函数**，保持单个文件/函数职责单一、可读可维护。

---

## 一、问题背景

### 1.1 当前架构

DirectBinding 模式下，View 组件**硬编码使用 FlexNode** 作为底层 ArkUI 节点：

```cpp
// ViewComponentInstance.cpp:57-62
if (m_isDirectBinding) {
  m_flexNode = std::make_unique<FlexNode>(m_arkUINodeCtx);  // 硬编码 FlexNode
  m_flexNode->setFlexNodeDelegate(this);
  m_useFlexNode = true;
  m_nodeInitialized = true;
}
```

FlexNode 对应 ArkUI 的 `ARKUI_NODE_FLEX`，内置 Flex 布局引擎。

### 1.2 核心性能问题

当 JS 动画修改布局属性（如 `width`/`height`）时，**FlexNode 的内置 Flex 引擎触发 measure 级联**：

```
JS 动画每帧更新 width
  → DirectNodeManager::updateProps(tag=2)
    → setLayout → onLayoutChanged → setSize(NODE_WIDTH, NODE_HEIGHT)
      → ArkUI Flex 引擎检测到子节点尺寸变化
        → 标记父 FlexNode 为 dirty
          → 触发所有兄弟节点 re-measure
            → 1500+ View 全部被重新测量 ← 性能瓶颈！
```

**实测数据：**

| 指标 | 数据 |
|------|------|
| 动画组件 | tag=2，width 从 102→254 |
| 每帧间隔 | ~33ms |
| 被丢弃的日志 | 25096 条（measure 操作） |
| 受影响兄弟节点 | 1500+ 个 View |

### 1.3 根因

FlexNode 的 `setSize(NODE_WIDTH/HEIGHT)` 会触发 ArkUI 内部 `PROPERTY_UPDATE_MEASURE` 脏标记，沿树向上传播。中间容器（如 `wrapper`、`layoutAnimRow`）没有固定 `selfIdealSize`，无法阻断传播，最终导致 root 发起全量 re-measure。

**已验证失败的方案：**
- `setLayoutRect(NODE_LAYOUT_RECT)` 替代 `setSize`：Flex 引擎在下一 vsync 覆盖 LAYOUT_RECT 设定的尺寸，且节点退出 Flex 空间计算，导致兄弟节点位置错误。

---

## 二、方案概述：FlexNode → CustomNode

### 2.1 核心思路

将 DirectBinding 模式下 View 的底层节点从 `FlexNode`（`ARKUI_NODE_FLEX`）替换为 `CustomNode`（`ARKUI_NODE_CUSTOM`）。

**CustomNode 的关键特性：**
- **无内置布局引擎**：不会自动触发 Flex measure 级联
- **支持自定义 measure/layout 回调**：`ARKUI_NODE_CUSTOM_EVENT_ON_MEASURE` / `ON_LAYOUT`
- **支持 setLayoutRect**：可通过 `NODE_LAYOUT_RECT` 直接设定子节点位置和尺寸
- **setLayoutRect 不触发父节点脏标记**：布局变更只影响目标节点自身

### 2.2 方案效果对比

| 维度 | FlexNode（当前） | CustomNode（方案） |
|------|-----------------|-------------------|
| **JS 布局动画性能** | 每帧触发全量 re-measure | 仅更新动画节点，无级联 |
| **Flex 布局能力** | ArkUI 原生支持 | 需要自定义实现 |
| **setLayoutRect 兼容性** | 与 Flex 引擎冲突 | 完全兼容 |
| **脏标记传播** | NODE_WIDTH/HEIGHT 触发传播 | setLayoutRect 不传播 |
| **代码复杂度** | 低（复用 ArkUI） | 高（需实现自定义布局） |

---

## 三、技术方案

### 3.1 节点创建变更

将 ViewComponentInstance 构造函数中的 FlexNode 替换为 CustomNode。**原有 FlexNode 创建代码通过注释完整保留，不删除**，便于后续分支切换或回退：

```cpp
// 方案代码（ViewComponentInstance.cpp 构造函数）
ViewComponentInstance::ViewComponentInstance(Context context)
    : CppComponentInstance(std::move(context)) {
  if (m_isDirectBinding) {
    // [方案变更] 使用 CustomNode + 自定义 Flex 布局 替代 FlexNode
    // CustomNode 无内置 Flex 引擎，避免 setSize 触发 measure 级联
    m_customNode = std::make_unique<CustomNode>(m_arkUINodeCtx);
    m_customNode->setCustomNodeDelegate(this);
    m_customNode->setCustomMeasureEnabled(true);  // 启用自定义 measure/layout
    m_useFlexNode = false;
    m_nodeInitialized = true;

    /* === 原 FlexNode 逻辑（保留，不删除）===
    m_flexNode = std::make_unique<FlexNode>(m_arkUINodeCtx);
    m_flexNode->setFlexNodeDelegate(this);
    m_useFlexNode = true;
    m_nodeInitialized = true;
    */
  } else {
    // 非 DirectBinding 模式不变
    m_customNode = std::make_unique<CustomNode>(m_arkUINodeCtx);
    m_customNode->setCustomNodeDelegate(this);
    m_useFlexNode = false;
    m_nodeInitialized = true;
  }
}
```

### 3.2 布局流程变更

切换到 CustomNode 后，布局由 CustomNode 的自定义 `onMeasure`/`onLayout` 回调驱动。子节点通过 `setLayoutRect` 定位，**不依赖 ArkUI 内置 Flex 引擎，也不依赖 Yoga 布局**：

```
=== 正常布局流程 ===
DirectBinding createNode/appendChild
  → CustomNode::onMeasure 回调触发
    → 自实现 Flex 算法：遍历子节点、三遍测量、Grow/Shrink 分配
    → setMeasuredSize(computedWidth, computedHeight)
  → CustomNode::onLayout 回调触发
    → 计算每个子节点的最终位置
    → layoutNode(child, x, y) / setLayoutRect

=== JS 布局动画流程（核心改进）===
JS 动画每帧更新 width
  → DirectNodeManager::updateProps(tag=2)
    → setLayout → onLayoutChanged → setLayoutRect(position, size)
      → 仅更新动画节点的 NODE_LAYOUT_RECT
      → CustomNode::onMeasure 可选择性跳过未变化子节点
      → ✅ 无 ArkUI Flex 引擎脏标记传播
      → ✅ 无兄弟节点全量 re-measure
      → ✅ 动画流畅
```

### 3.3 自定义 Measure/Layout 的必要性

CustomNode 没有内置 Flex 布局引擎。由于本方案**不使用 Yoga 布局**，所有 Flex 布局能力必须在 CustomNode 的 `onMeasure`/`onLayout` 回调中自实现。

**必须自实现的布局能力：**

| 布局特性 | 实现内容 | 参考源码 |
|---------|---------|----------|
| **主轴/交叉轴计算** | GetMainAxisSizeHelper / GetCrossAxisSizeHelper | flex_layout_algorithm.cpp L74-88 |
| **子节点遍历** | TravelChildrenFlexProps 收集 Flex 属性 | flex_layout_algorithm.cpp L263-311 |
| **三遍测量** | First Pass → Grow/Shrink → Third Pass | flex_layout_algorithm.cpp 核心流程 |
| **flexGrow/flexShrink 分配** | SecondaryMeasureByProperty + 加权收缩 | flex_layout_algorithm.cpp L746-893 |
| **子节点放置** | PlaceChildren + CalculateSpace | flex_layout_algorithm.cpp L1333-1381 |
| **flexBasis 处理** | 优先级逻辑 + min/maxSize 限制 | 需手动实现 |
| **flexDirection** | row / column / row-reverse / column-reverse | 主轴/交叉轴映射 |
| **flexWrap** | 多行换行布局 | 需手动实现 |
| **justifyContent** | 6 种主轴对齐方式 | CalculateSpace |
| **alignItems / alignSelf** | 交叉轴对齐 | SetCrossPos |
| **gap / rowGap / columnGap** | 间距计算 | 需手动实现 |

> **完整的自定义 Flex 布局实现方案，请参考：[CustomNode-Flex 布局完整技术方案](./CustomNode-Flex%20布局完整技术方案.md)**
> 
> 该文档包含：
> - ArkUI Flex 算法三遍测量流程（First Pass → Second Pass Grow/Shrink → Third Pass）的完整源码分析
> - C-API 测量和布局接口（`setMeasuredSize`、`measureNode`、`layoutNode`、`setLayoutPosition`）的使用方式
> - 约束条件操作函数（`OH_ArkUI_LayoutConstraint_*`）的完整定义
> - flexBasis 冲突处理、min/maxSize 限制、加权收缩算法等关键技术难点
> - 浮点误差处理方案（复用 ArkUI `utils.h` 的 `NearEqual` 系列函数）
> - 工作量评估与分阶段实施路线图

---

## 四、自实现 Flex 布局方案

### 4.1 方案定位

在 CustomNode 的 `onMeasure`/`onLayout` 回调中实现完整的 Flex 布局算法，**完全绕过 ArkUI Flex 引擎和 Yoga 布局引擎**。

- 布局计算在 ArkUI C++ 层完成（UI 线程）
- 不依赖 JS 线程 Yoga 计算
- 通过 `onMeasure` 回调实现自控的 Flex 分配逻辑
- 通过 `onLayout` 回调实现子节点定位
- 可实现子树隔离、增量 measure、尺寸缓存等自定义优化

### 4.2 onMeasure 流程图

```mermaid
graph TB
    START["ArkUI 触发 ARKUI_NODE_CUSTOM_EVENT_ON_MEASURE"] --> CHECK_ENABLED{"m_customMeasureEnabled?"}
    CHECK_ENABLED -->|false| DEFAULT["默认行为：setMeasuredSize(cachedWidth, cachedHeight)"]
    CHECK_ENABLED -->|true| CACHE_CHECK{"约束哈希缓存命中？<br/>constraintHash == lastHash<br/>&& !childrenDirty"}
    CACHE_CHECK -->|命中| CACHE_HIT["直接复用缓存：setMeasuredSize(cachedW, cachedH)<br/>跳过整个测量流程"]
    CACHE_CHECK -->|未命中| GET_CONSTRAINT["1. 获取父节点约束<br/>OH_ArkUI_NodeCustomEvent_GetLayoutConstraintInMeasure<br/>→ maxWidth / minWidth / maxHeight / minHeight"]
    GET_CONSTRAINT --> INIT_FLEX["2. 读取自身 Flex 容器属性<br/>flexDirection / flexWrap / justifyContent<br/>alignItems / alignContent"]
    INIT_FLEX --> TRAVEL["3. TravelChildrenFlexProps<br/>遍历子节点收集 flexGrow / flexShrink / flexBasis<br/>计算 totalFlexGrow / totalFlexShrink"]
    TRAVEL --> FIRST_PASS["4. First Pass：逐个测量子节点"]
    FIRST_PASS --> MEASURE_CHILD["对每个子节点调用<br/>measureNode(child, &childConstraint)<br/>getMeasuredSize(child)"]
    MEASURE_CHILD --> INCR_CHECK{"动画优化：<br/>child.sizeChanged<br/>|| !hasCachedSize?"}
    INCR_CHECK -->|是| DO_MEASURE["执行 measureNode"]
    INCR_CHECK -->|否| USE_CACHE["使用缓存尺寸"]
    DO_MEASURE --> ACC_SIZE["累加 allocatedSize += GetMainAxisSize(childSize)"]
    USE_CACHE --> ACC_SIZE
    ACC_SIZE --> ALL_CHILDREN{"所有子节点<br/>遍历完毕？"}
    ALL_CHILDREN -->|否| MEASURE_CHILD
    ALL_CHILDREN -->|是| CALC_REMAIN["5. 计算剩余空间<br/>remainSpace = mainAxisSize - allocatedSize"]
    CALC_REMAIN --> GROW_OR_SHRINK{"remainSpace >= 0<br/>&& totalFlexGrow > 0?"}
    GROW_OR_SHRINK -->|是| GROW["Grow 模式<br/>spacePerFlex = remainSpace / totalFlexGrow<br/>各子节点增加 flexGrow * spacePerFlex<br/>检查 maxSize 限制，超出则递归重分配"]
    GROW_OR_SHRINK -->|否| SHRINK_CHECK{"remainSpace < 0<br/>&& totalFlexShrink > 0?"}
    SHRINK_CHECK -->|是| SHRINK["Shrink 模式（加权收缩）<br/>weight = childSize * flexShrink<br/>shrinkAmount = weight / totalWeight * overflow<br/>检查 minSize 限制，超出则递归重分配"]
    SHRINK_CHECK -->|否| THIRD_PASS["6. Third Pass"]
    GROW --> REMEASURE["重新 measureNode 尺寸变化的子节点"]
    SHRINK --> REMEASURE
    REMEASURE --> THIRD_PASS["6. Third Pass：重新测量确认<br/>对 Grow/Shrink 后尺寸变化的子节点重新 measureNode"]
    THIRD_PASS --> CALC_SELF["7. 计算自身尺寸<br/>computedWidth = 主轴尺寸 or 交叉轴最大值<br/>computedHeight = 交叉轴尺寸 or 主轴累加值<br/>（取决于 flexDirection）"]
    CALC_SELF --> SET_SIZE["setMeasuredSize(computedWidth, computedHeight)<br/>更新约束哈希缓存"]
    SET_SIZE --> END_MEASURE["onMeasure 完成"]
    DEFAULT --> END_MEASURE
    CACHE_HIT --> END_MEASURE
```

### 4.3 onLayout 流程图

```mermaid
graph TB
    START["ArkUI 触发 ARKUI_NODE_CUSTOM_EVENT_ON_LAYOUT"] --> CHECK{"m_customMeasureEnabled?"}
    CHECK -->|false| SKIP["跳过，不处理"]
    CHECK -->|true| ANIM_CHECK{"动画优化：<br/>子树隔离判断<br/>needFullRelayout?"}
    ANIM_CHECK -->|"仅单节点变化<br/>且无 Grow/Shrink 影响"| FAST_PATH["快速路径：<br/>仅更新变化节点的 setLayoutRect"]
    ANIM_CHECK -->|"需要完整布局"| GET_DIR["1. 读取 flexDirection<br/>确定主轴方向 isHorizontal<br/>确定遍历方向 IsStartTopLeft"]
    GET_DIR --> CALC_SPACE["2. CalculateSpace<br/>根据 justifyContent 计算间距"]
    CALC_SPACE --> JC_BRANCH{"justifyContent 类型"}
    JC_BRANCH -->|flex-start| JC_START["frontSpace = 0<br/>betweenSpace = 0"]
    JC_BRANCH -->|flex-end| JC_END["frontSpace = remainSpace<br/>betweenSpace = 0"]
    JC_BRANCH -->|center| JC_CENTER["frontSpace = remainSpace / 2<br/>betweenSpace = 0"]
    JC_BRANCH -->|space-between| JC_BETWEEN["frontSpace = 0<br/>betweenSpace = remainSpace / (N-1)"]
    JC_BRANCH -->|space-around| JC_AROUND["betweenSpace = remainSpace / N<br/>frontSpace = betweenSpace / 2"]
    JC_BRANCH -->|space-evenly| JC_EVENLY["betweenSpace = remainSpace / (N+1)<br/>frontSpace = betweenSpace"]
    JC_START --> INIT_POS["3. 初始化主轴起始位置<br/>childMainPos = frontSpace"]
    JC_END --> INIT_POS
    JC_CENTER --> INIT_POS
    JC_BETWEEN --> INIT_POS
    JC_AROUND --> INIT_POS
    JC_EVENLY --> INIT_POS
    INIT_POS --> LOOP["4. 遍历每个子节点"]
    LOOP --> CROSS_POS["计算交叉轴位置 childCrossPos"]
    CROSS_POS --> ALIGN_BRANCH{"alignSelf or alignItems"}
    ALIGN_BRANCH -->|flex-start| A_START["crossPos = 0"]
    ALIGN_BRANCH -->|flex-end| A_END["crossPos = crossSize - childCrossSize"]
    ALIGN_BRANCH -->|center| A_CENTER["crossPos = (crossSize - childCrossSize) / 2"]
    ALIGN_BRANCH -->|stretch| A_STRETCH["crossPos = 0<br/>childCrossSize = crossSize"]
    A_START --> SET_POS["5. 计算最终坐标"]
    A_END --> SET_POS
    A_CENTER --> SET_POS
    A_STRETCH --> SET_POS
    SET_POS --> DIR_MAP{"isHorizontal?"}
    DIR_MAP -->|是| H_POS["x = childMainPos<br/>y = childCrossPos"]
    DIR_MAP -->|否| V_POS["x = childCrossPos<br/>y = childMainPos"]
    H_POS --> LAYOUT_CALL["layoutNode(child, x, y)"]
    V_POS --> LAYOUT_CALL
    LAYOUT_CALL --> UPDATE_POS["6. 更新主轴位置<br/>childMainPos += childMainSize + gap + betweenSpace"]
    UPDATE_POS --> HAS_MORE{"还有子节点？"}
    HAS_MORE -->|是| LOOP
    HAS_MORE -->|否| END_LAYOUT["onLayout 完成"]
    FAST_PATH --> END_LAYOUT
    SKIP --> END_LAYOUT
```

### 4.4 核心回调伪代码

#### onMeasure 回调（三遍测量流程）

```cpp
// CustomNode onMeasure 回调中实现 Flex 布局
void CustomNode::onMeasure() {
  if (!m_customMeasureEnabled) {
    // 默认行为：使用已缓存的尺寸
    m_nodeApi->setMeasuredSize(m_nodeHandle, m_measuredWidth, m_measuredHeight);
    return;
  }
  
  // === 1. 获取父节点约束 ===
  // OH_ArkUI_NodeCustomEvent_GetLayoutConstraintInMeasure(event)
  // 通过 OH_ArkUI_LayoutConstraint_GetMaxWidth/MinWidth/MaxHeight/MinHeight
  
  // === 2. 初始化 Flex 属性 ===
  // 从节点属性读取 flexDirection、flexWrap、justifyContent 等
  
  // === 3. 遍历子节点收集 Flex 属性 ===
  // TravelChildrenFlexProps: 收集 flexGrow/flexShrink/flexBasis
  
  // === 4. First Pass: 测量固定尺寸子节点 ===
  for (auto& child : children) {
    m_nodeApi->measureNode(child.handle, &childConstraint);
    auto childSize = m_nodeApi->getMeasuredSize(child.handle);
    allocatedSize += GetMainAxisSize(childSize);
  }
  
  // === 5. Second Pass: Grow/Shrink 分配 ===
  float remainSpace = mainAxisSize - allocatedSize;
  if (GreatOrEqual(remainSpace, 0.0f) && totalFlexGrow > 0) {
    // Grow 模式：按 flexGrow 比例分配剩余空间
  } else if (remainSpace < 0 && totalFlexShrink > 0) {
    // Shrink 模式：按加权收缩算法回收空间
  }
  
  // === 6. Third Pass: 重新测量确认 ===
  
  // === 7. 设置自身尺寸 ===
  m_nodeApi->setMeasuredSize(m_nodeHandle, computedWidth, computedHeight);
}
```

#### onLayout 回调（子节点放置）

```cpp
void CustomNode::onLayout() {
  if (!m_customMeasureEnabled) return;
  
  // === 1. 计算 justifyContent 的前后间距 ===
  // CalculateSpace: 根据 justifyContent 计算 frontSpace / betweenSpace
  
  // === 2. 放置每个子节点 ===
  float childMainPos = frontSpace;
  for (auto& child : children) {
    // 计算交叉轴位置（alignItems / alignSelf）
    float childCrossPos = calculateCrossPos(child, crossAxisSize);
    
    // 设置子节点位置
    int32_t x, y;
    if (isHorizontal) {
      x = static_cast<int32_t>(childMainPos);
      y = static_cast<int32_t>(childCrossPos);
    } else {
      x = static_cast<int32_t>(childCrossPos);
      y = static_cast<int32_t>(childMainPos);
    }
    m_nodeApi->layoutNode(child.handle, x, y);
    
    // 更新主轴位置
    childMainPos += GetMainAxisSize(child) + gap + betweenSpace;
  }
}
```

### 4.5 与参考文档的对应关系

以上回调实现的详细算法、源码参考、工作量评估均详见：

> **[CustomNode-Flex 布局完整技术方案](./CustomNode-Flex%20布局完整技术方案.md)**
>
> 关键模块与工作量：
>
> | 模块 | 代码量 | 复杂度 | 说明 |
> |------|--------|--------|------|
> | 数据结构定义 | ~200 行 | ⭐⭐ | Flex 属性、缓存结构、枚举类型 |
> | Measure 算法 | ~800-1000 行 | ⭐⭐⭐⭐⭐ | 三遍测量流程，最复杂部分 |
> | Layout 算法 | ~400-500 行 | ⭐⭐⭐⭐ | 子节点放置逻辑 |
> | 辅助函数 | ~300-400 行 | ⭐⭐⭐ | 主轴/交叉轴计算、间距计算 |
> | 缓存机制 | ~150-200 行 | ⭐⭐⭐ | 约束哈希、尺寸缓存 |
> | 调试点缀 | ~200-300 行 | ⭐⭐ | 日志、断言、性能埋点 |
> | **总计** | **~2050-2950 行** | - | C++ 代码 |
>
> 该文档还包含：
> - ArkUI Flex 算法三遍测量流程的完整源码分析
> - C-API 测量和布局接口的使用方式
> - 约束条件操作函数的完整定义
> - 浮点误差处理方案（复用 ArkUI `utils.h` 的 `NearEqual` 系列函数）
> - 工作量评估与分阶段实施路线图

### 4.6 动画场景的特殊优化

自实现 Flex 算法的核心优势在于：布局逻辑完全可控，可以针对 JS 布局动画场景做专项优化。

#### 优化 1：增量 measure（跳过未变化子节点）

```cpp
void CustomNode::onMeasure() {
  // 动画场景：只有目标节点尺寸变化，其余子节点可跳过
  for (auto& child : children) {
    if (child.sizeChanged || !child.hasCachedSize) {
      m_nodeApi->measureNode(child.handle, &childConstraint);
      child.cachedSize = m_nodeApi->getMeasuredSize(child.handle);
      child.hasCachedSize = true;
      child.sizeChanged = false;
    }
    // 使用缓存尺寸参与 Flex 计算
  }
}
```

#### 优化 2：子树隔离（动画节点不影响兄弟）

```cpp
// 当动画节点有固定尺寸时，其尺寸变化不影响 Flex 空间分配
// 可以跳过 Grow/Shrink 重新计算，直接更新动画节点位置
bool needFullRelayout = hasFlexGrowOrShrinkChanged(changedChild);
if (!needFullRelayout) {
  // 快速路径：仅更新动画节点的 setLayoutRect
  updateSingleChildLayout(changedChild);
} else {
  // 完整路径：重新执行三遍测量
  fullFlexMeasure();
}
```

#### 优化 3：约束哈希缓存

```cpp
// 缓存上一次测量结果，约束不变时直接复用
size_t constraintHash = HashConstraint(maxWidth, minWidth, maxHeight, minHeight);
if (constraintHash == m_lastConstraintHash && !m_childrenDirty) {
  m_nodeApi->setMeasuredSize(m_nodeHandle, m_cachedWidth, m_cachedHeight);
  return;  // 跳过整个测量流程
}
```

---

## 五、实施方案详细设计

### 5.1 涉及修改的文件

| 文件 | 改动类型 | 说明 |
|------|---------|------|
| `ViewComponentInstance.cpp` | 构造函数 + onLayoutChanged | 节点类型切换 + 布局路径（原 FlexNode 代码注释保留） |
| `ViewComponentInstance.h` | 成员变量 | `m_flexNode` 保留不删除 |
| `shouldApplyLayoutRect()` | 新增分支 | DirectBinding + CustomNode 走 setLayoutRect（原逻辑注释保留） |
| `shouldUseFlexNode()` | 返回 false | 原判定逻辑注释保留 |
| `DirectNodeLayoutHelper.cpp` | 容器属性应用 | 跳过 FlexNode 特有属性（原逻辑注释保留） |
| `CustomNode.h/cpp` | 新增 Flex 算法 | 实现自定义 onMeasure/onLayout |

### 5.2 核心代码改动

#### 5.2.1 ViewComponentInstance 构造函数

```cpp
ViewComponentInstance::ViewComponentInstance(Context context)
    : CppComponentInstance(std::move(context)) {
  if (m_isDirectBinding) {
    // [方案变更] 使用 CustomNode + 自实现 Flex 布局
    // CustomNode 无内置 Flex 引擎，避免 setSize 触发 measure 级联
    m_customNode = std::make_unique<CustomNode>(m_arkUINodeCtx);
    m_customNode->setCustomNodeDelegate(this);
    m_customNode->setCustomMeasureEnabled(true);
    m_useFlexNode = false;
    m_nodeInitialized = true;

    /* === 原 FlexNode 逻辑（保留，不删除）===
    m_flexNode = std::make_unique<FlexNode>(m_arkUINodeCtx);
    m_flexNode->setFlexNodeDelegate(this);
    m_useFlexNode = true;
    m_nodeInitialized = true;
    */
  } else {
    m_customNode = std::make_unique<CustomNode>(m_arkUINodeCtx);
    m_customNode->setCustomNodeDelegate(this);
    m_useFlexNode = false;
    m_nodeInitialized = true;
  }
}
```

#### 5.2.2 shouldApplyLayoutRect

```cpp
bool ViewComponentInstance::shouldApplyLayoutRect() const {
  if (!m_isDirectBinding) {
    return true;  // 非 DirectBinding 不变
  }

  // [方案变更] CustomNode 方案：DirectBinding 也走 setLayoutRect
  // 布局由自实现 Flex 算法计算，通过 setLayoutRect 应用
  if (!m_useFlexNode) {
    return true;
  }

  /* === 原 FlexNode 逻辑（保留，不删除）===
  // FlexNode (ARKUI_NODE_FLEX) has a built-in Flex layout engine.
  // For relatively-positioned children, the Flex engine handles positioning.
  // Calling setLayoutRect (NODE_LAYOUT_RECT) conflicts with the Flex engine.
  // Only absolute-positioned nodes need setLayoutRect for explicit positioning.
  if (m_props) {
    const auto& yogaStyle = m_props->yogaStyle;
    if (yogaStyle.positionType() == facebook::yoga::PositionType::Absolute) {
      return true;
    }
  }
  return false;
  */

  return false;  // 不会执行到这里（m_useFlexNode=false）
}
```

#### 5.2.3 onLayoutChanged

```cpp
void ViewComponentInstance::onLayoutChanged(
    const facebook::react::LayoutMetrics& layoutMetrics) {
  auto maybeLocalRoot = maybeGetLocalRoot();
  if (!maybeLocalRoot) return;
  auto& localRoot = *maybeLocalRoot;

  // CustomNode 方案：统一使用 setLayoutRect
  // 布局由自实现 Flex 算法计算，无 ArkUI Flex 引擎干扰
  if (shouldApplyLayoutRect()) {
    localRoot.setLayoutRect(
        layoutMetrics.frame.origin,
        layoutMetrics.frame.size,
        layoutMetrics.pointScaleFactor);
  }
  /* === 原 FlexNode 分支逻辑（保留，不删除）===
  else {
    // For FlexNode with relative positioning:
    // Only apply size, let FlexNode's layout engine handle position
    localRoot.setSize({
        static_cast<float>(layoutMetrics.frame.size.width),
        static_cast<float>(layoutMetrics.frame.size.height)
    });
  }
  */

  auto transform = m_props->resolveTransform(layoutMetrics);
  localRoot.setTransform(transform, layoutMetrics.pointScaleFactor);

  if (layoutMetrics.pointScaleFactor != m_layoutMetrics.pointScaleFactor) {
    localRoot.setShadow(
        m_props->shadowColor, m_props->shadowOffset,
        m_props->shadowOpacity, m_props->shadowRadius,
        layoutMetrics.pointScaleFactor);
  }

  if (layoutMetrics.layoutDirection != m_layoutMetrics.layoutDirection) {
    ArkUI_Direction direction = convertLayoutDirection(layoutMetrics.layoutDirection);
    localRoot.setDirection(direction);
  }

  markBoundingBoxAsDirty();
}
```

#### 5.2.4 容器属性应用

```cpp
// DirectNodeLayoutHelper 中，CustomNode 方案跳过 FlexNode 特有属性
void DirectNodeLayoutHelper::applyFlexContainerPropertiesToNode(
    ArkUINode& node, const ViewProps& props) {
  // [方案变更] CustomNode 不需要设置 ArkUI 容器属性
  // Flex 布局由自实现算法处理，不走 ArkUI Flex 引擎
  // 但仍需从 props 中读取这些属性供自实现算法使用
  
  /* === 原 FlexNode 属性设置逻辑（保留，不删除）===
  node.setJustifyContent(convertJustifyContent(justifyContent));
  node.setAlignItems(convertAlignItems(alignItems));
  node.setFlexDirection(convertFlexDirection(flexDirection));
  node.setFlexWrap(convertFlexWrap(flexWrap));
  node.setAlignContent(convertAlignContent(alignContent));
  */
}
```

### 5.3 冗余代码处理原则

> **核心原则：所有因方案变更而不再执行的代码，均通过注释完整保留，不删除。**

| 代码 | 处理方式 | 原因 |
|------|---------|------|
| `shouldUseFlexNode()` | 返回 false，原判定逻辑注释保留 | 原有条件判断逻辑可用于回退 |
| `upgradeToFlexNode()` | 保留完整实现，不调用 | 包含子节点迁移逻辑，回退时有用 |
| `childNeedsFlexNode()` | 保留完整实现，不调用 | 包含 alignSelf 等判定逻辑 |
| `reapplyLayoutToCurrentNode()` | 保留完整实现，不调用 | 包含属性迁移逻辑 |
| `applyFlexContainerPropertiesToNode()` | 跳过执行，原属性设置注释保留 | Flex 属性由自实现算法处理 |
| `m_flexNode` 成员变量 | 保留声明，不初始化 | 便于分支切换 |
| `onChildInserted` 中的升级检查 | 注释保留 | 原有 upgradeToFlexNode 调用逻辑 |
| `FlexNodeDelegate` 接口实现 | 保留不改 | 类继承关系不破坏 |

---

## 六、风险分析与缓解

### 6.1 功能风险

| 风险 | 可能性 | 影响 | 缓解措施 |
|------|--------|------|----------|
| **自实现 Flex 算法与 RN 行为不一致** | 高 | 布局结果偏差 | 对照 ArkUI flex_layout_algorithm.cpp 源码实现，建立回归测试集 |
| **边界 case 未覆盖** | 高 | 特定场景布局错误 | 分阶段实现，先覆盖常用场景，逐步补全 |
| **setLayoutRect 精度问题** | 低 | 四舍五入 int32_t 可能有 1px 偏差 | 已有 `roundToInt` 处理 |
| **第三方组件依赖 FlexNode** | 中 | 部分组件可能检测节点类型 | 需排查依赖链，保留 FlexNode 代码便于回退 |
| **浮点误差累积** | 中 | 多次计算后像素级偏差 | 复用 ArkUI `utils.h` 的 `NearEqual` 系列函数 |

### 6.2 性能风险

| 风险 | 可能性 | 影响 | 缓解措施 |
|------|--------|------|----------|
| **自实现算法性能不及 ArkUI 原生** | 低 | 布局计算稍慢 | 复用 ArkUI 测量接口（measureNode），仅自实现分配逻辑 |
| **大量 setLayoutRect 调用** | 中 | 初始化时批量设置可能有开销 | 增加尺寸缓存，跳过未变化节点 |
| **失去 ArkUI SkipMeasure 优化** | 低 | Flex 引擎的 SkipMeasure 不再可用 | 自实现约束哈希缓存、增量 measure 替代 |
| **开发周期长** | 高 | 25-38 工作日 | 分阶段实施，先覆盖核心场景 |

### 6.3 兼容性风险

| 风险 | 可能性 | 影响 | 缓解措施 |
|------|--------|------|----------|
| **非 DirectBinding 流程影响** | 无 | 方案仅修改 DirectBinding 路径 | if/else 隔离两条路径 |
| **RootView 仍使用 FlexNode** | 无 | RootView 独立维护 | 不影响 |
| **ScrollView 内部布局** | 低 | ScrollView 已有独立处理 | 不影响 |

---

## 七、验证方案

### 7.1 功能验证

| 测试项 | 验证内容 | 预期结果 |
|--------|---------|----------|
| 基础布局 | flexDirection row/column | 子节点位置正确 |
| Flex 分配 | flexGrow/flexShrink | 空间分配正确 |
| 换行布局 | flexWrap: wrap | 多行排列正确 |
| 对齐方式 | justifyContent/alignItems | 各对齐方式表现正确 |
| 间距 | gap/rowGap/columnGap | 间距正确 |
| 嵌套布局 | 多层 View 嵌套 | 层级布局正确 |
| 绝对定位 | position: absolute | 定位正确 |

### 7.2 性能验证

| 测试项 | 验证方法 | 指标 |
|--------|---------|------|
| **JS 布局动画** | 1500 子节点 + width 动画 | 日志丢弃数量降至 0 |
| **FPS** | HiTrace UI 线程分析 | 动画期间 60fps |
| **measure 级联** | `[MeasureDiag]` 日志计数 | 仅动画节点被 measure |
| **初始渲染** | 1500 子节点首次渲染 | 无性能回退 |

### 7.3 对比验证

```
FlexNode 方案（当前）：
- 每帧 measure 次数：1500+（全量级联）
- 日志丢弃：25000+
- FPS：<30（严重丢帧）

CustomNode 方案（预期）：
- 每帧 measure 次数：1（仅动画节点）
- 日志丢弃：0
- FPS：60（流畅）
```

---

## 八、实施路线

### Phase 1：基础框架搭建（3-4 天）

**目标：** 完成节点切换 + 数据结构 + 简单布局验证

- [ ] 修改 ViewComponentInstance 构造函数，DirectBinding 使用 CustomNode（FlexNode 代码注释保留）
- [ ] 简化 shouldApplyLayoutRect（原逻辑注释保留）
- [ ] 统一 onLayoutChanged 走 setLayoutRect（原 setSize 分支注释保留）
- [ ] 定义 ManualFlexContext / FlexChildInfo 数据结构
- [ ] 实现 GetMainAxisSizeHelper / GetCrossAxisSizeHelper
- [ ] 验证基础渲染流程走通

### Phase 2：Measure 算法实现（8-12 天）

**目标：** 完整实现三遍测量流程

- [ ] 实现 TravelChildrenFlexProps 遍历子节点收集 Flex 属性
- [ ] 实现 First Pass 测量固定尺寸子节点
- [ ] 实现 CheckIsGrowOrShrink + SecondaryMeasureByProperty
- [ ] 实现加权收缩算法
- [ ] 处理 flexBasis 优先级 + min/maxSize 限制
- [ ] 实现约束哈希缓存机制

### Phase 3：Layout 算法 + 集成（4-6 天）

**目标：** 实现子节点放置 + 完整集成

- [ ] 实现 CalculateSpace 计算前后间距（justifyContent）
- [ ] 实现 PlaceChildren 放置子节点
- [ ] 处理 alignItems / alignSelf 交叉轴对齐
- [ ] 处理 gap / rowGap / columnGap 间距
- [ ] 集成到 CustomNode::onMeasure + onLayout 回调
- [ ] 运行 1500 子节点 + width 动画场景验证性能

### Phase 4：稳定性 + 动画优化（4-6 天）

**目标：** 补全边界 case，专项优化动画场景

- [ ] 实现增量 measure（跳过未变化子节点）
- [ ] 实现子树隔离（动画节点不影响兄弟）
- [ ] 排查第三方组件对 FlexNode 的依赖
- [ ] 处理 ScrollView 嵌套场景
- [ ] 完善布局正确性回归测试
- [ ] 性能基准测试建立

> **各 Phase 详细任务清单参见 [CustomNode-Flex 布局完整技术方案](./CustomNode-Flex%20布局完整技术方案.md) 第五章“分阶段实施路线图”。**

---

## 九、结论

### 9.1 核心判断

**FlexNode 的 measure 级联是 JS 布局动画的根本性能瓶颈。** FlexNode 的内置 Flex 引擎在子节点尺寸变化时必然触发全量重测量，这是 ArkUI Flex 引擎的固有行为，无法在 FlexNode 框架内彻底解决。

**CustomNode + 自实现 Flex 算法方案通过消除内置布局引擎，从根本上切断了 measure 级联链路，同时保留完整的 Flex 布局能力。**

### 9.2 方案核心优势

1. **根治性能问题**：消除 ArkUI Flex 引擎的 measure 级联，动画节点不影响兄弟节点
2. **布局完全可控**：自实现算法可做增量 measure、子树隔离、约束缓存等专项优化
3. **不依赖 Yoga**：布局计算在 ArkUI C++ 层完成，无需 JS 线程参与
4. **可回退**：所有 FlexNode 代码通过注释完整保留，随时可切换回 FlexNode 方案

### 9.3 工作量与投入

| 指标 | 评估结果 |
|------|----------|
| **Flex 算法代码量** | ~2050-2950 行 C++ |
| **节点切换代码改动** | ~100 行（新写 + 注释保留） |
| **开发周期** | 20-28 工作日（约 4-5.5 周） |
| **技术难度** | ⭐⭐⭐⭐⭐（极高） |
| **维护成本** | 高（需跟随 ArkUI 版本更新） |

### 9.4 实施建议

1. **Phase 1 先行验证节点切换的可行性**，确认 CustomNode + setLayoutRect 路径走通
2. **Phase 2 分模块实现 Flex 算法**，先覆盖常用场景（column/row + flexGrow），逐步补全
3. **每个 Phase 完成后建立回归测试**，确保布局正确性
4. **保留所有 FlexNode 代码**，发现问题时可快速回退

> **完整的 Flex 算法实现方案、源码参考、工作量分解详见：[CustomNode-Flex 布局完整技术方案](./CustomNode-Flex%20布局完整技术方案.md)**

---

**文档生成时间：** 2026-02-16  
**参考源码版本：** ArkUI ace_engine (direct_binding_dev0208 分支) / RNOH DirectBinding  
**关联文档：** [CustomNode-Flex 布局完整技术方案](./CustomNode-Flex%20布局完整技术方案.md)

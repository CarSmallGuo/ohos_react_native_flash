# Fix FlexNode Measure Cascade

## 问题根因

```
updateProps(tag=2) 
  → setSize(newWidth, 50) 
    → setAttribute(NODE_WIDTH) 
      → ArkUI 标记父 FlexNode 脏 
        → Flex 引擎 re-measure ALL 1500+ 子节点
```

`NODE_WIDTH/NODE_HEIGHT` = "输入约束"，ArkUI 将其视为 Flex 布局输入，触发父容器全量重布局。
`NODE_LAYOUT_RECT` = "最终结果"，ArkUI 直接应用，不触发父容器脏标记。

## 方案概览

| 阶段 | 措施 | 预期效果 |
|------|------|---------|
| Phase 1 | setMargin/setPadding 缓存 | 消除 168 次/动画周期冗余 setAttribute |
| Phase 2 | updateProps RELATIVE 路径用 setLayoutRect 替代 setSize | 消除 1500+ 子节点 measure 级联 |
| Phase 3 | 验证 | 确认布局正确性和 measure 减少 |

## Phase 1: 属性缓存 (Quick Win)

**文件**: `ArkUINode.h` + `ArkUINode.cpp`

为 `setMargin` 和 `setPadding` 添加值缓存，模式与已有的 `setFlexShrink` 一致：

```cpp
// ArkUINode.h — 新增缓存字段
float m_cachedMarginLeft = std::numeric_limits<float>::quiet_NaN();
float m_cachedMarginTop = std::numeric_limits<float>::quiet_NaN();
float m_cachedMarginRight = std::numeric_limits<float>::quiet_NaN();
float m_cachedMarginBottom = std::numeric_limits<float>::quiet_NaN();
// setPadding 同理

// ArkUINode.cpp — setMargin 加缓存
ArkUINode& ArkUINode::setMargin(float left, float top, float right, float bottom) {
  if (m_cachedMarginLeft == left && m_cachedMarginTop == top && 
      m_cachedMarginRight == right && m_cachedMarginBottom == bottom) {
    return *this;
  }
  m_cachedMarginLeft = left; m_cachedMarginTop = top;
  m_cachedMarginRight = right; m_cachedMarginBottom = bottom;
  // ... 原有 setAttribute 逻辑
}
```

## Phase 2: 核心修复 — setLayoutRect 替代 setSize

**文件**: `DirectNodeManager.cpp` — `updateProps()` 方法的 RELATIVE 分支

**当前代码** (行 963-973):
```cpp
// RELATIVE branch — 触发 Flex 级联
sizeOnlyMetrics.frame.origin = {0, 0};
sizeOnlyMetrics.frame.size = layoutMetrics.frame.size;
componentInstance->setLayout(sizeOnlyMetrics);
// → onLayoutChanged → setSize → NODE_WIDTH/HEIGHT → Flex 全量 re-measure
```

**修改方案**:
```cpp
// RELATIVE branch — 绕过 Flex 引擎
auto& arkNode = componentInstance->getLocalRootArkUINode();

// 1. 从 ArkUI 读取上一次 Flex 引擎计算的位置 (O(1))
ArkUI_IntOffset layoutPos = arkNode.getLayoutPosition();

// 2. 用 setLayoutRect 直接设定最终布局（不触发 Flex 引擎）
float scaleFactor = getPointScaleFactor();
facebook::react::Point position = {
    static_cast<float>(layoutPos.x) / scaleFactor,
    static_cast<float>(layoutPos.y) / scaleFactor
};
arkNode.setLayoutRect(position, layoutMetrics.frame.size, scaleFactor);

// 3. 同步 componentInstance 的 layoutMetrics（保持一致性）
facebook::react::LayoutMetrics fullMetrics;
fullMetrics.frame.origin = position;
fullMetrics.frame.size = layoutMetrics.frame.size;
fullMetrics.displayType = facebook::react::DisplayType::Flex;
fullMetrics.pointScaleFactor = scaleFactor;
componentInstance->setLayout(fullMetrics);
```

**注意**: `componentInstance->setLayout(fullMetrics)` 仍会调 `onLayoutChanged`，但因为 `shouldApplyLayoutRect()` 对相对定位 FlexNode 返回 false → 走 `setSize` 路径。所以需要调整 `ViewComponentInstance::onLayoutChanged` 逻辑：

**方案 A（推荐）**: 在 `updateProps` 中直接调 `setLayoutRect`，跳过 `componentInstance->setLayout()`，仅更新内部 layoutMetrics：

```cpp
// 直接操作 ArkUI 节点，绕过 setLayout → onLayoutChanged → setSize 路径
arkNode.setLayoutRect(position, layoutMetrics.frame.size, scaleFactor);

// 仅更新内部 metrics（不触发 onLayoutChanged）
facebook::react::LayoutMetrics fullMetrics;
fullMetrics.frame.origin = position;
fullMetrics.frame.size = layoutMetrics.frame.size;
fullMetrics.displayType = facebook::react::DisplayType::Flex;
fullMetrics.pointScaleFactor = scaleFactor;
componentInstance->getLayoutMetricsRef() = fullMetrics;  // 需要暴露 setter
```

**方案 B（更安全）**: 在 `shouldApplyLayoutRect()` 中增加新条件，让 updateProps 路径也走 setLayoutRect：给 ViewComponentInstance 添加 `m_forceLayoutRect` 标记，由 updateProps 在调用前设置。

## Phase 3: 验证

1. 编译运行 1500+ 红色方块动画测试场景
2. 检查 `[MeasureDiag]` 日志：
   - 确认每帧只有 1-2 次 setLayoutRect（而非 setSize）
   - 确认 1500+ 子节点不再被 measure
3. 验证布局正确性：动画视觉效果不变，红色方块位置正确

## 关键风险与缓解

| 风险 | 缓解措施 |
|------|---------|
| setLayoutRect 在 FlexNode 子节点上可能导致后续 Flex 引擎计算偏差 | getLayoutPosition 读取的是上一帧 Flex 引擎的真实计算结果，动画中位置通常不变 |
| 首帧 getLayoutPosition 返回 (0,0) | 首帧让正常 Flex 流程执行，后续帧才切换到 setLayoutRect |
| setLayoutRect 导致子节点不参与 Flex 空间计算 | 仅在 updateProps 动画路径使用，非动画路径保持原有 setSize 流程 |

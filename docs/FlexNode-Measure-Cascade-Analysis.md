# FlexNode Measure 级联性能问题分析

## 问题现象

在 DirectBinding 模式下，当一个组件执行布局动画（如 width 从 102 变化到 254）时，UI 线程出现大量组件的重新 measure，导致性能下降、界面卡顿丢帧。

## 日志分析

### 关键数据

| 项目 | 数据 |
|-----|-----|
| 日志时间范围 | 13:17:35.551 ~ 13:17:37.112（约 1.5 秒） |
| 日志丢弃 | **24797 + 299 = 25096 条**被系统丢弃 |
| 可见动画组件 | tag=2（橙色横条）宽度 102→254 持续变化 |
| 静态组件 | tag=10（蓝色方块）尺寸始终 60x60 |

### 日志示例

```
[MeasureDiag] updateProps tag=2 name=View BEGIN
[MeasureDiag] tag=2 RELATIVE: setLayout size=[102.047,50]
[MeasureDiag] setLayout CHANGED tag=2 old=[0,0,96.3078,50] new=[0,0,102.047,50]
[MeasureDiag] ViewCI::onLayoutChanged tag=2 shouldApplyLayoutRect=false -> setSize
[MeasureDiag] setSize w=102.047 h=50
...
[MeasureDiag] updateProps tag=10 RELATIVE: setLayout size=[60,60]
...
==com.rnoh.tester LOGS OVER PROC QUOTA, 24797 DROPPED==
```

### 调用链路

```
动画流程（每帧）：
JS 更新 width → DirectNodeManager::updateProps(tag=2)
  → setLayout → onLayoutChanged → setSize(NODE_WIDTH, NODE_HEIGHT)
    ↓
ArkUI Flex 引擎检测到子节点尺寸变化
    ↓
标记父 FlexNode 为 dirty，触发全子节点 re-measure
    ↓
1500+ 兄弟 View 全部被重新测量 ← 性能瓶颈！
```

## 根因分析

### 核心问题：FlexNode 的 measure 级联

FlexNode 使用 ArkUI 的 `ARKUI_NODE_FLEX` 类型，其内置 Flex 布局引擎会在子节点尺寸变化时触发级联重测量：

1. `setSize(NODE_WIDTH, NODE_HEIGHT)` 设置子节点尺寸
2. Flex 引擎检测到子节点尺寸约束变化
3. 标记父 FlexNode 为 dirty
4. 触发所有子节点的 `calculateLayoutInternal`
5. 1500+ 兄弟节点全部被 re-measure

### 为什么 setLayoutRect 方案失败

此前尝试用 `setLayoutRect(NODE_LAYOUT_RECT)` 替代 `setSize(NODE_WIDTH/HEIGHT)` 来绕过 Flex 引擎，但验证发现：

1. **Flex 引擎覆盖尺寸**：Flex 引擎在下一个 vsync 会覆盖 LAYOUT_RECT 设定的尺寸 → 动画不可见
2. **节点退出 Flex 空间**：使用 LAYOUT_RECT 的节点会从 Flex 空间计算中退出 → 兄弟节点位置错误（蓝色方块偏上）

参考记忆：`NODE_LAYOUT_RECT 与 FlexNode Flex 引擎不兼容（已验证）`

### 日志中的证据

被丢弃的 25000 条日志正是 1500+ 组件的 measure 操作：

```
可见日志（仅 2 个组件）：
[MeasureDiag] updateProps tag=2 ... setSize w=102.047
[MeasureDiag] updateProps tag=10 ... setLayout size=[60,60]
...（每帧重复约 30ms 周期）

被丢弃日志（推断）：
每个兄弟节点的 measure/calculateLayout 调用 × 1500 个 × N 帧
```

## 解决方案（C++ 层面）

### 方案 A：CustomNode 选择性使用（P2）

**原理**：对于不需要 Flex 特性的组件使用 `CustomNode` 而非 `FlexNode`

```cpp
// 恢复 shouldUseFlexNode 条件判断逻辑
bool shouldUseFlexNode() {
  // 仅当需要 Flex 布局特性时才使用 FlexNode
  // 否则使用 CustomNode + setLayoutRect（绕过 Flex 引擎）
}
```

**限制**：需要评估哪些组件可以安全切换到 CustomNode

### 方案 B：接受级联但优化单次 measure 成本（P3）

**原理**：如果无法避免级联，则让每次 measure 更快

- 预计算静态尺寸，避免动态测量
- 使用 `measureNodeWithFixedSize` 快速路径
- 缓存计算结果

## 优先级建议

| 优先级 | 方案 | 实现复杂度 | 效果 |
|-------|------|-----------|------|
| P2 | A. CustomNode 选择使用 | 高（需详细评估） | 部分解决 |
| P3 | B. 优化 measure 成本 | 高 | 边际改善 |

## 相关文件

- `packages/tester/harmony/react_native_openharmony/src/main/cpp/RNOH/DirectNodeManager.cpp` - updateProps RELATIVE 分支
- `packages/tester/harmony/react_native_openharmony/src/main/cpp/RNOHCorePackage/ComponentInstances/ViewComponentInstance.cpp` - onLayoutChanged
- `packages/tester/harmony/react_native_openharmony/src/main/cpp/RNOH/arkui/ArkUINode.cpp` - setSize 实现
- `packages/tester/harmony/react_native_openharmony/src/main/cpp/RNOH/arkui/FlexNode.h` - FlexNode 定义

## 相关记忆

- NODE_LAYOUT_RECT 与 FlexNode Flex 引擎不兼容（已验证）
- FlexNode measure 级联问题修复计划

---

## C++ 层面优化：恢复 shouldUseFlexNode 条件判断

当前 DirectBinding 模式硬编码使用 FlexNode：

```cpp
// ViewComponentInstance.cpp:57
if (m_isDirectBinding) {
  m_flexNode = std::make_unique<FlexNode>(m_arkUINodeCtx);  // 硬编码
  m_useFlexNode = true;
}
```

可考虑恢复条件判断：

```cpp
if (m_isDirectBinding) {
  if (shouldUseFlexNode(*props)) {
    m_flexNode = std::make_unique<FlexNode>(m_arkUINodeCtx);
    m_useFlexNode = true;
  } else {
    m_customNode = std::make_unique<CustomNode>(m_arkUINodeCtx);
    m_useFlexNode = false;
  }
}
```

**注意**：CustomNode 使用 setLayoutRect 不触发 Flex 引擎，但之前验证发现与 FlexNode 不兼容。
此方案需要进一步评估哪些容器可以安全使用 CustomNode。

---

# ArkUI 引擎内部机制深度分析

> 基于 ArkUI 源码 (`D:\C\arkui_ace_engine`) 的脏标记传播机制研究

## 脏标记传播核心逻辑

### 源码位置

`frameworks/core/components_ng/base/frame_node.cpp:2747-2787`

### 关键函数：IsNeedRequestParentMeasure()

```cpp
bool FrameNode::IsNeedRequestParentMeasure() const
{
    auto layoutFlag = layoutProperty_->GetPropertyChangeFlag();
    if (layoutFlag == PROPERTY_UPDATE_BY_CHILD_REQUEST) {
        const auto& calcLayoutConstraint = layoutProperty_->GetCalcLayoutConstraint();
        if (calcLayoutConstraint && calcLayoutConstraint->selfIdealSize &&
            calcLayoutConstraint->selfIdealSize->IsValid()) {
            return false;  // 🔑 关键：如果有固定的 selfIdealSize，不向上传播！
        }
    }
    return CheckNeedRequestParentMeasure(layoutFlag);
}
```

**核心发现**：ArkUI 引擎内置了优化机制！当节点有固定的 `selfIdealSize`（通过 `CalcLayoutConstraint` 设置）时，脏标记不会向上传播到父节点。

### 脏标记类型定义

`interfaces/inner_api/ace_kit/include/ui/properties/dirty_flag.h`

```cpp
// 标记 self, parent, children 重新测量
inline constexpr PropertyChangeFlag PROPERTY_UPDATE_MEASURE = 1;

// 只重测自己
inline constexpr PropertyChangeFlag PROPERTY_UPDATE_MEASURE_SELF = 1 << 3;

// 重测自己和父节点
inline constexpr PropertyChangeFlag PROPERTY_UPDATE_MEASURE_SELF_AND_PARENT = 1 << 4;

// 子节点请求导致的重测，可能标记 parent, self, children
inline constexpr PropertyChangeFlag PROPERTY_UPDATE_BY_CHILD_REQUEST = 1 << 5;
```

### Flex 布局两轮测量机制

`frameworks/core/components/flex/render_flex.cpp:500-564`

```cpp
void RenderFlex::PerformLayoutInItemMode() {
    // 第一轮：测量所有子节点
    for (const auto& item : relativeNodes_) {
        LayoutFlexItem(flexItem, flexItemProperties);
    }
    // 第二轮：处理 flexGrow/flexShrink
    ResizeItems(flexItemProperties, baselineProperties);
}
```

Flex 布局引擎会对所有子节点进行两轮测量，当子节点尺寸变化时，会触发所有兄弟节点的重新测量。

---

# 行业最佳实践：Web Flexbox 动画优化

> 参考：web.dev, MDN, Chrome 团队动画优化指南

## 核心原则

### 1. 使用 transform 代替布局属性动画

```css
/* ❌ 错误：触发 layout + paint */
.element {
  animation: width 1s ease;
}

/* ✅ 正确：仅触发 composite */
.element {
  animation: transform 1s ease;
  transform: scaleX(1.5);  /* 视觉效果相同 */
}
```

### 2. will-change 提示

```css
.animated-element {
  will-change: transform;  /* 告诉浏览器即将变化 */
}
```

### 3. 固定尺寸容器隔离

```css
/* 动画区域使用固定尺寸，防止影响外部布局 */
.animation-container {
  width: 300px;
  height: 100px;
  contain: layout;  /* CSS Containment */
}
```

### 4. 避免触发 layout 的属性

| 属性类型 | 触发 layout | 仅触发 composite |
|---------|-------------|------------------|
| 尺寸 | width, height | transform: scale |
| 位置 | top, left, margin | transform: translate |
| 透明度 | - | opacity |

---

# C++ 层解决方案

> **约束**：JS 层代码不能修改，必须在 RNOH C++ 层面解决 measure 级联问题。

## 方案分析

### 方案对比

| 方案 | 可行性 | 复杂度 | 效果 |
|-----|--------|--------|------|
| A. 恢复 shouldUseFlexNode 条件判断 | ⚠️ 部分可行 | 中 | 对简单容器有效 |
| B. setSize 尺寸缓存 | ⚠️ 动画无效 | 低 | 减少冗余调用 |

## 备选方案：A. 恢复 shouldUseFlexNode 条件判断

### 适用场景

对于**不需要** Flex 布局特性的容器（如默认的 column 布局、简单的 stack 对齐），可以使用 CustomNode 替代 FlexNode，避免触发 Flex 引擎。

### 判断条件

```cpp
bool ViewComponentInstance::shouldUseFlexNode(const facebook::react::ViewProps& props) {
  const auto& yogaStyle = props.yogaStyle;
  
  // 条件1：flexWrap 不是默认的 nowrap
  auto flexWrap = yogaStyle.flexWrap();
  if (flexWrap == facebook::yoga::Wrap::Wrap ||
      flexWrap == facebook::yoga::Wrap::WrapReverse) {
    return true;
  }
  
  // 条件2：flexDirection 不是默认的 column
  auto flexDirection = yogaStyle.flexDirection();
  if (flexDirection != facebook::yoga::FlexDirection::Column) {
    return true;  // layoutAnimRow 使用 row，必须用 FlexNode
  }
  
  // 条件3：justifyContent 为 space-between/space-around/space-evenly
  auto justifyContent = yogaStyle.justifyContent();
  if (justifyContent == facebook::yoga::Justify::SpaceBetween ||
      justifyContent == facebook::yoga::Justify::SpaceAround ||
      justifyContent == facebook::yoga::Justify::SpaceEvenly) {
    return true;
  }
  
  return false;
}
```

### 修改 ViewComponentInstance 构造函数

```cpp
ViewComponentInstance::ViewComponentInstance(Context context)
    : CppComponentInstance(std::move(context)) {
  if (m_isDirectBinding) {
    // 恢复条件判断，而非硬编码 FlexNode
    // 注意：需要 props 才能判断，这里先使用 FlexNode 作为默认值
    // 实际判断在 initializeNode 中进行
    m_flexNode = std::make_unique<FlexNode>(m_arkUINodeCtx);
    m_flexNode->setFlexNodeDelegate(this);
    m_useFlexNode = true;
    m_nodeInitialized = true;
  } else {
    // 非 DirectBinding 模式保持不变
    m_customNode = std::make_unique<CustomNode>(m_arkUINodeCtx);
    m_customNode->setCustomNodeDelegate(this);
    m_useFlexNode = false;
    m_nodeInitialized = true;
  }
}
```

### 限制

此方案对当前 App.tsx 的 `layoutAnimRow` 无效，因为它使用了 `flexDirection: 'row'`，必须使用 FlexNode。

---

## 备选方案：B. setSize 尺寸缓存

### 适用场景

减少**冗余**的 setSize 调用（相同尺寸重复设置）。

### 实现设计

```cpp
// ArkUINode.h
class ArkUINode {
protected:
  float m_cachedWidth = -1;
  float m_cachedHeight = -1;
};

// ArkUINode.cpp
ArkUINode& ArkUINode::setSize(facebook::react::Size const& size) {
  // 尺寸未变化，跳过设置
  if (m_cachedWidth == size.width && m_cachedHeight == size.height) {
    return *this;
  }
  
  m_cachedWidth = size.width;
  m_cachedHeight = size.height;
  
  // 实际设置
  // ...
}
```

### 限制

对于**动画无效**，因为动画每帧尺寸都在变化。但对于静态组件可以避免冗余调用。

---

---

# 最优解决方案：基于 ArkUI 源码分析

## 方案 A（推荐）：设置 CalcLayoutConstraint 阻止脏标记传播

### 原理

根据 ArkUI 源码分析，当节点有固定的 `selfIdealSize` 时，`IsNeedRequestParentMeasure()` 返回 `false`，脏标记不会向上传播。

### 实现思路

```cpp
// 方案：在子节点设置固定的 selfIdealSize
// ArkUI 内部逻辑：
// if (calcLayoutConstraint->selfIdealSize->IsValid()) {
//     return false;  // 不向上传播脏标记
// }
```

### C-API 接口分析结论

经过对 ArkUI 源码 `interfaces/native/native_node.h` 的完整分析：

**可用的属性**：
- `NODE_WIDTH` (0) - 设置宽度
- `NODE_HEIGHT` (1) - 设置高度
- `NODE_SCALE` (306) - 设置缩放 (`.value[0].f32`: x轴缩放, `.value[1].f32`: y轴缩放)
- `NODE_POSITION` (621) - 设置位置偏移

**不可用**（未暴露）：
- `NODE_CALC_LAYOUT_CONSTRAINT` - ❌ 不存在
- `NODE_SELF_IDEAL_SIZE` - ❌ 不存在
- `MeasureBoundary` 设置 - ❌ 不存在

**结论**：ArkUI C-API 目前不直接暴露设置 `CalcLayoutConstraint` 或 `MeasureBoundary` 的接口。这是 ArkUI 内部优化机制，只有 ArkTS 层面的组件可能可以间接使用。

---

## 方案 B（可行）：transform 替代布局动画

### 原理

参考 Web 最佳实践，使用 `transform: scaleX()` 实现视觉效果变化，而非改变实际布局尺寸。

### 实现设计

```cpp
// 当前实现（触发级联 measure）：
setSize(width, height);  // 触发 Flex 引擎重测

// 优化实现（仅视觉效果）：
setTransformScale(scaleX, 1.0, 1.0);  // 仅触发 composite
```

### 代码修改

```cpp
// ViewComponentInstance.cpp 或 DirectNodeManager.cpp

void onLayoutChanged(const LayoutMetrics& metrics) {
    if (m_isAnimationNode) {
        // 动画节点：使用 transform scale 替代尺寸变化
        float scaleX = metrics.frame.size.width / m_originalWidth;
        setTransformScale(scaleX, 1.0, 1.0);
    } else {
        // 普通节点：保持原有逻辑
        setSize(metrics.frame.size);
    }
}
```

### 限制

- 动画效果略有差异（scale 从中心缩放，width 变化从边缘扩展）
- 需要记录原始尺寸作为缩放基准
- 可能需要调整 anchorPoint

---

## 方案 C（可行）：父节点设置 MeasureBoundary

### 原理

设置父节点为 MeasureBoundary，阻止子节点的脏标记向上传播。

### 源码依据

```cpp
// frame_node.cpp:2760
if ((!isMeasureBoundary && IsNeedRequestParentMeasure())) {
    if (RequestParentDirty()) { return; }
}
```

如果父节点是 MeasureBoundary，子节点的脏标记不会向上传播。

### 实现探索

需要确认 ArkUI C-API 是否支持设置 `MeasureBoundary`。

---

## 方案对比（更新）

| 方案 | 可行性 | 复杂度 | 效果 | 限制 |
|-----|--------|--------|------|------|
| A. CalcLayoutConstraint | ❌ C-API 不支持 | - | 根本解决 | 需请求 ArkUI 团队新增 API |
| B. transform 替代 | ✅ 可行 | 低 | 显著改善 | 视觉效果略有差异 |
| C. MeasureBoundary | ❌ C-API 不支持 | - | 根本解决 | 需请求 ArkUI 团队新增 API |
| D. 动画批量更新 | ✅ 可行 | 高 | 缓解症状 | 降低帧率 |
| E. 父容器固定尺寸 | ✅ 可行 | 低 | 显著改善 | 需要布局配合 |

---

## 推荐实施方案：B. transform 替代布局动画

### 实现代码

```cpp
// ArkUINode.h - 添加新方法
ArkUINode& setScaleForAnimation(float scaleX, float scaleY);

// ArkUINode.cpp
ArkUINode& ArkUINode::setScaleForAnimation(float scaleX, float scaleY) {
  // 使用 NODE_SCALE 实现视觉效果缩放，不触发布局重测
  ArkUI_NumberValue scaleValue[] = {{.f32 = scaleX}, {.f32 = scaleY}};
  ArkUI_AttributeItem scaleItem = {scaleValue, 2};
  m_nodeApi->setAttribute(m_nodeHandle, NODE_SCALE, &scaleItem);
  return *this;
}

// ViewComponentInstance.cpp - 检测动画节点并使用 scale
void ViewComponentInstance::onLayoutChanged(const LayoutMetrics& metrics) {
  if (m_isAnimationNode && m_originalWidth > 0) {
    // 动画节点：使用 scale 实现视觉效果
    float scaleX = metrics.frame.size.width / m_originalWidth;
    arkNode.setScaleForAnimation(scaleX, 1.0);
    // 保持固定宽度不变
    arkNode.setSize({m_originalWidth, metrics.frame.size.height});
  } else {
    // 普通节点：保持原有逻辑
    arkNode.setSize(metrics.frame.size);
  }
}
```

### 优点

1. **不触发布局重测**：`NODE_SCALE` 仅影响渲染层，不触发 Flex 引擎的 measure 级联
2. **完全可用**：`NODE_SCALE` 在当前 ArkUI C-API 中已支持
3. **实现简单**：只需修改 RNOH C++ 代码

### 缺点及解决

1. **视觉效果差异**：scale 从中心缩放，width 从边缘扩展
   - 解决：调整 `NODE_TRANSFORM_CENTER` 设置缩放原点

2. **需要记录原始尺寸**
   - 解决：在首次布局时记录 `m_originalWidth`

3. **需要检测动画节点**
   - 解决：通过布局频率检测或在 Props 中标记

---

## 最终建议

### 短期方案（推荐 P0）

**方案 B：transform (scale) 替代布局动画**

- ✅ 无需 SDK 新增接口，当前 ArkUI C-API 已支持 `NODE_SCALE`
- ✅ 实现简单，只需修改 RNOH C++ 代码
- ✅ 不触发布局重测，从根本解决 measure 级联问题
- ⚠️ 需要调整 transform-origin 模拟 width 变化效果

### 中期方案（推荐 P1）

**与 ArkUI 团队沟通**：

1. **请求暴露 C-API**：在 `native_node.h` 中新增：
   - `NODE_SELF_IDEAL_SIZE` - 设置节点理想尺寸，阻止脏标记向上传播
   - `NODE_MEASURE_BOUNDARY` - 设置节点为测量边界

2. **参考实现**：ArkUI 内部已有 `CalcLayoutConstraint.selfIdealSize` 机制，只需在 C-API 层暴露

### 长期方案

**动画架构升级**：
- 将布局动画转移到 ArkUI 原生层驱动
- 使用 ArkUI 原生动画 API（如 `animateTo`、`Curve`、`Animator`）
- 考虑使用 `NODE_SCALE_TRANSITION` 实现声明式动画

---

## 关键发现总结

1. **根因**：`setSize(NODE_WIDTH)` 触发 ArkUI Flex 引擎的 measure 级联
   - Flex 引擎对子节点进行两轮测量
   - 子节点尺寸变化标记父节点为 dirty
   - 所有兄弟节点被重新测量

2. **ArkUI 内部优化机制**（源码发现）：
   - `IsNeedRequestParentMeasure()` 检查 `CalcLayoutConstraint.selfIdealSize`
   - 如果节点有固定的 `selfIdealSize`，脏标记不向上传播
   - 但此机制未在 C-API 层暴露

3. **C-API 可用属性**：
   - `NODE_SCALE` - 可用于替代布局动画
   - `NODE_TRANSFORM_CENTER` - 调整缩放原点
   - `NODE_WIDTH/HEIGHT` - 仍会触发级联

4. **行业最佳实践**：
   - Web：使用 `transform` 代替布局属性动画
   - 使用 `will-change` 提示优化
   - 固定尺寸容器隔离动画区域

---

## 验证方法

修改后，通过以下方式验证效果：

1. 重新编译运行，获取新日志
2. 对比优化前后的日志丢弃数量
3. 观察 FPS 和 UI 流畅度
4. 使用 HiTrace 分析 UI 线程负载

---

# 深度源码分析：ArkUI 脏标记传播全链路追踪

> 基于 `D:\C\arkui_ace_engine` 实际源码的完整分析

## 一、脏标记传播机制完整链路

### 1.1 setSize(NODE_WIDTH) 如何触发脏标记

当 RNOH 调用 `ArkUINode::setSize()` 时：

```cpp
// ArkUINode.cpp
ArkUINode& ArkUINode::setSize(Size const& size) {
  m_nodeApi->setAttribute(m_nodeHandle, NODE_WIDTH, &widthItem);  // ← 触发源
  m_nodeApi->setAttribute(m_nodeHandle, NODE_HEIGHT, &heightItem);
}
```

内部调用链：

```
setAttribute(NODE_WIDTH)
  → node_common_modifier.cpp::SetWidth()
    → ViewAbstract::SetWidth(frameNode, CalcLength(value))
      → layoutProperty->UpdateUserDefinedIdealSize(CalcSize(width, height))
        → calcLayoutConstraint_->UpdateSelfIdealSizeWithCheck(value)
           如果尺寸变化:
           propertyChangeFlag_ |= PROPERTY_UPDATE_MEASURE  // 🔑 设置脏标记
```

**关键源码** (`layout_property.cpp:1419`)：

```cpp
void LayoutProperty::UpdateUserDefinedIdealSize(const CalcSize& value) {
    if (!calcLayoutConstraint_) {
        calcLayoutConstraint_ = std::make_unique<MeasureProperty>();
    }
    if (calcLayoutConstraint_->UpdateSelfIdealSizeWithCheck(value)) {
        propertyChangeFlag_ = propertyChangeFlag_ | PROPERTY_UPDATE_MEASURE;  // 🔑
    }
}
```

### 1.2 脏标记类型定义

**源码** (`dirty_flag.h`)：

```cpp
inline constexpr PropertyChangeFlag PROPERTY_UPDATE_MEASURE = 1;              // 标记 self/parent/children 重测
inline constexpr PropertyChangeFlag PROPERTY_UPDATE_MEASURE_SELF = 1 << 3;     // 只重测自己
inline constexpr PropertyChangeFlag PROPERTY_UPDATE_BY_CHILD_REQUEST = 1 << 5; // 子节点请求导致
```

### 1.3 MarkDirtyNode 核心逻辑

**源码** (`frame_node.cpp:2747-2774`)：

```cpp
void FrameNode::MarkDirtyNode(bool isMeasureBoundary, bool isRenderBoundary,
                              PropertyChangeFlag extraFlag) {
    layoutProperty_->UpdatePropertyChangeFlag(extraFlag);
    auto layoutFlag = layoutProperty_->GetPropertyChangeFlag();
    
    if (CheckNeedRequestMeasureAndLayout(layoutFlag)) {
        // 🔑 关键决策点：是否向上传播
        if ((!isMeasureBoundary && IsNeedRequestParentMeasure())) {
            if (RequestParentDirty()) {
                return;  // 传给 parent 后自己不加入 dirty list
            }
        }
        // 自己是边界节点 → 自己加入 dirty list
        if (isLayoutDirtyMarked_) return;
        isLayoutDirtyMarked_ = true;
        context->AddDirtyLayoutNode(Claim(this));
    }
}
```

### 1.4 IsNeedRequestParentMeasure 优化机制

**源码** (`frame_node.cpp:2776-2787`)：

```cpp
bool FrameNode::IsNeedRequestParentMeasure() const {
    auto layoutFlag = layoutProperty_->GetPropertyChangeFlag();
    if (layoutFlag == PROPERTY_UPDATE_BY_CHILD_REQUEST) {
        const auto& calcLayoutConstraint = layoutProperty_->GetCalcLayoutConstraint();
        if (calcLayoutConstraint && calcLayoutConstraint->selfIdealSize &&
            calcLayoutConstraint->selfIdealSize->IsValid()) {
            return false;  // 🔑 有固定 selfIdealSize → 不向上传播！
        }
    }
    return CheckNeedRequestParentMeasure(layoutFlag);
}
```

**核心发现**：当节点收到 `PROPERTY_UPDATE_BY_CHILD_REQUEST`（子节点变化导致）且自身有完整的 `selfIdealSize`（width + height 都已设置），脏标记**不会向上传播**。

### 1.5 NODE_LAYOUT_RECT 的隐藏能力

**源码** (`view_abstract.cpp:9306-9313`)：

```cpp
void ViewAbstract::SetLayoutRect(FrameNode* frameNode, const NG::RectF& rect) {
    CHECK_NULL_VOID(frameNode);
    frameNode->SetIsMeasureBoundary(true);  // 🔑 自动设为 MeasureBoundary！
    const auto& layoutProperty = frameNode->GetLayoutProperty();
    layoutProperty->SetLayoutRect(rect);
}
```

**重要发现**：`NODE_LAYOUT_RECT` 不仅设置位置和尺寸，还会**自动将节点设为 MeasureBoundary**，子节点脏标记不会穿过此节点向上传播！

### 1.6 FrameNode::Measure 的跳过优化

**源码** (`frame_node.cpp:4885-4896`)：

```cpp
// 当 Flex 引擎对子节点调用 Measure(constraint) 时
isConstraintNotChanged_ = layoutProperty_->ConstraintEqual(preConstraint, contentConstraint);

if (isConstraintNotChanged_) {
    if (!CheckNeedForceMeasureAndLayout()) {
        // 约束未变 + 无强制标记 → 跳过 measure！
        layoutAlgorithm_->SetSkipMeasure();
        return;  // 🔑 关键优化
    }
}
```

### 1.7 CheckNeedForceMeasureAndLayout 判定

```cpp
bool FrameNode::CheckNeedForceMeasureAndLayout() {
    PropertyChangeFlag flag = layoutProperty_->GetPropertyChangeFlag();
    return CheckNeedMeasure(flag) || CheckNeedLayout(flag);
}

bool CheckMeasureFlag(PropertyChangeFlag flag) {
    return ((flag & PROPERTY_UPDATE_MEASURE) == PROPERTY_UPDATE_MEASURE) ||
           ((flag & PROPERTY_UPDATE_BY_CHILD_REQUEST) == PROPERTY_UPDATE_BY_CHILD_REQUEST);
}
```

## 二、完整传播链路追踪

### 当前组件树

```
root (RootViewCI, MeasureBoundary=true, 因为 setLayoutRect)
└── wrapper (ViewCI, flex:1, FlexNode, selfIdealSize=INVALID)
    ├── layoutAnimRow (ViewCI, flexDirection:row, FlexNode, selfIdealSize=INVALID)
    │   ├── tag=2 (Animated.View, width动画, selfIdealSize=VALID)
    │   └── tag=10 (静态邻居, selfIdealSize=VALID)
    ├── animatedBox (transform动画, selfIdealSize=VALID)
    └── ScrollView
        └── contentContainer
            └── row × 300
                └── box × 5 = 1500 个 View
```

### 动画帧脏标记传播路径

```
step 1: tag=2 调用 setSize(width=102, height=50)
        → UpdateUserDefinedIdealSize → PROPERTY_UPDATE_MEASURE
        → MarkDirtyNode → tag=2 非 MeasureBoundary
        → IsNeedRequestParentMeasure:
          layoutFlag = PROPERTY_UPDATE_MEASURE (不是 BY_CHILD_REQUEST)
          → CheckNeedRequestParentMeasure → true
        → RequestParentDirty() → layoutAnimRow 标记 BY_CHILD_REQUEST
        → tag=2 return (不加入 dirty list)

step 2: layoutAnimRow 的 MarkDirtyNode(BY_CHILD_REQUEST)
        → 非 MeasureBoundary
        → IsNeedRequestParentMeasure:
          layoutFlag == BY_CHILD_REQUEST ✓
          selfIdealSize->IsValid()? → layoutAnimRow 无显式 width/height → INVALID
          → return true (需要向上传播)
        → RequestParentDirty() → wrapper 标记 BY_CHILD_REQUEST
        → layoutAnimRow return

step 3: wrapper 的 MarkDirtyNode(BY_CHILD_REQUEST)
        → 非 MeasureBoundary
        → IsNeedRequestParentMeasure:
          layoutFlag == BY_CHILD_REQUEST ✓
          selfIdealSize->IsValid()? → wrapper 用 flex:1，无显式 width/height → INVALID
          → return true
        → RequestParentDirty() → root 标记 BY_CHILD_REQUEST
        → wrapper return

step 4: root 的 MarkDirtyNode(BY_CHILD_REQUEST)
        → root 是 MeasureBoundary (setLayoutRect 设置)
        → (!isMeasureBoundary && ...) = false → 不传播
        → root 加入 dirty list
```

### 布局阶段（下一 vsync）

```
step 5: root.Measure()
        → constraint unchanged，但 CheckNeedForceMeasure = true (BY_CHILD_REQUEST)
        → root FlexLayoutAlgorithm::Measure 运行
        → 遍历所有子节点调用 Measure(constraint)

step 6: wrapper.Measure(constraint)
        → constraint unchanged
        → CheckNeedForceMeasure: wrapper 有 BY_CHILD_REQUEST → true
        → wrapper FlexLayoutAlgorithm::Measure 运行
        → 遍历所有子节点：

  step 6a: layoutAnimRow.Measure(constraint)
           → 有 BY_CHILD_REQUEST 标记 → 需要 measure
           → FlexLayoutAlgorithm::Measure 运行
           → 测量 tag=2 (有 PROPERTY_UPDATE_MEASURE) 和 tag=10 (无标记但约束可能变化)
           → 共 2 个子节点 ✅ 正常

  step 6b: animatedBox.Measure(constraint)
           → constraint unchanged + 无脏标记(transform不影响layout)
           → SkipMeasure ✅

  step 6c: ScrollView.Measure(constraint)
           → 🔑 关键问题：ScrollView 自身无脏标记
           → 但 constraint 可能改变！
           → 如果 layoutAnimRow 高度不变 → ScrollView 可用空间不变 → SkipMeasure ✅
           → 如果 layoutAnimRow 高度变化 → ScrollView 约束变化 → 必须 measure → ❌
```

### 关键判定：ScrollView 的约束是否真的变化？

**分析**：tag=2 的动画只改变 **width**（102→254），height 始终为 50。layoutAnimRow 使用 `flexDirection: 'row'`，其子节点 height 不变。wrapper 使用默认 column 方向，layoutAnimRow 在交叉轴(width)变化不影响主轴(height)分配。

**结论**：理论上 ScrollView 的约束不应变化，ArkUI 应该跳过 ScrollView 的 measure。

但即使 ArkUI 跳过了深层 measure，**Flex 引擎仍需遍历 wrapper 的所有直接子节点**（调用 Measure() 并检查是否需要跳过），这个遍历本身就有开销。而且 `FlexLayoutAlgorithm::Measure` 包含**两轮**遍历（first measure + secondary measure），加上 `MeasureOutOfLayoutChildren` 等，对于大量节点的容器仍有性能影响。

## 三、FlexLayoutAlgorithm 两轮测量机制

**源码** (`flex_layout_algorithm.cpp:1088-1159`)：

```cpp
void FlexLayoutAlgorithm::Measure(LayoutWrapper* layoutWrapper) {
    const auto& children = layoutWrapper->GetAllChildrenWithBuild(); // 获取所有子节点
    InitFlexProperties(layoutWrapper);
    TravelChildrenFlexProps(layoutWrapper);  // 遍历所有子节点收集 flex 属性
    
    // 第一轮：测量所有子节点
    MeasureAndCleanMagicNodes(layoutWrapper, flexItemProperties);
    
    // 第二轮：grow/shrink 调整
    SecondaryMeasureByProperty(flexItemProperties, layoutWrapper);
    
    // position 节点测量
    MeasureOutOfLayoutChildren(layoutWrapper);
    
    // 最终尺寸计算
    SetFinalRealSize(layoutWrapper, realSize, layoutPolicy);
}
```

在 `MeasureAndCleanMagicNodes` 中（line 583-629）：

```cpp
for (auto& child : childList) {
    childLayoutWrapper->Measure(child.layoutConstraint);  // 对每个子节点调用 Measure
    UpdateAllocatedSize(childLayoutWrapper, crossAxisSize_);
    // ...
}
```

**即使子节点的 Measure 内部 SkipMeasure，Flex 引擎仍然需要：**
1. 遍历所有子节点
2. 调用 Measure() 函数（有函数调用开销）
3. 获取子节点尺寸用于 allocatedSize 计算
4. 在第二轮中再次遍历

## 四、日志证据重新解读

```
13:17:34.693 - 初始化阶段，创建 1500+ 组件
13:17:35.551 - ==com.rnoh.tester LOGS OVER PROC QUOTA, 24797 DROPPED==
              ↑ 大部分丢弃日志来自初始创建阶段，不完全是动画级联

13:17:35.551 - [MeasureDiag] updateProps tag=2 width=102.047
13:17:35.586 - [MeasureDiag] updateProps tag=2 width=108.082  (约35ms后)
13:17:35.617 - [MeasureDiag] updateProps tag=2 width=114.401  (约31ms后)

13:17:36.558 - ==com.rnoh.tester LOGS OVER PROC QUOTA, 299 DROPPED==
              ↑ 这 299 条更可能来自动画运行期间
```

**修正判断**：初始 24797 条丢弃日志主要来自组件**创建阶段**。动画运行期间的额外丢弃日志（299条）表明仍有性能问题，但不如最初估计严重。

## 五、最终根因总结

### 根因 1（主要）：脏标记无阻挡传播到根节点

`layoutAnimRow` 和 `wrapper` 均无有效 `selfIdealSize`（它们使用 auto/flex 布局而非固定尺寸），导致脏标记从 tag=2 一路传播到 root，触发 **root → wrapper → 所有子节点** 的 measure 级联。

### 根因 2（次要）：Flex 引擎全量遍历

即使 ArkUI 的 SkipMeasure 优化跳过了未变化子节点的深层 measure，Flex 引擎的 `MeasureAndCleanMagicNodes` 仍需遍历 wrapper 的所有直接子节点、调用 Measure、更新 allocatedSize，二次遍历 SecondaryMeasureByProperty 等。

### 根因 3（框架层）：RNOH DirectBinding 每帧重新计算所有布局属性

在 `DirectNodeManager::updateProps` 中，每次动画帧都会重新 `applyMarginToNode`、`applyPaddingToNode`、`applyFlexItemPropertiesToNode`、`applyFlexContainerPropertiesToNode`，以及 `calculateLayoutMetrics` + `setLayout` → `onLayoutChanged` → `setSize`，引发完整的脏标记传播。

---

# 六、最终解决方案

## 方案总览

| 方案 | 原理 | 实现难度 | 效果 | 优先级 |
|-----|------|---------|------|-------|
| **A. 父容器 selfIdealSize 优化** | 设置父容器固定尺寸阻止脏传播 | 低 | **根本解决** | **P0** |
| B. setSize 尺寸缓存 | 避免相同尺寸重复 setAttribute | 低 | 减少冗余调用 | P0 |
| C. updateProps 布局属性缓存 | 避免每帧重复设置布局属性 | 中 | 减少 ArkUI 开销 | P1 |
| D. NODE_LAYOUT_RECT 做 MeasureBoundary | 利用 setLayoutRect 的隐藏能力 | 中 | 根本解决 | P1 |
| E. transform 替代布局动画 | 用 NODE_SCALE 替代 NODE_WIDTH | 低 | 完全消除级联 | P2（视觉差异） |

## 方案 A（推荐 P0）：父容器 selfIdealSize 优化

### 原理

利用 ArkUI 源码中的 `IsNeedRequestParentMeasure()` 优化机制：

```
当中间容器有 selfIdealSize->IsValid() (width+height 都已设置):
  → 子节点变化的 PROPERTY_UPDATE_BY_CHILD_REQUEST 不向上传播
  → 脏标记止步于该容器
  → 只有该容器及其子树需要 re-measure
```

### 实现策略

在 DirectBinding 的初始布局完成后，对于使用 auto/flex 尺寸的中间 FlexNode 容器，**主动调用 `setAttribute(NODE_WIDTH/HEIGHT)` 设置其当前计算后的实际尺寸**。这会设置 `selfIdealSize`，使其成为隐式的传播阻断点。

### 代码实现

```cpp
// DirectNodeManager.cpp - 新增方法

void DirectNodeManager::setSelfIdealSizeForContainers(
    facebook::react::SurfaceId surfaceId) {
  // 在初始布局完成后调用
  auto rootInstance = m_registry->findByTag(surfaceId);
  if (!rootInstance) return;
  
  // 递归设置所有 FlexNode 容器的 selfIdealSize
  std::function<void(ComponentInstance::Shared)> setIdealSize;
  setIdealSize = [&setIdealSize](ComponentInstance::Shared instance) {
    if (!instance) return;
    
    auto metrics = instance->getLayoutMetrics();
    auto& arkNode = instance->getLocalRootArkUINode();
    
    // 只对有子节点的容器设置（不影响叶子节点）
    if (!instance->getChildren().empty() && 
        metrics.frame.size.width > 0 && 
        metrics.frame.size.height > 0) {
      // 设置 NODE_WIDTH/HEIGHT 使 selfIdealSize 有效
      // 这不改变视觉效果（尺寸值与当前相同）
      // 但会让 IsNeedRequestParentMeasure() 返回 false
      arkNode.setSize(metrics.frame.size);
    }
    
    for (const auto& child : instance->getChildren()) {
      setIdealSize(child);
    }
  };
  
  setIdealSize(rootInstance);
}
```

### 调用时机

```cpp
// 在 flushOperations 完成后的首帧
void DirectNodeManager::flushOperations() {
  // ... 执行所有操作 ...
  
  // 首次布局完成后，设置容器的 selfIdealSize
  if (m_isFirstFlush) {
    m_isFirstFlush = false;
    // 延迟到下一帧执行（确保 ArkUI 布局完成）
    m_taskExecutor->runTask(TaskThread::MAIN, [weakSelf = weak_from_this()]() {
      auto self = weakSelf.lock();
      if (self) {
        // 遍历所有 surface
        for (auto& [surfaceId, _] : self->m_layoutConstraints) {
          self->setSelfIdealSizeForContainers(surfaceId);
        }
      }
    });
  }
}
```

### 效果

```
优化前：
setSize(tag=2) → layoutAnimRow dirty → wrapper dirty → root dirty
  → root Measure → wrapper Measure → 所有子节点 Measure

优化后（wrapper 有 selfIdealSize）：
setSize(tag=2) → layoutAnimRow dirty → wrapper 有 selfIdealSize → 传播停止！
  → wrapper Measure → wrapper 的子节点 Measure
  → ScrollView constraint unchanged + 无脏标记 → SkipMeasure ✅
```

### 注意事项

1. 横竖屏切换时需要重新设置：在 `onConstraintsChanged` 中清除并重新设置
2. 对于使用 flex 属性的容器，设置固定尺寸后其 flex 行为可能受影响。需要在 `onConstraintsChanged` 时先重置再让 ArkUI 重新计算

## 方案 B（P0）：setSize 尺寸缓存

### 原理

在 `ArkUINode::setSize()` 中增加缓存，避免相同尺寸重复调用 `setAttribute`。

### 代码实现

```cpp
// ArkUINode.h - 添加缓存成员
class ArkUINode {
protected:
  float m_cachedSetSizeWidth = -1.0f;
  float m_cachedSetSizeHeight = -1.0f;
};

// ArkUINode.cpp - 修改 setSize
ArkUINode& ArkUINode::setSize(facebook::react::Size const& size) {
  // 🔑 尺寸未变化，跳过 setAttribute（避免触发脏标记）
  if (m_cachedSetSizeWidth == size.width && 
      m_cachedSetSizeHeight == size.height) {
    return *this;
  }
  m_cachedSetSizeWidth = size.width;
  m_cachedSetSizeHeight = size.height;
  
  // 原有逻辑...
  ArkUI_NumberValue widthValue[] = {static_cast<float>(size.width > 0 ? size.width : 0.01)};
  ArkUI_AttributeItem widthItem = {widthValue, 1};
  m_nodeApi->setAttribute(m_nodeHandle, NODE_WIDTH, &widthItem);
  
  ArkUI_NumberValue heightValue[] = {static_cast<float>(size.height > 0 ? size.height : 0.01)};
  ArkUI_AttributeItem heightItem = {heightValue, 1};
  m_nodeApi->setAttribute(m_nodeHandle, NODE_HEIGHT, &heightItem);
  
  this->saveSize(static_cast<int32_t>(size.width), static_cast<int32_t>(size.height));
  return *this;
}
```

### 效果

对于动画节点，每帧尺寸都变化，缓存无效。但对于**静态组件被级联 setLayout 时**，如果尺寸未变，可避免触发 `PROPERTY_UPDATE_MEASURE` 脏标记。

## 方案 C（P1）：updateProps 布局属性缓存

### 原理

当前 `DirectNodeManager::updateProps` 每次动画帧都重新计算和应用所有布局属性（margin、padding、flex 属性等），即使它们没有变化。增加 Props 变化检测，只在相关属性真正变化时才重新应用。

### 代码实现

```cpp
// DirectNodeManager.cpp - 修改 updateProps
void DirectNodeManager::updateProps(const DirectNodeOp& op) {
  // ...
  if (op.props) {
    auto oldProps = componentInstance->getProps();
    componentInstance->setProps(op.props);
    
    auto viewProps = std::dynamic_pointer_cast<const ViewProps>(op.props);
    if (viewProps) {
      auto oldViewProps = std::dynamic_pointer_cast<const ViewProps>(oldProps);
      
      // 🔑 只在布局相关属性变化时才重新应用布局
      bool layoutPropsChanged = !oldViewProps || 
          layoutPropsNeedUpdate(*oldViewProps, *viewProps);
      
      if (layoutPropsChanged) {
        // 重新应用布局属性（现有逻辑）
        DirectNodeLayoutHelper::applyMarginToNode(arkNode, *viewProps);
        DirectNodeLayoutHelper::applyPaddingToNode(arkNode, *viewProps);
        // ...
      }
      
      // 只在尺寸真正变化时才 setSize
      bool sizeChanged = !oldViewProps || 
          sizeNeedUpdate(*oldViewProps, *viewProps);
      
      if (sizeChanged) {
        auto layoutMetrics = calculateLayoutMetrics(*viewProps, parentSize);
        // setLayout → onLayoutChanged → setSize
        componentInstance->setLayout(sizeMetrics);
      }
    }
  }
}

// 辅助函数：检查布局属性是否变化
bool DirectNodeManager::layoutPropsNeedUpdate(
    const ViewProps& oldProps, const ViewProps& newProps) {
  return oldProps.yogaStyle != newProps.yogaStyle;
}

bool DirectNodeManager::sizeNeedUpdate(
    const ViewProps& oldProps, const ViewProps& newProps) {
  auto oldWidth = oldProps.yogaStyle.dimension(yoga::Dimension::Width);
  auto newWidth = newProps.yogaStyle.dimension(yoga::Dimension::Width);
  auto oldHeight = oldProps.yogaStyle.dimension(yoga::Dimension::Height);
  auto newHeight = newProps.yogaStyle.dimension(yoga::Dimension::Height);
  return oldWidth != newWidth || oldHeight != newHeight;
}
```

## 方案 D（P1）：利用 NODE_LAYOUT_RECT 做 MeasureBoundary

### 原理

`ViewAbstract::SetLayoutRect` 内部会调用 `SetIsMeasureBoundary(true)`。对于**不需要参与父容器 Flex 布局**的容器（如 wrapper 是 root 的唯一子节点），可以使用 `NODE_LAYOUT_RECT` 设置其尺寸，使其成为 MeasureBoundary。

### 代码实现

```cpp
// 对于 root 的直接子节点（wrapper），使用 setLayoutRect
void DirectNodeManager::createNode(const DirectNodeOp& op) {
  // ...
  componentInstance->finalizeUpdates();
  
  // 如果是 root 的直接子节点且使用 flex:1
  // 可以考虑在 appendChild 后使用 setLayoutRect
}

// 在 appendChild 中：如果 wrapper 的父节点是 root
void DirectNodeManager::appendChild(const DirectNodeOp& op) {
  // ...
  
  // 如果子节点是 root 的直接子节点且使用 flex:1
  if (parentInstance->getTag() == op.surfaceId) {
    auto parentMetrics = parentInstance->getLayoutMetrics();
    // 使用 setLayoutRect 设置为父容器的完整尺寸
    // 这同时设置了 MeasureBoundary
    childInstance->getLocalRootArkUINode().setLayoutRect(
        {0, 0},
        parentMetrics.frame.size,
        parentMetrics.pointScaleFactor);
  }
}
```

### 副作用

使用 `NODE_LAYOUT_RECT` 的节点会**退出其父容器的 Flex 空间计算**。因此此方案只适合：
- 作为 root 唯一子节点的 wrapper
- 布局固定的中间容器

## 方案 E（P2）：transform 替代布局动画

### 原理

使用 `NODE_SCALE` 替代 `NODE_WIDTH` 实现视觉效果变化。`NODE_SCALE` 不触发 `PROPERTY_UPDATE_MEASURE`，仅影响渲染层。

### 代码实现

```cpp
// ArkUINode.cpp - 新增方法
ArkUINode& ArkUINode::setScaleForAnimation(float scaleX, float scaleY) {
  ArkUI_NumberValue scaleValue[] = {{.f32 = scaleX}, {.f32 = scaleY}};
  ArkUI_AttributeItem scaleItem = {scaleValue, 2};
  m_nodeApi->setAttribute(m_nodeHandle, NODE_SCALE, &scaleItem);
  return *this;
}

// ViewComponentInstance.cpp - 检测动画节点
void ViewComponentInstance::onLayoutChanged(const LayoutMetrics& metrics) {
  if (isAnimationNode() && m_originalWidth > 0) {
    float scaleX = metrics.frame.size.width / m_originalWidth;
    arkNode.setScaleForAnimation(scaleX, 1.0);
    // 保持固定宽度，不触发 Flex 引擎
  } else {
    // 普通节点：原有逻辑
    arkNode.setSize(metrics.frame.size);
  }
}
```

### 限制

- 视觉差异：scale 从中心缩放 vs width 从边缘扩展
- 需要 NODE_TRANSFORM_CENTER 调整缩放原点
- 不影响实际布局，邻居节点位置不会随之变化

---

## 七、推荐实施路径

### 第一阶段（立即实施）

1. **方案 B：setSize 缓存** - 最低风险，减少冗余 setAttribute 调用
2. **方案 A：selfIdealSize 优化** - 核心优化，阻止脏标记传播

### 第二阶段（验证后实施）

3. **方案 C：updateProps 属性变化检测** - 减少每帧布局属性重复设置
4. **方案 D：MeasureBoundary** - 对 wrapper 使用 setLayoutRect

### 第三阶段（架构优化）

5. **方案 E：transform 替代** - 完全消除布局级联，但需评估视觉影响

---

## 八、验证方法

### 8.1 日志验证

```
优化前：
[MeasureDiag] setSize w=102.047 h=50  (tag=2)
[MeasureDiag] setSize w=60 h=60       (tag=10)
... 大量 Flex 引擎内部日志 ...

优化后（方案 A 生效）：
[MeasureDiag] setSize w=102.047 h=50  (tag=2)
[MeasureDiag] wrapper selfIdealSize valid → propagation stopped
```

### 8.2 HiTrace/Profiler 验证

- 对比每帧 UI 线程 FlexLayoutAlgorithm::Measure 的调用次数和深度
- 对比每帧 FrameNode::Measure 的 SkipMeasure 比例

### 8.3 FPS 验证

- 使用 PerfMonitor 对比优化前后的帧率
- 关注 JankFrame 出现频率

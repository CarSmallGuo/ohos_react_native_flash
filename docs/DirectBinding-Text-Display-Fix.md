# DirectBinding 模式下文字不显示问题分析与解决方案

## 1. 问题现象

橙色按钮上的文字"点击"未显示。日志显示 Paragraph(tag=16) 节点被 FlexMeasure 测量为 **0×0**：

```
FirstPass child[0] handle=392951736416 measured=0x0 (raw w=0 h=0)
```

## 2. 组件树结构

```
tag=20 (TouchableOpacity/View, 无尺寸)
  └── tag=18 (View, width=80 height=80, 橙色背景, justifyContent=center, alignItems=center)
        └── tag=16 (Paragraph/Text, "点击", 无显式尺寸, 内容自适应)
```

## 3. 标准 MountingManager 路径（非 DirectBinding）

在标准路径中，Paragraph 的文字内容设置流程如下：

### 3.1 调用顺序 (`MountingManagerCAPI::updateComponentWithShadowView`)

```cpp
// MountingManagerCAPI.cpp:229-240
void MountingManagerCAPI::updateComponentWithShadowView(
    ComponentInstance::Shared const& componentInstance,
    facebook::react::ShadowView const& shadowView) {
  componentInstance->setShadowView(shadowView);
  componentInstance->setLayout(shadowView.layoutMetrics);  // ① 先设置 layout
  componentInstance->setEventEmitter(shadowView.eventEmitter);
  componentInstance->setState(shadowView.state);           // ② 后设置 state
  componentInstance->setProps(shadowView.props);
}
```

**关键点**：`setLayout()` 在 `setState()` 之前调用。

### 3.2 setLayout 的作用

```cpp
// CppComponentInstance.h:207-222
void setLayout(facebook::react::LayoutMetrics layoutMetrics) override {
    this->onLayoutChanged(layoutMetrics);
    m_layoutMetrics = layoutMetrics;  // ← 填充 m_layoutMetrics（包含 Yoga 计算的尺寸）
}
```

在标准路径中，Yoga 已经计算出 Paragraph 的布局尺寸（如 `{width: 32, height: 19}`），
`m_layoutMetrics.frame.size` 是有效值。

### 3.3 setState 触发 onStateChanged

```cpp
// TextComponentInstance.cpp:159-206
void TextComponentInstance::onStateChanged(SharedConcreteState const& textState) {
    auto const& stateData = textState->getData();
    auto const& fragments = stateData.attributedString.getFragments();
    
    auto contentSize = m_layoutMetrics.getContentFrame().size;
    if (std::isnan(contentSize.width) || contentSize.width <= 0) {
        return;  // ← 早期返回保护
    }
    
    // ✅ contentSize.width > 0，继续执行：
    m_textStorage = textMeasurer->createTextStorage(...);                    // 创建文字排版
    m_textNode.setTextContentWithStyledString(m_textStorage->styledString);  // 设置样式化文字
    m_textNode.setTextContent(m_textContent);                                // 设置纯文本
    this->setTextAttributes(fragments[0].textAttributes);                    // 设置文字属性
}
```

**标准路径成功**：因为 `m_layoutMetrics` 已被 `setLayout()` 填充，`contentSize.width > 0`。

## 4. DirectBinding 路径（当前问题路径）

### 4.1 调用顺序 (`DirectNodeManager::createNodeLightweight`)

```cpp
// DirectNodeManager.cpp:843-882
bool DirectNodeManager::createNodeLightweight(const DirectNodeOp& op) {
    auto componentInstance = m_factory->create(op.tag, ...);
    m_registry->insert(componentInstance);
    
    componentInstance->setProps(op.props);
    componentInstance->setState(op.state);         // ← 触发 onStateChanged
    componentInstance->setEventEmitter(op.eventEmitter);
    // ⚠️ 没有 setLayout() 调用！
}
```

`applyPropsAndStateToInstance` 也一样：

```cpp
// DirectNodeManager.cpp:561-578
void DirectNodeManager::applyPropsAndStateToInstance(...) {
    componentInstance->setProps(op.props);
    componentInstance->setState(op.state);         // ← 触发 onStateChanged
    componentInstance->setEventEmitter(op.eventEmitter);
    // ⚠️ 没有 setLayout() 调用！
}
```

### 4.2 calculateAndApplyLayout 对 Paragraph 的处理

```cpp
// DirectNodeManager.cpp:749-757（情况5：Auto Size）
else {
    LOG(INFO) << "tag=" << op.tag << " -> BRANCH: Auto Size (content-based)";
    // 不设置任何尺寸属性，让 ArkUI 根据内容自动计算
    // ⚠️ 也没有调用 updateLayoutMetricsSizeOnly()！
}
```

Paragraph(tag=16) 没有显式 width/height，走的是 "Auto Size" 分支，
该分支既不设置尺寸，也**不调用 `updateLayoutMetricsSizeOnly()`**。

日志验证：只有 View 类型的 tag 收到了 `updateLayoutMetricsSizeOnly` 调用：
```
updateLayoutMetricsSizeOnly tag=6 size=80x80    ← View
updateLayoutMetricsSizeOnly tag=10 size=80x80   ← View
updateLayoutMetricsSizeOnly tag=18 size=80x80   ← View (橙色按钮)
// ⚠️ 没有 tag=16（Paragraph）！
```

### 4.3 因果链（两个叠加原因）

DirectBinding 模式下文字不显示，存在**两个叠加的根本原因**（详见第 12 节源码级分析）：

#### 原因 A：State.attributedString 为空（createNode 时的初始状态）

```
createNode(Paragraph)
  → createInitialState() → ConcreteShadowNode::initialStateData() → return {}
  → ParagraphState{ attributedString: 空, paragraphAttributes: 默认 }
  → pushCreate(tag, props, state=空, ...)
  → 后续 createNodeLightweight:
      setState(op.state)         // op.state 中 attributedString 为空
      → onStateChanged():
        fragments.empty()        // ★ true！
        → disposeTextStorage() + return
        → TextNode 没有设置任何文字内容
```

**原因**：Paragraph 的初始 State 由 `ConcreteShadowNode::initialStateData()` 返回默认构造 `{}`，
`attributedString` 为空。标准 Fabric 路径在 Yoga 布局阶段通过 `buildAttributedString` 遍历
children 构建完整的 AttributedString 并写入 State，但 **DirectBinding 绕过了整个 Yoga/commit 管线**。

#### 原因 B：contentSize.width <= 0（即使 State 有内容）

```
DirectBinding 模式
  → 没有 setLayout() 调用（见 4.1 节）
  → m_layoutMetrics 为默认值（size=0）
  → onStateChanged() 中 contentSize.width <= 0
  → return（早期返回）
  → TextNode 没有设置任何文字内容
```

**原因**：DirectBinding 不通过 MountingManager 调用 `setLayout()`，
且 Paragraph 走 "Auto Size" 分支不调用 `updateLayoutMetricsSizeOnly()`（见 4.2 节）。

#### 两个原因的叠加效果

```
首次 setState（createNodeLightweight）
  → 命中原因 A：fragments.empty() → return（文字丢失）

即使修复了原因 A（通过 completeRoot 重建 State 提供完整 fragments）：
  → 仍命中原因 B：contentSize.width <= 0 → return（文字仍丢失）

必须同时修复两个原因，文字才能正常显示：
  → 修复 A：completeRoot 中重建 Paragraph State（见第 11.1 节时序图）
  → 修复 B：onStateChanged 中 fallback 大宽度（见第 7 节方案）
  → TextNode 有 styled string → measureNode() → 正确尺寸 → 文字渲染
```

## 5. ArkUI Text 节点测量机制

ArkUI 的 `ARKUI_NODE_TEXT` 节点在接收 `measureNode()` 调用时的行为：

1. **有 `NODE_TEXT_CONTENT`**：基于文字内容 + 字体属性（fontSize, fontWeight 等）计算固有尺寸
2. **有 `NODE_TEXT_CONTENT_WITH_STYLED_STRING`**：基于样式化字符串计算
3. **两者都没有**：返回 0×0（当前情况）

`NODE_TEXT_CONTENT` 是 ArkUI TEXT 节点最基础的属性，只要设置了文字内容和基本字体属性，
`measureNode()` 就能返回正确的文字固有尺寸，无需事先知道容器大小。

## 6. 初始方案（基础 API 降级）及其缺陷

### 方案描述

在 `onStateChanged` 中，当 `contentSize.width <= 0` 时，从 fragments 提取纯文本和字体属性，
通过 `setTextContent` / `setFontSize` / `setFontColor` / `setFontWeight` 基础 API 设置。

### 缺陷分析

| 问题 | 说明 |
|------|------|
| **多 Fragment 富文本丢失样式** | 只读 `fragments[0]`，嵌套 `<Text>` 的差异化样式全部丢失。`setTextContentWithStyledString` 才是处理富文本的正确路径 |
| **无后续修正机制** | `updateLayoutMetricsSizeOnly` 不会重新触发 `onStateChanged`，文字永远停留在降级状态 |
| **`pointScaleFactor` 未被使用** | 传入 `setFontSize(16)` 而非 `setFontSize(16 * scale)`，但 ArkUI TEXT 节点的 `setFontSize` 接受 vp 值，无需手动乘以 scale——不过这也说明和标准路径的行为不一致 |
| **本质是绕过问题** | 不是修复 styled string 流程，而是用另一套 API 替代 |

**结论：该方案只适用于单 fragment 简单文字，不是通用方案。**

---

### 修复策略总览

根据第 4.3 节的因果链分析，修复文字不显示问题需要**同时解决两个叠加的根因**：

| 根因 | 修复措施 | 实现位置 |
|------|---------|----------|
| **原因 A**：State.attributedString 为空 | 在 `completeRoot` 中遍历 Paragraph 节点，调用 `buildAttributedString` 重建完整 State 并 `pushUpdateState` | `UIManagerBinding.cpp` completeRoot handler |
| **原因 B**：contentSize.width <= 0 | 在 `onStateChanged` 中检测 DirectBinding + width<=0 时，使用大宽度 fallback 走完整 styled string 流程 | `TextComponentInstance.cpp` onStateChanged |

- 以下**第 7 节**描述原因 B 的修复方案（onStateChanged fallback）
- 原因 A 的修复（completeRoot 重建 State）在**第 11.1 节**时序图中体现
- 两者的源码级分析详见**第 12 节**

---

## 7. 通用方案：用大宽度 fallback 走完整 styled string 流程（修复原因 B）

### 核心思路

`contentSize.width` 在标准路径中用于两个用途：
1. 作为 `ArkUITypography` 的排版宽度约束（控制换行位置）
2. 作为 `TextStorage` 的缓存 key

但 `ArkUITypography` 构造函数已有安全保护（ArkUITypography.h:139-141）：

```cpp
facebook::react::Float scaledWidth = m_layoutConstraints.maximumSize.width * m_scale;
if (isnan(scaledWidth) || scaledWidth <= 0) {
    scaledWidth = std::numeric_limits<decltype(scaledWidth)>::max();  // ← 自动回退到无限宽
}
OH_Drawing_TypographyLayout(m_typography.get(), scaledWidth);
```

且 `ArkUITypography` 使用的 `m_scale` 来自 `TextMeasurer::m_scale`（已从 DisplayMetrics 初始化），
**不是**来自 `layoutContext.pointScaleFactor`：

```cpp
// TextMeasurer.cpp:186-192
auto typography = ArkUITypography(
    styledString.get(), ...,
    layoutConstraints,
    m_scale,            // ← TextMeasurer 自身的 scale，始终有效
    textAlign);
```

所以：当 `contentSize.width <= 0` 时，用一个**大的 fallback 宽度**调用 `createTextStorage`，
整个 styled string 流程（包括多 fragment 样式、行内图片等）都能正常运行。

### 方案设计

```
onStateChanged(textState)
  │
  ├─ fragments 为空 → disposeTextStorage() → return
  │
  ├─ contentSize.width > 0（标准路径，不变）
  │   → getTextStorage() / createTextStorage() → setTextContentWithStyledString()
  │
  └─ contentSize.width <= 0（DirectBinding fallback 路径）★ 修改
      → fallbackSize = {10000, 10000}  (足够大，文字不会在此处换行)
      → scaleFactor = textMeasurer 内部已持有正确值
      → createTextStorage(attributedString, paragraphAttributes,
                          {m_layoutMetrics.pointScaleFactor},    // 仅影响缓存 key
                          {fallbackSize, fallbackSize})          // 宽约束
      → setTextContentWithStyledString(styledString)  ★ 完整 styled string
      → setTextContent(textContent)
      → setTextAttributes()
```

### 修改代码（`TextComponentInstance.cpp`）

```cpp
void TextComponentInstance::onStateChanged(SharedConcreteState const& textState) {
    CppComponentInstance::onStateChanged(textState);
    m_touchTargetChildrenNeedUpdate = true;
    auto const& stateData = textState->getData();
    auto const& fragments = stateData.attributedString.getFragments();
    if (fragments.empty()) {
        this->disposeTextStorage();
        return;
    }
    auto const& paragraphLayoutManager = stateData.layoutManager.lock();
    auto textMeasurer = static_cast<TextMeasurer*>(
        paragraphLayoutManager->getNativeTextLayoutManager());
    RNOH_ASSERT(textMeasurer);

    this->disposeTextStorage();

    auto contentSize = m_layoutMetrics.getContentFrame().size;
    float scaleFactor = m_layoutMetrics.pointScaleFactor;

    // ★ DirectBinding fallback：layoutMetrics 尚未初始化时使用大宽度
    if (std::isnan(contentSize.width) || contentSize.width <= 0) {
        contentSize = {10000.0f, 10000.0f};
    }
    if (std::isnan(scaleFactor) || scaleFactor <= 0) {
        scaleFactor = 1.0f;  // fallback；实际 ArkUITypography 内部用 TextMeasurer::m_scale
    }

    m_textStorage = textMeasurer->getTextStorage(
        {stateData.attributedString,
         stateData.paragraphAttributes,
         {scaleFactor},
         static_cast<int>(ceil(contentSize.width * scaleFactor))});
    if (m_textStorage == nullptr) {
        m_textStorage = textMeasurer->createTextStorage(
            stateData.attributedString,
            stateData.paragraphAttributes,
            {scaleFactor},
            {contentSize, contentSize});
    }

    RNOH_ASSERT(m_textStorage);
    m_textNode.setTextContentWithStyledString(m_textStorage->styledString.get());
    std::stringstream ss;
    for (auto const& fragment : fragments) {
        ss << fragment.string;
    }
    m_textContent = ss.str();
    m_textNode.setTextContent(m_textContent);

    this->setTextAttributes(fragments[0].textAttributes);
}
```

### 为什么这是通用方案

| 特性 | 基础 API 降级 | Styled String Fallback |
|------|:---:|:---:|
| 单 fragment 简单文字 | ✅ | ✅ |
| 多 fragment 富文本 | ❌ 样式丢失 | ✅ 完整保留 |
| 行内图片 attachment | ❌ 不支持 | ✅ |
| 标准路径向后兼容 | ✅ | ✅ |
| ArkUI `measureNode()` 可测量 | ✅ | ✅ |
| 代码改动量 | 大（新增逻辑分支） | 小（删除早期 return，加 3 行 fallback） |

关键原理：

1. **`NODE_TEXT_CONTENT_WITH_STYLED_STRING` 向 ArkUI TEXT 节点提供完整的富文本内容和样式**——
   ArkUI 在 `measureNode()` 时基于节点自身约束重新计算换行和尺寸，
   不受 styled string 创建时的排版宽度影响

2. **`ArkUITypography` 使用的 `m_scale` 来自 `TextMeasurer`（在应用启动时从 DisplayMetrics 初始化）**，
   不依赖 `m_layoutMetrics.pointScaleFactor`，即使后者为 0 也不会除零

3. **`contentSize = {10000, 10000}` 只影响初始排版的换行位置**（文字不会在此处换行），
   不影响 ArkUI 的最终测量和渲染

### 预期效果

```
tag=18 (View, 80x80, Column, alignItems=center, justify=center)
  └── tag=16 (Paragraph, "点击", styled string 已设置)
      FlexMeasure FirstPass:
        constraint = [270×270 x 270×270]  (80dp * 3.375)
        measureNode() → 约 108×64        ← 不再是 0×0
      FlexLayout:
        居中定位在 270×270 容器内 → 文字可见
```

---

## 8. 完整文本测量架构（进阶优化方向）

上述第 7 节方案（配合 `completeRoot` 中的 State 重建）解决了正确性问题。本节描述一种更完整的文本测量架构，
在第 7 节基础上增加**缓存复用**优化，减少 FlexMeasure 阶段的重复测量。

### 8.1 整体思路

```
阶段1: flushOperations → UPDATE_STATE（预测量）
  │
  ├─ 检测到 Paragraph 组件（含文字）
  ├─ 使用大宽度（10000）创建 TextStorage（走完整 styled string 流程）
  ├─ 从 ArkUITypography 获取文字固有尺寸（intrinsicWidth, intrinsicHeight）
  ├─ 将 styled string 设置到 TextNode
  └─ 将固有尺寸缓存到 TextComponentInstance

阶段2: CustomFlexLayout::FlexMeasure（实际布局测量）
  │
  ├─ 获取子节点的布局约束（constraintWidth）
  ├─ 判断：constraintWidth >= cachedIntrinsicWidth ?
  │   │
  │   ├─ YES → 文字不需要换行，直接复用缓存尺寸（跳过 measureNode）
  │   │
  │   └─ NO  → 文字需要换行，调用 measureNode(constraint) 补充测量
  │           （ArkUI TEXT 节点已有 styled string，能正确基于约束重排）
  └─ 使用最终尺寸参与 Flex 分配
```

### 8.2 为什么分两阶段

| 阶段 | 时机 | 已知信息 | 目标 |
|------|------|---------|------|
| 预测量 | `setState()` → `onStateChanged()` | 文字内容、字体属性 | 让 TextNode 有内容，获取固有尺寸 |
| 布局测量 | `FlexMeasure` | 父容器约束 | 确定文字在约束下的实际尺寸 |

在 DirectBinding 模式下，这两个阶段天然分离：
- `onStateChanged` 在 `flushOperations` 处理 UPDATE_STATE 时触发（此时不知道父容器约束）
- `FlexMeasure` 在 ArkUI 节点树建立后由 ArkUI 布局系统触发（此时知道父容器约束）

### 8.3 缓存复用条件

预测量使用大宽度（无换行），得到的 `intrinsicWidth` 是文字的**单行宽度**。

```
约束判断逻辑：
  constraintWidth >= intrinsicWidth × scaleFactor
    → 文字不换行，缓存有效 → 直接用 (intrinsicWidth, intrinsicHeight)
  constraintWidth < intrinsicWidth × scaleFactor
    → 文字需要换行 → 调用 measureNode(constraint) 获取多行尺寸
```

常见场景分析：
- 短文本 "点击"（intrinsicWidth ≈ 32dp），父容器 80dp → **命中缓存**
- 长文本 "这是一段很长的描述文字..."，父容器 200dp < intrinsicWidth → **需补充测量**
- 数字 "99+"（intrinsicWidth ≈ 30dp），父容器 40dp → **命中缓存**

### 8.4 实现要点

#### 8.4.1 TextComponentInstance 新增字段

```cpp
// TextComponentInstance.h
class TextComponentInstance : public CppComponentInstance<ParagraphShadowNode> {
private:
  // ... 现有字段 ...
  
  // ★ 预测量缓存
  float m_cachedIntrinsicWidth = -1.0f;   // 无约束下的文字固有宽度（dp）
  float m_cachedIntrinsicHeight = -1.0f;  // 无约束下的文字固有高度（dp）
  bool m_hasPreMeasureCache = false;       // 是否有有效的预测量缓存

public:
  // 供 FlexMeasure 查询
  bool hasPreMeasureCache() const { return m_hasPreMeasureCache; }
  float getCachedIntrinsicWidth() const { return m_cachedIntrinsicWidth; }
  float getCachedIntrinsicHeight() const { return m_cachedIntrinsicHeight; }
};
```

#### 8.4.2 onStateChanged 中填充缓存

```cpp
void TextComponentInstance::onStateChanged(SharedConcreteState const& textState) {
    // ... 前置检查和 disposeTextStorage 同第 7 节 ...
    
    auto contentSize = m_layoutMetrics.getContentFrame().size;
    float scaleFactor = m_layoutMetrics.pointScaleFactor;
    bool isFallbackPath = false;

    if (std::isnan(contentSize.width) || contentSize.width <= 0) {
        contentSize = {10000.0f, 10000.0f};
        isFallbackPath = true;
    }
    if (std::isnan(scaleFactor) || scaleFactor <= 0) {
        scaleFactor = 1.0f;
    }

    // 创建 TextStorage（完整 styled string 流程）
    m_textStorage = textMeasurer->createTextStorage(...);
    m_textNode.setTextContentWithStyledString(m_textStorage->styledString.get());
    // ... setTextContent, setTextAttributes ...

    // ★ 填充预测量缓存
    if (isFallbackPath) {
        auto measurement = m_textStorage->arkUITypography.getMeasurement();
        m_cachedIntrinsicWidth = measurement.size.width;
        m_cachedIntrinsicHeight = measurement.size.height;
        m_hasPreMeasureCache = true;
    } else {
        m_hasPreMeasureCache = false;  // 标准路径不需要缓存
    }
}
```

#### 8.4.3 FlexMeasure 中使用缓存（可选优化）

```cpp
// CustomFlexLayout.cpp - FlexMeasure FirstPass
for (auto& child : ctx.children) {
    auto childHandle = static_cast<ArkUI_NodeHandle>(child.nodeHandle);
    
    // ★ 尝试使用文本预测量缓存
    // 需要从 nodeHandle → ComponentInstance 的映射
    auto* textInstance = getTextComponentInstance(childHandle);
    if (textInstance && textInstance->hasPreMeasureCache()) {
        float intrinsicWidthPx = textInstance->getCachedIntrinsicWidth() * scaleFactor;
        float constraintMainPx = isHoriz ? availableMainSize : availableCrossSize;
        
        if (constraintMainPx >= intrinsicWidthPx) {
            // 约束 >= 固有宽度，文字不换行，直接用缓存
            child.measuredMainSize = isHoriz ? intrinsicWidthPx : intrinsicHeightPx;
            child.measuredCrossSize = isHoriz ? intrinsicHeightPx : intrinsicWidthPx;
            // 跳过 measureNode()
            continue;
        }
    }
    
    // 正常测量路径
    nodeApi->measureNode(childHandle, constraint);
    // ...
}
```

### 8.5 实施建议

| 阶段 | 内容 | 优先级 |
|------|------|--------|
| **Phase 1** | 第 7 节方案：修改 `onStateChanged` 的 fallback 逻辑（3 行改动） | **P0 - 修复正确性** |
| **Phase 2** | 8.4.1 + 8.4.2：在 `onStateChanged` 中缓存固有尺寸 | P1 - 为优化做准备 |
| **Phase 3** | 8.4.3：FlexMeasure 中利用缓存跳过 `measureNode()` | P2 - 性能优化 |

Phase 1 改动最小，已经能解决当前文字不显示的问题。
Phase 2/3 的缓存复用是性能优化，可在 Phase 1 验证通过后逐步实施。

### 8.6 nodeHandle → ComponentInstance 桥接方案

Phase 3 需要在 FlexMeasure 中从 `ArkUI_NodeHandle` 找到对应的 `TextComponentInstance`。
可选方案：

1. **通过 CustomNode userdata**：`CustomNode` 创建时已注册 `OH_ArkUI_NodeCustomEvent_GetUserData`，
   可以从中获取 `CustomNode*`，再向上找到 `ComponentInstance`
2. **通过 ComponentInstanceRegistry**：FlexMeasure 的调用方持有 registry，
   可通过 tag → ComponentInstance 查找
3. **通过 ArkUI 节点自定义属性**：使用 `NODE_CUSTOM_DATA` 存储 tag 或指针

推荐方案 2，因为 `CustomFlexLayout` 的 delegate 就是 `ViewComponentInstance`，
可以通过 `getChildren()` 获取子组件实例。

---

## 9. 行业对标：各平台文本测量最佳实践

### 9.1 核心概念：两种固有尺寸

所有主流布局引擎都定义了两种文本固有尺寸：

| 概念 | CSS 术语 | 含义 | 举例（"Hello World"） |
|------|---------|------|----------------------|
| **max-content** | `max-content` | 文字不换行时的单行宽度 | 整行 "Hello World" 的宽度 |
| **min-content** | `min-content` | 最长不可断词的宽度 | "World" 的宽度 |

我们的「大宽度预测量」得到的就是 **max-content**，这是行业标准做法。

### 9.2 各平台实现对比

#### Yoga Layout（React Native 的布局引擎）

Yoga 通过 measure function 的 `MeasureMode` 实现：

```
MeasureMode:
  Exactly   → 强制指定尺寸（stretch-fit）
  Undefined → 返回最大自然尺寸（max-content）  ★ 等同于「大宽度测量」
  AtMost    → 返回 min(available, natural)（fit-content）
```

> 参考：https://yogalayout.dev/docs/advanced/external-layout-systems
>
> "Undefined: The measured length in the given axis should be the **maximum natural length** of the content.
>  This corresponds to **max-content sizing**."

Yoga 的 `Undefined` 模式就是不给宽度约束，让文本返回自然宽度——
这与我们用大宽度（10000）测量在语义上完全等价。

#### Android — `MeasureSpec.UNSPECIFIED`

Android 的 `View.onMeasure()` 使用三种模式：

```java
MeasureSpec.EXACTLY      → 父容器指定精确尺寸
MeasureSpec.AT_MOST      → 最大不超过给定值
MeasureSpec.UNSPECIFIED  → 无约束，返回固有尺寸  ★ 等同于「大宽度测量」
```

实践中获取 TextView 固有尺寸：
```java
textView.measure(MeasureSpec.UNSPECIFIED, MeasureSpec.UNSPECIFIED);
int intrinsicWidth = textView.getMeasuredWidth();
int intrinsicHeight = textView.getMeasuredHeight();
```

这与 `measure(0, 0)` 等价，因为 mode=UNSPECIFIED 时 size 被忽略。

#### Flutter — `TextPainter.layout(maxWidth: double.infinity)`

Flutter 使用 `double.infinity` 作为无约束宽度：

```dart
// TextPainter.layout() 默认参数
void layout({double minWidth = 0.0, double maxWidth = double.infinity})
```

Flutter 的 `TextPainter` 还内置了**缓存复用逻辑** `_resizeToFit()`：
如果新约束与缓存兼容（新 maxWidth >= 已测量的文本宽度），
直接复用缓存结果，不重新排版。这与我们第 8.3 节的缓存判断逻辑一致。

Flutter 还提供两个 intrinsic 方法：
```dart
getMaxIntrinsicWidth(height)  → max-content（单行宽度）
getMinIntrinsicWidth(height)  → min-content（最长单词宽度）
```

#### iOS UIKit — `CGFloat.greatestFiniteMagnitude`

iOS 使用极大值作为无约束宽度：

```swift
// 获取 UILabel 固有尺寸
let size = label.sizeThatFits(CGSize(
    width: CGFloat.greatestFiniteMagnitude,  // ★ 等同于「大宽度」
    height: CGFloat.greatestFiniteMagnitude
))
// 或直接使用
label.intrinsicContentSize  // Auto Layout 系统自动计算
```

`CGFloat.greatestFiniteMagnitude ≈ 1.8 × 10^308`，语义上等同于「无限宽度」。

#### CSS / Chromium Blink

CSS 规范定义了三种内容尺寸关键字：

```css
width: min-content;  /* 最小固有宽度（最长不可断词） */
width: max-content;  /* 最大固有宽度（不换行的单行宽度）★ */
width: fit-content;  /* min(max-content, max(min-content, available)) */
```

Blink 引擎在 LayoutNG 中为每个文本节点预计算两个值：
- `minPreferredLogicalWidth`（min-content）
- `maxPreferredLogicalWidth`（max-content）

### 9.3 对标总结

| 平台 | 获取 max-content 的方式 | 我们的等价实现 |
|------|----------------------|---------------|
| Yoga | `MeasureMode::Undefined` | `contentSize = {10000, 10000}` |
| Android | `MeasureSpec.UNSPECIFIED` | `contentSize = {10000, 10000}` |
| Flutter | `maxWidth = double.infinity` | `contentSize = {10000, 10000}` |
| iOS | `width = CGFloat.greatestFiniteMagnitude` | `contentSize = {10000, 10000}` |
| CSS/Blink | `width: max-content` | `contentSize = {10000, 10000}` |

**结论：先用大宽度（或无约束）获取文本 max-content 尺寸，是所有主流布局引擎的标准做法。**

### 9.4 我们的方案与行业标准的对齐度

| 行业最佳实践 | 第 7 节（正确性修复） | 第 8 节（缓存优化） |
|---|:---:|:---:|
| 无约束预测量获取 max-content | ✅ `{10000, 10000}` | ✅ |
| 缓存预测量结果 | ❌ | ✅ `m_cachedIntrinsicWidth` |
| 约束兼容时复用缓存（Flutter `_resizeToFit`） | ❌ 每次走 measureNode | ✅ `constraint >= intrinsicWidth` |
| min-content 计算 | ❌ | ❌（暂不需要） |

min-content 在需要 `flexWrap` 或 `flexShrink` 压缩文本到最小宽度时才需要，
当前场景（按钮文字 "点击"）不涉及，可后续按需添加。

### 9.5 数值选择：10000 vs infinity

各平台对「无约束宽度」的选择不同：

| 平台 | 值 | 类型 |
|------|---|------|
| Flutter | `double.infinity` | 浮点无穷 |
| iOS | `1.8 × 10^308` | 浮点极大值 |
| Android | `0`（mode=UNSPECIFIED 时 size 被忽略） | 整数 |
| 我们 | `10000.0f` | 浮点固定值 |

**10000 是安全且务实的选择**：
- 远大于任何实际屏幕宽度（当前最大折叠屏约 2480dp）
- 避免浮点 infinity 在 ArkUI C-API 中可能引发的边界问题
- `ArkUITypography` 对 `scaledWidth <= 0` 有 `max()` 保护，但对 infinity 的行为未明确
- 如果需要更保守，可改为 `std::numeric_limits<float>::max() / 2`

## 10. 文本测量的线程模型分析

### 10.1 标准 Fabric 路径（非 DirectBinding）的线程模型

标准路径中，文本测量发生在 **两个阶段、两个线程**：

#### 阶段 A：Yoga 布局阶段 — **JS 线程**

```
JS 线程:
  React reconciliation
  → ShadowTree::commit()
    → ShadowTree::tryCommit()
      → newRootShadowNode->layoutIfNeeded()    // ShadowTree.cpp:316
        → Yoga calculateLayout()
          → ParagraphShadowNode::measureContent()  // Yoga 回调
            → TextLayoutManager::measure()
              → TextMeasurer::measure()         // 创建 StyledString + Typography + 测量
                → createTextStorage()           // 调用 OH_Drawing_* 和 OH_ArkUI_StyledString_* API
                → setTextStorage()              // 加锁写入缓存（m_mutex）
```

**关键点**：
- `ShadowTree::commit()` 在 JS 线程调用（由 React reconciliation 触发）
- Yoga 的 `calculateLayout` 是同步的，在调用者线程运行
- `TextMeasurer::measure()` 因此也在 **JS 线程** 执行
- `OH_Drawing_*` API（Typography 排版引擎）是**线程安全**的无状态 API
- `OH_ArkUI_StyledString_Create/Destroy` 实际也可在非主线程调用（NDK 文档无线程限制）
- `TextMeasurer` 内部用 `std::mutex m_mutex` 保护缓存的读写

#### 阶段 B：Mounting 渲染阶段 — **MAIN 线程**

```
JS 线程:
  schedulerShouldRenderTransactions()
    → performTransaction()
      → performOnMainThread() → TaskThread::MAIN

MAIN 线程:
  MountingManagerCAPI::doMount(mutations)
    → updateComponentWithShadowView()
      → componentInstance->setLayout()      // 先设置 layoutMetrics
      → componentInstance->setState()       // 再设置 state
        → TextComponentInstance::onStateChanged()
          → textMeasurer->getTextStorage()  // 从缓存中查找（加锁读）
          → 如果缓存命中：直接用缓存的 TextStorage
          → 如果缓存未命中：textMeasurer->createTextStorage()  // 重新测量
          → m_textNode.setTextContentWithStyledString()  // ArkUI 节点操作
```

**关键点**：
- `onStateChanged` 在 **MAIN 线程** 运行（MountingManager 标注 `@Thread: MAIN`）
- 此时 `m_layoutMetrics` 已经由 Yoga 计算完毕且通过 `setLayout()` 设置
- `getTextStorage()` 通常能从缓存命中（因为 Yoga 阶段已经 measure 过相同参数）
- `setTextContentWithStyledString()` 操作 ArkUI 节点，**必须在 MAIN 线程**

### 10.2 DirectBinding 路径的线程模型

DirectBinding 中文字显示涉及**两个阶段**（对应第 4.3 节的两个根因）：

```
JS 线程:
  UIManagerBinding::createNode()        // JSI 回调
    → directNodeManager->pushCreate()   // 仅入队，不创建
  UIManagerBinding::appendChild()
    → directNodeManager->pushAppendChild()
  UIManagerBinding::completeRoot():
    → rebuildParagraphStates()          // ★ 修复原因 A：重建 Paragraph State
      → buildAttributedString()         //   遍历 children 构建完整 AttributedString
      → pushUpdateState(tag, 完整state)  //   入队 UPDATE_STATE
    → directNodeManager->scheduleFlush()
      → taskExecutor->runTask(TaskThread::MAIN, ...)

MAIN 线程（UITicker 异步预创建）:
  createNodeLightweight(op)
    → componentInstance->setState(op.state)     // op.state 中 attributedString 为空！
      → TextComponentInstance::onStateChanged()
        → fragments.empty() → return (no-op)    // ★ 原因 A：空 fragments

MAIN 线程（flushOperations）:
  handleOperation(UPDATE_STATE)                  // ← completeRoot 推送的完整 State
    → componentInstance->setState(完整state)
      → TextComponentInstance::onStateChanged()
        → fragments 非空 ✓
        → contentSize.width <= 0                // ★ 原因 B：无 setLayout
        → isDirectBinding → fallback {10000,10000}  // ★ 修复原因 B
        → createTextStorage + setTextContentWithStyledString

  （后续 ArkUI 布局阶段）
  CustomFlexLayout::FlexMeasure()       ← ArkUI 布局回调，MAIN 线程
    → measureNode(childHandle, constraint)
      → ArkUI 用 styled string 内容测量 TextNode
      → 返回文本固有尺寸
```

**关键差异**：
- DirectBinding 中 `onStateChanged` 也在 **MAIN 线程**（`flushOperations` 确保 MAIN）
- 但存在**两个核心差异**：
  1. **State 内容**：`createNodeLightweight` 时 state 为空（原因 A），需要 `completeRoot` 重建后通过 `UPDATE_STATE` 提供完整 fragments
  2. **调用时序**：标准路径先 `setLayout` 再 `setState`；DirectBinding 只有 `setState` 无 `setLayout`（原因 B）
- `createTextStorage()` 中的 `OH_Drawing_*` API 在 MAIN 线程调用是安全的

### 10.3 预测量方案的线程选择分析

对于第 8 节提出的"预测量 + 缓存复用"方案，有两种线程选择：

#### 方案 A：在 MAIN 线程执行预测量（推荐）

```
MAIN 线程:
  onStateChanged() 中执行预测量
    → createTextStorage({10000, 10000})  // 大宽度
    → setTextContentWithStyledString()   // 设置到 ArkUI 节点
    → 缓存固有尺寸
```

**优点**：
- 与当前架构一致，`onStateChanged` 本身就在 MAIN 线程
- `setTextContentWithStyledString()` 必须在 MAIN 线程，无需跨线程同步
- ArkUI 的 `measureNode()` 在后续 FlexMeasure（也在 MAIN 线程）中自然可用
- 实现简单，不引入线程同步复杂度

**缺点**：
- 预测量会占用 MAIN 线程时间（但 Typography 排版通常 < 1ms）

#### 方案 B：在 JS 线程执行预测量

```
JS 线程:
  pushCreate() 入队时同步调用 TextMeasurer::measure()
    → createTextStorage({10000, 10000})
    → 将结果附加到 DirectNodeOp 中

MAIN 线程:
  createNodeLightweight()
    → 从 op 中取出预测量结果
    → setTextContentWithStyledString()  // 仍需在 MAIN 线程
```

**优点**：
- 利用 JS 线程的空闲时间（pushCreate 后到 scheduleFlush 之间）
- MAIN 线程不增加额外测量开销

**缺点**：
- 需要跨线程传递 StyledString / TextStorage 对象
- `OH_ArkUI_StyledString` 虽然可在非主线程创建，但设置到节点时仍需 MAIN 线程
- 架构复杂度增加，需要修改 `DirectNodeOp` 数据结构
- 如果 JS 线程正在密集 reconciliation，可能反而增加延迟

#### 方案 C：利用 UITicker 异步预创建窗口（原始设计假设）

> **注意**：以下是最初的设计设想，假设 `createNodeLightweight` 时 state 已包含完整文本。
> 第 12 节的分析揭示实际上初始 state 为空，预测量实际发生在 `flushOperations`
> 处理 `UPDATE_STATE` 时（见第 11.1 节纠正后的时序图）。效果等价于方案 A（MAIN 线程执行预测量）。

```
JS 线程:
  pushCreate() → 入队

MAIN 线程（UITicker 异步预创建）:
  createNodeLightweight()
    → setState() → onStateChanged()
      → 预测量 + 设置 styled string  // 在 MAIN 线程的空闲帧时间

MAIN 线程（scheduleFlush）:
  flushOperations()
    → 子节点关系建立
    → ArkUI 布局触发 FlexMeasure
    → measureNode() 已有 styled string 内容
```

**这是原始设计设想的最自然路径**（实际实现中预测量发生在 flushOperations 阶段），因为：
- UITicker 异步预创建已经在 MAIN 线程的空闲帧执行 `createNodeLightweight`
- `onStateChanged` 中的预测量天然被包含在预创建流程中
- 不需要修改任何线程模型或数据结构

### 10.4 结论

| 维度 | 标准 Fabric 路径 | DirectBinding 路径 | 预测量方案 |
|------|-----------------|-------------------|------------|
| Yoga 测量 | JS 线程 | 无 Yoga | 无 |
| StyledString 创建 | JS 线程 + MAIN 线程 | MAIN 线程 | MAIN 线程 |
| ArkUI 节点操作 | MAIN 线程 | MAIN 线程 | MAIN 线程 |
| TextMeasurer 缓存 | mutex 保护（跨线程） | 不需要（单线程） | 不需要（单线程） |
| FlexMeasure 测量 | 无（Yoga 已完成） | MAIN 线程 | MAIN 线程 |

**推荐**：在 MAIN 线程的 `onStateChanged` 中直接执行预测量（方案 A / C），理由：
1. **架构简洁**：不引入跨线程同步，所有操作在 MAIN 线程闭环
2. **与标准路径一致**：标准路径中 `onStateChanged` 也是在 MAIN 线程执行 createTextStorage
3. **性能可接受**：单次 Typography 排版 < 1ms，且在 UITicker 空闲帧窗口内执行
4. **`OH_Drawing_*` API 线程安全**：即使将来需要迁移到 JS 线程，也不存在阻碍
. **TextMeasurer 已有锁保护**：`setTextStorage / getTextStorage` 用 `std::mutex` 保护，即使跨线程也安全

## 11. 方案 C 细化实现

### 11.1 整体时序图

```
JS 线程 (UIManagerBinding)                MAIN 线程
─────────────────────────               ──────────────────────────
pushCreate(tag=16, Paragraph,            │
  props, state=空, eventEmitter)         │
  ← state.attributedString 为空！       │
  → 入队 DirectNodeOp                    │
                                         │
  [JS 继续 reconciliation...]            │← UITicker VSync 回调
                                         │
                                         onUITick()
                                         │  popFrontCreateBatch()
                                         │  createNodeLightweight(op):
                                         │    ① factory->create(tag=16, Paragraph)
                                         │       → new TextComponentInstance
                                         │    ② registry->insert()
                                         │    ③ setProps(op.props)
                                         │       → onPropsChanged(): 设置 padding/align 等
                                         │    ④ setState(op.state)    // state 为空！
                                         │       → onStateChanged():
                                         │         fragments.empty() → return (no-op)
                                         │         ★ 原因 A：空 attributedString
                                         │    ⑤ setEventEmitter()
                                         │    ⑥ 加入 m_pendingLayoutOps
                                         │
pushAppendChild(parent=18, child=16)     │
  → 入队 APPEND_CHILD                    │
                                         │
completeRoot(surfaceId, rootChildren):   │
  rebuildParagraphStates(Paragraph[16]): │
    → buildAttributedString()            │
    → 构建完整 ParagraphState            │
    → pushUpdateState(tag=16, 完整state) │
      → 入队 UPDATE_STATE                 │
                                         │
scheduleFlush(surfaceId)                 │
  → runTask(MAIN) →──────────────────────┤
                                         │
                                         flushOperations():
                                         │  ⑦ applyLayoutToNode() 对预创建节点
                                         │  ⑧ handleOperation(APPEND_CHILD):
                                         │     parent(18)->insertChild(child(16))
                                         │     → ArkUI 节点树建立
                                         │  ⑨ handleOperation(UPDATE_STATE):   ★
                                         │     componentInstance->setState(完整state)
                                         │     → onStateChanged():
                                         │       a. fragments 非空 ✓
                                         │       b. contentSize.width <= 0 (原因 B)
                                         │       c. isDirectBinding → fallback {10000,10000}
                                         │       d. createTextStorage({10000, 10000})
                                         │       e. setTextContentWithStyledString()
                                         │       f. 缓存 intrinsicWidth/Height
                                         │
                                         │← ArkUI 布局系统回调
                                         │
                                         CustomFlexLayout::FlexMeasure():
                                         │  ⑩ measureNode(tag=16 handle, constraint)
                                         │     → TextNode 已有 styled string 内容
                                         │     → ArkUI 返回正确的文本尺寸 ✓
                                         │  ⑪ 后续 flex 分配、布局...
```

### 11.2 需要修改的文件清单

| 文件 | 修改内容 | 改动量 |
|------|---------|--------|
| `TextComponentInstance.h` | 新增预测量缓存字段和查询方法 | ~10 行 |
| `TextComponentInstance.cpp` | 修改 `onStateChanged`：添加 DirectBinding fallback 逻辑 | ~30 行 |
| _(Phase 3 可选)_ `CustomFlexLayout.cpp` | FlexMeasure 中查询缓存，跳过 measureNode | ~20 行 |

### 11.3 TextComponentInstance.h 改动

```cpp
// TextComponentInstance.h
class TextComponentInstance
    : public CppComponentInstance<facebook::react::ParagraphShadowNode> {
 private:
  // ... 现有字段 ...
  TextNode m_textNode{};
  FragmentTouchTargetByTag m_fragmentTouchTargetByTag{};
  bool m_touchTargetChildrenNeedUpdate = false;
  TextMeasurer::TextStorage::Shared m_textStorage = nullptr;
  std::string m_textContent = "";

  // ★ 预测量缓存（DirectBinding 模式专用）
  float m_cachedIntrinsicWidth = -1.0f;   // max-content 宽度（dp，未乘 scale）
  float m_cachedIntrinsicHeight = -1.0f;  // max-content 高度（dp，未乘 scale）
  bool m_hasPreMeasureCache = false;       // 是否持有有效缓存

 public:
  // ... 现有 public ...

  // ★ 供 FlexMeasure 查询（Phase 3 使用）
  bool hasPreMeasureCache() const { return m_hasPreMeasureCache; }
  float getCachedIntrinsicWidth() const { return m_cachedIntrinsicWidth; }
  float getCachedIntrinsicHeight() const { return m_cachedIntrinsicHeight; }
};
```

### 11.4 TextComponentInstance::onStateChanged 改动

这是核心修改。改动策略：**在原 `contentSize.width <= 0` 的 early return 处，改为 fallback 大宽度继续执行**。

```cpp
void TextComponentInstance::onStateChanged(
    SharedConcreteState const& textState) {
  CppComponentInstance::onStateChanged(textState);
  m_touchTargetChildrenNeedUpdate = true;
  auto const& stateData = textState->getData();
  auto const& fragments = stateData.attributedString.getFragments();
  if (fragments.empty()) {
    this->disposeTextStorage();
    return;
  }
  auto const& paragraphLayoutManager = stateData.layoutManager.lock();
  auto textMeasurer = static_cast<TextMeasurer*>(
      paragraphLayoutManager->getNativeTextLayoutManager());
  RNOH_ASSERT(textMeasurer);

  this->disposeTextStorage();

  auto contentSize = m_layoutMetrics.getContentFrame().size;
  float scaleFactor = m_layoutMetrics.pointScaleFactor;
  bool isPreMeasureFallback = false;

  // ★ 关键改动：DirectBinding 模式下 layoutMetrics 尚未初始化
  // 不再 early return，而是使用大宽度执行完整的 styled string 创建流程
  if (std::isnan(contentSize.width) || contentSize.width <= 0) {
    if (this->isDirectBinding()) {
      // DirectBinding fallback：使用大宽度获取 max-content 尺寸
      contentSize = {10000.0f, 10000.0f};
      isPreMeasureFallback = true;
    } else {
      // 标准路径：保持原行为（此分支理论上不应触发，
      //   因为标准路径 setLayout 在 setState 之前）
      return;
    }
  }
  if (std::isnan(scaleFactor) || scaleFactor <= 0) {
    scaleFactor = 1.0f;  // ArkUITypography 内部使用 TextMeasurer::m_scale
  }

  // ★ 尝试从 TextMeasurer 缓存中获取（标准路径通常命中）
  m_textStorage = textMeasurer->getTextStorage(
      {stateData.attributedString,
       stateData.paragraphAttributes,
       {scaleFactor},
       static_cast<int>(
           ceil(contentSize.width * scaleFactor))});

  // 缓存未命中时创建新的 TextStorage
  if (m_textStorage == nullptr) {
    m_textStorage = textMeasurer->createTextStorage(
        stateData.attributedString,
        stateData.paragraphAttributes,
        {scaleFactor},
        {contentSize, contentSize});
  }

  RNOH_ASSERT(m_textStorage);

  // ★ 设置 styled string 到 ArkUI TextNode
  // 即使是预测量 fallback，styled string 内容也是完整的
  // ArkUI 在后续 FlexMeasure 的 measureNode() 中会基于实际约束返回正确尺寸
  m_textNode.setTextContentWithStyledString(m_textStorage->styledString.get());

  std::stringstream ss;
  for (auto const& fragment : fragments) {
    ss << fragment.string;
  }
  m_textContent = ss.str();
  m_textNode.setTextContent(m_textContent);

  this->setTextAttributes(fragments[0].textAttributes);

  // ★ 缓存固有尺寸（仅 DirectBinding fallback 路径）
  if (isPreMeasureFallback) {
    auto measurement = m_textStorage->arkUITypography.getMeasurement();
    m_cachedIntrinsicWidth = measurement.size.width;    // dp
    m_cachedIntrinsicHeight = measurement.size.height;   // dp
    m_hasPreMeasureCache = true;
    LOG(INFO) << "[TextPreMeasure] tag=" << getTag()
              << " intrinsic=" << m_cachedIntrinsicWidth
              << "x" << m_cachedIntrinsicHeight << "dp";
  } else {
    m_hasPreMeasureCache = false;
  }
}
```

### 11.5 改动前后对比

#### 原代码（当前行为）
```cpp
auto contentSize = m_layoutMetrics.getContentFrame().size;
if (std::isnan(contentSize.width) || contentSize.width <= 0) {
    return;  // ← DirectBinding 模式下在此 return，文字丢失！
}
m_textStorage = textMeasurer->getTextStorage(...);
// ... setTextContentWithStyledString ...
```

#### 新代码（方案 C）
```cpp
auto contentSize = m_layoutMetrics.getContentFrame().size;
float scaleFactor = m_layoutMetrics.pointScaleFactor;
bool isPreMeasureFallback = false;

if (std::isnan(contentSize.width) || contentSize.width <= 0) {
    if (this->isDirectBinding()) {
        contentSize = {10000.0f, 10000.0f};  // ← fallback 大宽度
        isPreMeasureFallback = true;
    } else {
        return;  // 标准路径保持不变
    }
}
// ... 后续代码不变，createTextStorage + setTextContentWithStyledString ...
// ... 额外填充缓存 ...
```

### 11.6 为什么 styled string 内容在约束变化后不需要重建

ArkUI 的 `measureNode()` 行为分析：

1. `setTextContentWithStyledString()` 将 styled string **绑定**到 TextNode
2. styled string 包含完整的文本内容 + 字体样式 + 段落属性
3. 当 ArkUI 的 `measureNode(handle, constraint)` 被调用时：
   - ArkUI 读取 TextNode 上已绑定的 styled string
   - 使用 **调用方传入的 constraint** 重新执行排版计算
   - 返回在该 constraint 下的实际尺寸
4. 换言之：styled string 是「内容描述」，constraint 是「布局请求」，两者是正交的

所以预测量阶段设置的 styled string 在 FlexMeasure 阶段被 measureNode 调用时，
**会自动基于新的约束进行重新排版**，得到正确的尺寸。无需重建 styled string。

这也是为什么 **只修改 `onStateChanged` 就能解决问题**：
- 原来 width<=0 时 return → TextNode 没有 styled string → measureNode 返回 0×0
- 现在 width<=0 时 fallback → TextNode 有 styled string → measureNode 返回正确尺寸

### 11.7 边界场景处理

#### 场景 1：state 更新（文字内容变化）

```
JS: pushUpdateState(tag=16, newState)  →  handleOperation(UPDATE_STATE)
  → updateState(op):
    componentInstance->setState(newState)
      → onStateChanged(newState)
        → 此时可能已有 layoutMetrics（如果之前 FlexMeasure 已运行）
        → contentSize.width > 0 → 走标准路径，不走 fallback
        → 或 contentSize.width == 0（节点刚创建尚未布局）→ 走 fallback
```

处理：`isDirectBinding()` + `contentSize <= 0` 双重判断确保只在需要时走 fallback。
后续 state 更新如果 layoutMetrics 已有值，自然走标准路径。

#### 场景 2：文字节点无父容器约束（绝对定位 + 无尺寸）

```
<View style={{position:'absolute'}}>
  <Text>文字</Text>    ← 无约束，宽度由 intrinsicSize 决定
</View>
```

FlexMeasure 中绝对定位子节点使用 container maxWidth/maxHeight 作为约束调用 measureNode。
TextNode 已有 styled string，measureNode 返回正确尺寸。**无需特殊处理**。

#### 场景 3：长文本需要换行

```
<View style={{width: 200}}>
  <Text>这是一段非常非常长的文字，需要在 200dp 宽度内换行显示</Text>
</View>
```

预测量得到 intrinsicWidth = 500dp（单行宽度）。
FlexMeasure 给出 maxWidth = 200dp × scale 的约束。
`measureNode(constraint{maxWidth=200*scale})` → ArkUI 内部对 styled string 重新排版，
返回多行高度。**正确处理**。

（Phase 3 中缓存判断 `200 < 500` → 不命中缓存 → 正常调用 measureNode，也正确。）

#### 场景 4：多次 onStateChanged（动画或快速更新）

每次 `onStateChanged` 都会 `disposeTextStorage()` 清理旧内容，重新创建。
缓存也会重新填充。**幂等、安全**。

### 11.8 分阶段实施计划

#### Phase 1（P0 正确性修复，立即实施）

**只修改 `onStateChanged` 中的 fallback 逻辑**，核心改动约 15 行：

修改文件：
- `TextComponentInstance.cpp`：添加 `isDirectBinding()` fallback 分支

不修改 `.h` 文件（不需要缓存字段，Phase 1 不用）。

验证标准：
- 橙色按钮"点击"文字正常显示 ✓
- FlexMeasure 日志中 Paragraph 测量值 > 0 ✓
- 标准 Fabric 路径不受影响 ✓

#### Phase 2（P1 缓存准备）

**在 Phase 1 基础上添加缓存字段**：

修改文件：
- `TextComponentInstance.h`：新增 `m_cachedIntrinsicWidth/Height`、`m_hasPreMeasureCache`
- `TextComponentInstance.cpp`：在 fallback 路径中填充缓存

验证标准：
- 日志确认 `[TextPreMeasure]` 输出正确的固有尺寸 ✓
- 不影响最终渲染结果 ✓

#### Phase 3（P2 性能优化，可选）

**在 FlexMeasure 中利用缓存跳过 measureNode**：

修改文件：
- `CustomFlexLayout.cpp`：FirstPass 中查询 TextComponentInstance 缓存
- 需要 nodeHandle → ComponentInstance 的桥接（参考第 8.6 节方案）

验证标准：
- 短文本场景 measureNode 调用次数减少 ✓
- 长文本场景仍能正确换行 ✓
- 对比 Phase 2 的渲染帧时间有可测量改善 ✓

### 11.9 与 UITicker 异步预创建的协同

根据第 11.1 节纠正后的时序图，文本测量工作实际发生在 `flushOperations` 阶段（处理 UPDATE_STATE），
而非 UITicker 的 `createNodeLightweight` 阶段（因为初始 state 为空，见第 12 节分析）：

```
 UITicker 帧预算管理
 ┌─────────────────────────────────────────────────┐
 │  帧预算: 4ms (TARGET_FRAME_TIME_NS)             │
 │                                                 │
 │  onUITick():                                    │
 │    while (帧时间 < 4ms && 队列非空):            │
 │      createNodeLightweight(op):                 │
 │        create + setProps     ~150μs             │
 │        setState(空state)    ~10μs (文本节点)  │ ← fragments.empty() → return
 │        setState              ~100μs (非文本)    │
 │        setEventEmitter       ~50μs              │
 │      ─────────────────────────────               │
 │      单节点: ~210μs (文本) / ~300μs (非文本)  │
 │    → 4ms 内可预创建 13-19 个节点                │
 │                                                 │
 │  flushOperations():                              │
 │    handleOperation(UPDATE_STATE):                │
 │      onStateChanged(完整state)                  │
 │        createTextStorage   ~300μs               │ ← 文本测量在此处
 │        setStyledString     ~50μs                │
 │        缓存固有尺寸         ~10μs                │
 │      ─────────────────────────────               │
 │      单文本 UPDATE_STATE: ~360μs               │
 └─────────────────────────────────────────────────┘
```

与原先假设的「预测量在 createNodeLightweight」相比，实际架构有一个优势：
- **UITicker 预创建更快**：文本节点的 createNodeLightweight 无需执行 Typography 排版
- **文本测量集中在 flushOperations**：UPDATE_STATE 的文本工作与 APPEND_CHILD 在同一批处理，
  紧接着 ArkUI 布局系统回调 FlexMeasure，减少了状态等待间隙
- **帧预算更可控**：禁帧对象仅影响 UITicker 的创建阶段，不影响 flushOperations

### 11.10 风险评估

| 风险 | 概率 | 影响 | 缓解措施 |
|------|------|------|----------|
| `createTextStorage` 在 MAIN 线程阻塞 | 低 | 中 | Typography 排版 < 1ms；UITicker 4ms 帧预算控制 |
| TextMeasurer 缓存 key 不匹配（大宽度 vs 实际宽度） | 中 | 低 | 预测量和最终测量使用不同 ceiledWidth，各自缓存互不干扰 |
| 非 DirectBinding 路径行为变化 | 极低 | 高 | `isDirectBinding()` 守卫确保标准路径不受影响 |
| styled string 绑定后 measureNode 行为异常 | 极低 | 高 | 这是 ArkUI 的标准用法，已在标准路径验证 |
| 预测量结果（大宽度）残留影响最终渲染 | 无 | — | styled string 是内容描述，排版由 constraint 决定 |

---

## 12. createNode 时文本信息完整性分析

> 本节提供第 4.3 节「原因 A：State.attributedString 为空」的源码级证明。

### 12.1 结论先行

**「在 JSI `createNode` 时，Paragraph 节点已包含 text 全部信息」—— 这个假设是不准确的。**

在 `createNode(Paragraph)` 时：
- ✅ Paragraph 的 **Props**（textAttributes: fontSize, fontWeight, color 等）已完整
- ❌ Paragraph 的 **State.attributedString** 为空（默认构造，无 fragments）
- ❌ Paragraph 的 **children** 列表为空（RawText 尚未 appendChild）

文字内容 "点击" 此时存在于另一个独立的 RawTextShadowNode 的 Props 中，
但 Paragraph 还不知道这个子节点的存在。

### 12.2 源码级证明

#### 12.2.1 React Fabric 初始渲染的 JSI 调用序列

对于 `<Text>点击</Text>` 这样的 JSX，React reconciler 生成以下 JSI 调用序列
（子节点先于父节点创建）：

```
调用顺序          JSI 函数                         说明
─────────────────────────────────────────────────────────────────
  ①   createNode(tag=17, "RawText", {text:"点击"})  创建 RawText
  ②   createNode(tag=16, "Paragraph", {fontSize:16,...})  创建 Paragraph
  ③   appendChild(Paragraph[16], RawText[17])        建立父子关系
  ④   ... 更多 createNode/appendChild ...
  ⑤   completeRoot(surfaceId, rootChildren)           渲染完成信号
```

#### 12.2.2 createNode 内部：Paragraph 的初始 State

```cpp
// UIManager.cpp:68-111 — UIManager::createNode()
auto& componentDescriptor = componentDescriptorRegistry_->at(name);
const auto props = componentDescriptor.cloneProps(propsParserContext, nullptr, std::move(rawProps));
const auto state = componentDescriptor.createInitialState(props, family);  // ★ 关键

auto shadowNode = componentDescriptor.createShadowNode(
    ShadowNodeFragment{
        .props = props,
        .children = ShadowNodeFragment::childrenPlaceholder(),  // ★ 无子节点
        .state = state,
    },
    family);
```

`createInitialState` 最终调用 `ConcreteShadowNode::initialStateData()`：

```cpp
// ConcreteShadowNode.h:90-95
static ConcreteStateData initialStateData(
    const Props::Shared& /*props*/,
    const ShadowNodeFamily::Shared& /*family*/,
    const ComponentDescriptor& /*componentDescriptor*/) {
  return {};  // ★ 默认构造！
}
```

ParagraphShadowNode **没有覆盖** `initialStateData`（在 text/ 目录中搜索无结果），
因此使用默认构造的 `ParagraphState{}`：

```cpp
// ParagraphState.h:35-55
class ParagraphState final {
 public:
  AttributedString attributedString;        // ← 默认构造 = 空（无 fragments）
  ParagraphAttributes paragraphAttributes;  // ← 默认构造
  std::weak_ptr<const TextLayoutManager> layoutManager;  // ← 空 weak_ptr
};
```

**结论：`createNode(Paragraph)` 产生的 State 中，`attributedString.getFragments()` 为空。**

#### 12.2.3 DirectBinding pushCreate 捕获的数据

```cpp
// UIManagerBinding.cpp — createNode handler
directNodeManager->pushCreate(
    shadowNode->getTag(),
    shadowNode->getSurfaceId(),
    std::string(shadowNode->getComponentName()),
    shadowNode->getComponentHandle(),
    shadowNode->getProps(),    // ✅ textAttributes 完整
    shadowNode->getState(),    // ❌ attributedString 为空
    shadowNode->getEventEmitter());
```

`pushCreate` 捕获的 state 是 `createInitialState()` 的结果，attributedString 为空。
这意味着后续 `createNodeLightweight → setState → onStateChanged` 收到的是空 fragments。

#### 12.2.4 buildAttributedString 的依赖条件

`BaseTextShadowNode::buildAttributedString` 通过遍历 **Paragraph 的 children** 来组装文字：

```cpp
// BaseTextShadowNode.cpp:27-55
void BaseTextShadowNode::buildAttributedString(
    const TextAttributes& baseTextAttributes,
    const ShadowNode& parentNode,        // ← 需要是 Paragraph
    AttributedString& outAttributedString,
    Attachments& outAttachments) {
  for (const auto& childNode : parentNode.getChildren()) {  // ★ 遍历 children
    auto rawTextShadowNode = dynamic_cast<const RawTextShadowNode*>(childNode.get());
    if (rawTextShadowNode != nullptr) {
      const auto& rawText = rawTextShadowNode->getConcreteProps().text;
      // ... 组装 fragment ...
    }
    // ... TextShadowNode、attachment 等 ...
  }
}
```

**在 createNode 时 Paragraph.getChildren() 为空 → buildAttributedString 产出为空。**

### 12.3 信息完整时间线

```
时间线              Paragraph.children    Paragraph.state.    可 buildAttributedString？
                                          attributedString
───────────────────────────────────────────────────────────────────────────────
① createNode(RawText)     —                   —              —
② createNode(Paragraph)   []（空）            {}（空）        ❌ children 为空
③ appendChild(Para, Raw)  [RawText]           {}（不变）      ✅ children 有内容
④ completeRoot            [RawText]           {}（不变）      ✅ children 有内容
```

**关键节点**：
- `createNode(Paragraph)` 时 ❌ —— children 为空，无法构建 AttributedString
- `appendChild(Paragraph, RawText)` 后 ✅ —— children 已包含 RawText，可以构建
- `completeRoot` 时 ✅ —— 与 appendChild 后相同，但保证所有子节点都已添加

### 12.4 补充：为什么 State 不随 appendChild 自动更新？

State 在 `createNode` 时通过 `createInitialState` 创建后，成为 ShadowNode 的**不可变属性**。
`appendChild` 只修改 Paragraph 的 `children_` 列表，不会触发 State 重建。

在标准 Fabric 路径中，State 的更新发生在 Yoga 布局阶段：

```
ShadowTree::commit()
  → calculateLayout()
    → ParagraphShadowNode::measureContent()  → getContent() → buildAttributedString()
  → ParagraphShadowNode::layout()
    → updateStateIfNeeded(content)  ← 此时才将 AttributedString 写入 State
  → performTransaction() → MAIN 线程 mount
    → componentInstance->setState(updatedState)  ← onStateChanged 收到完整 fragments
```

**DirectBinding 绕过了整个 Yoga 布局 + commit 管线**，所以 State 永远停留在初始的空状态。
这就是我们需要手动重建 Paragraph State 的根本原因。

---

## 13. 在 appendChild 时提前执行文字测量的可行性分析

### 13.1 核心思路

既然 `appendChild(Paragraph, RawText)` 之后 Paragraph 的 children 已经完整，
**不需要等到 `completeRoot` 才重建 Paragraph State**，可以在 `appendChild` 回调中
检测到 Paragraph 并立即构建 AttributedString + 推送 UPDATE_STATE。

### 13.2 技术可行性

在 `appendChild` handler 中（`UIManagerBinding.cpp:620-674`）：

```cpp
// 当前代码
uiManager->appendChild(parentNode, childNode);
// ← 此行之后，parentNode->getChildren() 已包含 childNode
// ← 如果 parentNode 是 Paragraph，此时可以调用 buildAttributedString()
```

关键前提已满足：
1. ✅ `uiManager->appendChild()` 已修改了 shadow tree 的 children 列表
2. ✅ `buildAttributedString()` 只需要 children 列表和 textAttributes
3. ✅ `directNodeManager->pushUpdateState()` 可以将更新入队
4. ✅ RawText 的 Props（包含文字内容）在 `createNode(RawText)` 时已经完整

### 13.3 实现方案对比

#### 方案 A：在 appendChild 中立即重建（最早时机）

```cpp
// UIManagerBinding.cpp — appendChild handler 中
uiManager->appendChild(parentNode, childNode);

if (directNodeManager && directNodeManager->isEnabled()) {
  // 检测是否为 Paragraph 的子节点变更
  auto paragraphNode = std::dynamic_pointer_cast<const ParagraphShadowNode>(parentNode);
  if (paragraphNode && !paragraphNode->getChildren().empty()) {
    // 立即构建 AttributedString
    auto textAttributes = TextAttributes::defaultTextAttributes();
    textAttributes.fontSizeMultiplier = 1.0f;
    auto paragraphProps = std::dynamic_pointer_cast<const ParagraphProps>(paragraphNode->getProps());
    if (paragraphProps) {
      textAttributes.apply(paragraphProps->textAttributes);
    }
    auto attributedString = AttributedString{};
    auto attachments = BaseTextShadowNode::Attachments{};
    BaseTextShadowNode::buildAttributedString(
        textAttributes, *paragraphNode, attributedString, attachments);
    attributedString.setBaseTextAttributes(textAttributes);

    if (!attributedString.getFragments().empty()) {
      // 构建新 State 并推送 UPDATE_STATE
      // ... (同 completeRoot 中的逻辑)
      directNodeManager->pushUpdateState(parentNode->getTag(), newState);
    }
  }
}
```

#### 方案 B：在 completeRoot 中批量重建（当前实现）

即第 11 节中的实现，在 `completeRoot` 遍历整个 shadow tree。

### 13.4 方案 A vs 方案 B 对比

| 维度 | 方案 A（appendChild 时） | 方案 B（completeRoot 时） |
|------|:---:|:---:|
| **时机** | 每次 appendChild 后立即 | completeRoot 时一次性 |
| **正确性** | ⚠️ 多子节点时多次重建 | ✅ 所有子节点已就位 |
| **重复工作** | 多子节点 Paragraph 会重复构建 | 每个 Paragraph 只构建一次 |
| **队列顺序** | UPDATE_STATE 紧跟 APPEND_CHILD | UPDATE_STATE 在所有 APPEND 之后 |
| **代码复杂度** | 需要在 appendChild 中检测 Paragraph | 在 completeRoot 中统一处理 |
| **与 UITicker 预创建的协同** | 相同（UPDATE_STATE 在 m_operations 中） | 相同 |

### 13.5 多子节点场景的重复构建问题

考虑嵌套富文本：`<Text>Hello <Text style={{fontWeight:'bold'}}>World</Text></Text>`

JSI 调用序列：
```
① createNode(RawText, {text:"Hello "})  → tag=19
② createNode(RawText, {text:"World"})   → tag=21
③ createNode(Text, {fontWeight:bold})    → tag=20 (内层 TextShadowNode)
④ appendChild(Text[20], RawText[21])     → Text[20].children = [RawText[21]]
⑤ createNode(Paragraph, {...})           → tag=16
⑥ appendChild(Paragraph[16], RawText[19])→ Paragraph.children = [RawText[19]]
   ↑ 方案A 在此触发第 1 次重建：fragments = ["Hello "]
⑦ appendChild(Paragraph[16], Text[20])   → Paragraph.children = [RawText[19], Text[20]]
   ↑ 方案A 在此触发第 2 次重建：fragments = ["Hello ", "World"]
⑧ completeRoot(...)                      → 方案B 在此触发 1 次重建
```

**方案 A 在步骤 ⑥ 构建了不完整的 AttributedString**（只有 "Hello "），
推送了一次 `UPDATE_STATE(fragments=["Hello "])`。
然后在步骤 ⑦ 构建了完整的 AttributedString（"Hello World"），
又推送一次 `UPDATE_STATE(fragments=["Hello ", "World"])`。

虽然最终结果正确（第 2 次覆盖第 1 次），但产生了：
- 1 次无效的 `buildAttributedString` 计算
- 1 次无效的 `UPDATE_STATE` 操作
- 如果 UITicker 在第 1 次和第 2 次之间处理了 CREATE，会先看到不完整文字再更新

### 13.6 更优方案：appendChild 标记 + completeRoot 批量处理

结合两者优点的方案：

```
appenChild 阶段（JS 线程）：
  检测到 Paragraph 的子节点变更 → 标记 Paragraph tag 需要重建 State
  不立即执行 buildAttributedString（避免重复计算）

completeRoot 阶段（JS 线程）：
  只遍历被标记的 Paragraph → buildAttributedString → pushUpdateState
  （当前实现遍历整棵树，加了标记后可以精准定位）
```

```cpp
// appendChild handler:
if (directNodeManager && directNodeManager->isEnabled()) {
  auto paragraphNode = std::dynamic_pointer_cast<const ParagraphShadowNode>(parentNode);
  if (paragraphNode) {
    directNodeManager->markParagraphDirty(parentNode->getTag());
  }
}

// completeRoot handler:
for (auto tag : directNodeManager->getDirtyParagraphs()) {
  // 只重建被标记的 Paragraph
  rebuildParagraphState(tag);
}
directNodeManager->clearDirtyParagraphs();
```

**优点**：
- 避免多子节点场景的重复构建
- 精准定位需要重建的 Paragraph（不遍历整棵树）
- completeRoot 保证所有子节点已就位

### 13.7 当前方案（方案 B）的合理性

虽然方案 A（或优化后的标记方案）在理论上更优，但当前的**方案 B 已经足够好**：

1. **时序差异极小**：`appendChild` 和 `completeRoot` 都在同一次 JS → C++ 批量调用中完成，
   时间间隔通常在微秒级。`pushUpdateState` 入队的时间差几乎不影响 MAIN 线程的处理。

2. **UPDATE_STATE 的处理时机相同**：无论在 appendChild 还是 completeRoot 推送，
   UPDATE_STATE 都进入 `m_operations` 队列，在 `flushOperations()` 时才被处理。
   即使提前入队，也要等 flushOperations。

3. **树遍历开销可控**：典型页面的组件树规模在 100-500 个节点，
   其中 Paragraph 节点通常占 10-20%。遍历 + `dynamic_pointer_cast` 的开销 < 0.1ms。

4. **代码简洁性**：completeRoot 中统一处理，逻辑集中，易于维护。

### 13.8 真正有价值的提前时机：JS 线程预测量

如果要追求极致性能，真正有意义的优化不是「提前推 UPDATE_STATE」，
而是**在 JS 线程就完成文字测量**，将测量结果随 CREATE/UPDATE_STATE 一起传递到 MAIN 线程。

```
JS 线程 (appendChild 或 completeRoot 后)：
  buildAttributedString() → 获得完整 AttributedString
  TextMeasurer::measure()  → 获得文字固有尺寸  ★ 在 JS 线程预测量
  pushUpdateState(tag, stateWithMeasurement)

MAIN 线程 (flushOperations)：
  createNodeLightweight() → setState(stateWithMeasurement)
  → onStateChanged() → 直接用预测量结果，跳过 createTextStorage
  → FlexMeasure → 直接用缓存尺寸，跳过 measureNode
```

这样 MAIN 线程完全不需要执行文字排版，但需要：
- `OH_Drawing_*` Typography API 支持在 JS 线程调用（目前是线程安全的）
- `OH_ArkUI_StyledString_Create` 在非主线程创建（需要验证）
- 跨线程传递 StyledString 对象到 MAIN 线程设置到 TextNode
- 修改 `DirectNodeOp` 数据结构以携带预测量结果

这是一个更深层的架构优化，可以在当前方案验证通过后作为后续优化方向。

### 13.9 总结

| 问题 | 结论 |
|------|------|
| createNode 时文本信息完整吗？ | **否**。Props 完整，但 State 为空、children 为空 |
| 最早可构建 AttributedString 的时机？ | **appendChild(Paragraph, lastChild) 之后** |
| 需要等 completeRoot 吗？ | **不需要**，但 completeRoot 保证所有子节点已就位，更安全 |
| 提前到 appendChild 的收益？ | **极小**，因为 UPDATE_STATE 都在 flushOperations 时处理 |
| 真正有价值的提前时机？ | **JS 线程预测量**，避免 MAIN 线程文字排版开销 |

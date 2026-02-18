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

### 4.3 因果链

```
DirectBinding 模式                    
  → 创建 Paragraph(tag=16)          
  → setState(state)                  
  → onStateChanged() 被调用          
  → m_layoutMetrics 为默认值（size=0）
  → contentSize.width <= 0           
  → return（早期返回）                
  → TextNode 没有设置任何文字内容    
  → ArkUI ARKUI_NODE_TEXT 节点为空   
  → FlexMeasure::measureNode() → 0×0 
  → 文字不渲染                       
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

## 7. 通用方案：用大宽度 fallback 走完整 styled string 流程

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

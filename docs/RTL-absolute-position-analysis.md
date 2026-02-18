# RTL 绝对定位布局问题分析

## 问题描述

在 RTL（Right-To-Left）模式下，绝对定位元素的 `left` 属性显示位置不正确。

**测试代码：**
```javascript
import React from 'react';
import { View, Text, I18nManager } from 'react-native';

export default function RTLTestPage() {
  return (
    <View style={{ backgroundColor: '#fff', flex: 1, paddingTop: 24 }}>
      <View
        style={{
          backgroundColor: 'red',
          position: 'absolute',
          width: 50,
          height: 50,
          top: 100,
          left: 50,
        }}
      />
      <Text style={{ color: 'green' }}>{`RTL: ${I18nManager.isRTL}`}</Text>
    </View>
  );
}
```

---

## HarmonyOS ArkUI 官方文档参考

### 1. 位置设置属性（来源：华为开发者文档）

#### direction 属性
```
direction(value: Direction)
```
- **作用**：设置容器元素内主轴方向上的布局
- **默认值**：`Direction.Auto`
- **注意**：在 Column 组件上不生效
- **RTL 影响**：设置为 `Direction.Rtl` 时，子元素排列方向从右到左

#### position 属性
```
position(value: Position)
```
- **作用**：绝对定位，**设置子元素左上角相对于父容器左上角偏移位置**
- **关键点**：使用物理坐标系统（左上角为原点）
- **特性**：设置该属性不参与父容器布局，即不占位，仅在绘制时进行位置调整

> **重要发现**：ArkTS 的 `position` 属性明确说明是 "相对于父容器**左上角**"，这是物理坐标，理论上不应受 RTL 影响。

### 2. Stack 层叠布局（来源：博客园文章）

Stack 容器组件的特点：
- 按照子元素的先后顺序层叠，后面的元素覆盖在前面的元素上面
- 默认的对齐方式是垂直水平居中
- 通过 `alignContent` 参数实现位置的相对移动

**对齐方式与 RTL**：
| 对齐方式 | LTR 含义 | RTL 含义 |
|---------|---------|---------|
| `Alignment.Start` | 左侧居中 | **右侧居中** |
| `Alignment.End` | 右侧居中 | **左侧居中** |
| `Alignment.TopStart` | 顶部开端（左上） | **顶部开端（右上）** |
| `Alignment.TopEnd` | 顶部尾部（右上） | **顶部尾部（左上）** |

### 3. RTL 镜像测试指南（来源：dev.to 社区）

#### RTL 布局核心变化
- **文本方向**：从右向左阅读
- **元素排列**：按钮顺序颠倒（确认 → 取消 变为 取消 → 确认）
- **图标方向**：箭头图标镜像翻转

#### 镜像测试的关键问题
| 问题场景 | 实际影响 |
|---------|---------|
| 按钮点击区域错位 | 用户点击"取消"却触发"确认" |
| 布局逻辑未完全反转 | 只有视觉翻转但交互逻辑未变化 |
| 绝对定位元素位置错误 | 坐标被二次镜像 |

#### 正确的 RTL 支持方式
```xml
<DirectionalLayout
  ohos:is_rtl_support="true"
  ohos:layoutDirection="rtl">  <!-- 强制子组件 RTL -->
  
  <子组件 />
</DirectionalLayout>
```

**关键代码示例**：
```typescript
// 设置系统语言为阿拉伯语伪本地化区域
import { AppLocalizer } from '@ohos.app.ability.localization';
AppLocalizer.setLocale('ar-XA'); // XA 代表伪测试区域
AppLocalizer.setLayoutDirection(LayoutDirection.RIGHT_TO_LEFT); // 强制 RTL 布局
```

---

## 代码流程分析（原有流程，非 DirectBinding）

### 1. 布局计算流程

```
MountingManagerCAPI::handleMutation
  └── updateComponentWithShadowView
        └── componentInstance->setLayout(shadowView.layoutMetrics)
              └── CppComponentInstance::setLayout
                    └── onLayoutChanged(layoutMetrics)
                          ├── localRoot.setLayoutRect(origin, size, scaleFactor)
                          └── localRoot.setDirection(direction)  // RTL 时设置
```

### 2. 关键代码位置

**文件：** `packages/tester/harmony/react_native_openharmony/src/main/cpp/RNOH/CppComponentInstance.h`

```cpp
virtual void onLayoutChanged(
    facebook::react::LayoutMetrics const& layoutMetrics) {
  auto& localRoot = *maybeLocalRoot;
  
  // 设置布局位置和尺寸
  localRoot.setLayoutRect(
      layoutMetrics.frame.origin,
      layoutMetrics.frame.size,
      layoutMetrics.pointScaleFactor);
  
  // 设置方向（RTL 时会设置 NODE_DIRECTION: RTL）
  if (layoutMetrics.layoutDirection != m_layoutMetrics.layoutDirection) {
    ArkUI_Direction direction =
        convertLayoutDirection(layoutMetrics.layoutDirection);
    localRoot.setDirection(direction);
  }
}
```

**文件：** `packages/tester/harmony/react_native_openharmony/src/main/cpp/RNOH/arkui/ArkUINode.cpp`

```cpp
ArkUINode& ArkUINode::setLayoutRect(
    facebook::react::Point const& position,
    facebook::react::Size const& size,
    facebook::react::Float pointScaleFactor) {
  ArkUI_NumberValue value[] = {
      {.i32 = roundToInt(position.x * pointScaleFactor)},
      {.i32 = roundToInt(position.y * pointScaleFactor)},
      {.i32 = roundToInt(size.width * pointScaleFactor)},
      {.i32 = roundToInt(size.height * pointScaleFactor)}};
  m_nodeApi->setAttribute(m_nodeHandle, NODE_LAYOUT_RECT, &item);
  return *this;
}

ArkUINode& ArkUINode::setDirection(ArkUI_Direction direction) {
  ArkUI_NumberValue value = {.u32 = direction};
  ArkUI_AttributeItem item = {.value = &value, .size = 1};
  m_nodeApi->setAttribute(m_nodeHandle, NODE_DIRECTION, &item);
  return *this;
}
```

---

## 问题根因分析

### RN/Yoga 的 RTL 处理

1. **swapLeftAndRightInRTL 机制**：
   - 当 `swapLeftAndRightInRTL` 为 true（默认）时，RN 会将 `left` 转换为 `start`
   - 在 RTL 下，`start` 表示右边
   - 代码位置：`YogaLayoutableShadowNode::swapLeftAndRightInYogaStyleProps()`

2. **Yoga 布局计算**：
   - `left: 50` 在 RTL 下被解释为 `start: 50`（距离右边 50px）
   - Yoga 计算出正确的物理坐标：`frame.origin.x = parentWidth - childWidth - 50`
   - `YGNodeLayoutGetLeft` 返回的是相对于父容器**物理左边**的距离

### 关键代码参考

**文件：** `packages/tester/harmony/react_native_openharmony/src/main/cpp/third-party/rn/ReactCommon/yoga/yoga/YGNodeLayout.cpp`

```cpp
float YGNodeLayoutGetLeft(const YGNodeConstRef node) {
  // 返回物理左边的位置，不考虑 RTL
  return resolveRef(node)->getLayout().position(PhysicalEdge::Left);
}
```

**文件：** `packages/tester/harmony/react_native_openharmony/src/main/cpp/third-party/rn/ReactCommon/react/renderer/components/view/conversions.h`

```cpp
inline LayoutMetrics layoutMetricsFromYogaNode(yoga::Node& yogaNode) {
  auto layoutMetrics = LayoutMetrics{};
  layoutMetrics.frame = Rect{
      Point{
          floatFromYogaFloat(YGNodeLayoutGetLeft(&yogaNode)),  // 物理坐标
          floatFromYogaFloat(YGNodeLayoutGetTop(&yogaNode))},
      ...
  };
  return layoutMetrics;
}
```

### ArkUI CAPI 的问题（核心发现）

根据华为官方文档和社区资料分析：

1. **ArkTS position 属性**：使用物理坐标（相对于父容器左上角），不受 RTL 影响
2. **CAPI NODE_LAYOUT_RECT**：可能与 ArkTS position 行为不同
3. **NODE_DIRECTION 的影响**：
   - 当父节点设置 `NODE_DIRECTION: RTL` 时
   - Stack 容器的 `alignContent` 会自动镜像（Start ↔ End）
   - **NODE_LAYOUT_RECT 的坐标可能也会被重新解释**

**双重镜像问题**：
```
┌─────────────────────────────────────────────────────────┐
│ 1. RN/Yoga 计算：                                        │
│    left: 50 → start: 50 (RTL)                           │
│    → 物理坐标 x = parentWidth - childWidth - 50 = 200   │
│                                                          │
│ 2. RNOH 传递给 ArkUI：                                   │
│    setLayoutRect(x=200, ...)                            │
│    setDirection(RTL)                                     │
│                                                          │
│ 3. ArkUI 处理（假设）：                                   │
│    NODE_DIRECTION: RTL 导致坐标被镜像                    │
│    x=200 被解释为距离右边 200px                          │
│    → 实际位置 = parentWidth - childWidth - 200 = 50     │
│                                                          │
│ 4. 结果：位置完全错误（双重镜像）                         │
└─────────────────────────────────────────────────────────┘
```

---

## ArkUI 组件分析

对 `packages/tester/harmony/react_native_openharmony/src/main/cpp/RNOH/arkui/` 目录下的全部组件进行分析，确认哪些组件需要实施 RTL 调整。

### 组件概览

| 组件文件 | ArkUI 节点类型 | 容器/叶子 | RTL 影响程度 |
|---------|---------------|----------|-------------|
| StackNode | `ARKUI_NODE_STACK` | 容器 | **高** |
| CustomNode | `ARKUI_NODE_CUSTOM` | 容器 | **高** |
| ColumnNode | `ARKUI_NODE_COLUMN` | 容器 | 低 |
| ScrollNode | `ARKUI_NODE_SCROLL` | 容器 | **中** |
| RefreshNode | `ARKUI_NODE_REFRESH` | 容器 | 低 |
| TextNode | `ARKUI_NODE_TEXT` | 叶子 | **中**（方向相关） |
| TextInputNode | `ARKUI_NODE_TEXT_INPUT` | 叶子 | **中**（方向相关） |
| TextAreaNode | `ARKUI_NODE_TEXT_AREA` | 叶子 | **中**（方向相关） |
| ImageNode | `ARKUI_NODE_IMAGE` | 叶子 | 低 |
| SpanNode | `ARKUI_NODE_SPAN` | 叶子 | 低（跟随父节点） |
| ToggleNode | `ARKUI_NODE_TOGGLE` | 叶子 | 低 |
| LoadingProgressNode | `ARKUI_NODE_LOADING_PROGRESS` | 叶子 | 无 |

### 详细分析

#### 1. StackNode（高影响）

**文件**: `StackNode.cpp / StackNode.h`

**关键方法**:
```cpp
StackNode& StackNode::setAlign(int32_t align) {
  ArkUI_NumberValue value[] = {{.i32 = align}};
  ArkUI_AttributeItem item = {.value = value, .size = 1};
  m_nodeApi->setAttribute(m_nodeHandle, NODE_STACK_ALIGN_CONTENT, &item);
  return *this;
}
```

**RTL 问题**:
- 作为最常用的容器组件，用于承载绝对定位的子元素
- 根据华为官方文档，Stack 的 `alignContent` 在 RTL 下会自动镜像（Start ↔ End）
- **子元素使用 `NODE_LAYOUT_RECT` 设置的坐标可能被双重镜像**

**修复建议**:
- **方案 1**: 绝对定位子元素不应继承 `NODE_DIRECTION: RTL`
- **方案 3**: 绝对定位子元素使用 `NODE_POSITION` 代替 `NODE_LAYOUT_RECT`

---

#### 2. CustomNode（高影响）

**文件**: `CustomNode.cpp / CustomNode.h`

**特点**:
- 使用 `ARKUI_NODE_CUSTOM`，行为类似 Stack
- 重写了 `setLayoutRect` 方法：
```cpp
CustomNode& CustomNode::setLayoutRect(
    facebook::react::Point const& position,
    facebook::react::Size const& size,
    facebook::react::Float pointScaleFactor) {
  auto width = static_cast<int32_t>(size.width * pointScaleFactor + 0.5);
  auto height = static_cast<int32_t>(size.height * pointScaleFactor + 0.5);
  updateMeasuredSize(width, height);
  ArkUINode::setLayoutRect(position, size, pointScaleFactor);  // 调用基类方法
  return *this;
}
```

**RTL 问题**:
- 同 StackNode，是容器组件
- 同样有 `setAlign` 方法设置 `NODE_STACK_ALIGN_CONTENT`

**修复建议**:
- 与 StackNode 采用相同的修复策略

---

#### 3. ScrollNode（中影响）

**文件**: `ScrollNode.cpp / ScrollNode.h`

**关键方法**:
```cpp
ScrollNode& ScrollNode::setHorizontal(bool horizontal) {
  auto scrollDirection = horizontal
      ? ArkUI_ScrollDirection::ARKUI_SCROLL_DIRECTION_HORIZONTAL
      : ArkUI_ScrollDirection::ARKUI_SCROLL_DIRECTION_VERTICAL;
  // ...
}

ScrollNode& ScrollNode::setCenterContent(bool centerContent) {
  ArkUI_Alignment alignmentMode = centerContent
      ? ArkUI_Alignment::ARKUI_ALIGNMENT_CENTER
      : ArkUI_Alignment::ARKUI_ALIGNMENT_TOP_START;
  // ...
}
```

**RTL 问题**:
- 水平滚动在 RTL 下起始位置应从右边开始
- `centerContent` 的对齐方式在 RTL 下可能需要调整

**修复建议**:
- 水平 ScrollView 的初始滚动位置可能需要在 RTL 下调整
- 与绝对定位问题关系较小

---

#### 4. TextNode / TextInputNode / TextAreaNode（方向相关）

**文件**: `TextNode.cpp`, `TextInputNode.cpp`, `TextAreaNode.cpp`

**关键方法（TextNode）**:
```cpp
TextNode& TextNode::setWritingDirection(int32_t direction) {
  ArkUI_NumberValue value[] = {{.i32 = direction}};
  ArkUI_AttributeItem item = {
      .value = value, .size = sizeof(value) / sizeof(ArkUI_NumberValue)};
  m_nodeApi->setAttribute(m_nodeHandle, NODE_DIRECTION, &item);
  return *this;
}
```

**RTL 问题**:
- 文本组件需要正确设置 `NODE_DIRECTION` 以显示 RTL 语言
- 文本对齐（`NODE_TEXT_ALIGN`）在 RTL 下需要正确处理

**修复建议**:
- **不应修改** - 文本组件需要保留 `NODE_DIRECTION` 设置
- 文本组件的 RTL 是正确行为，不属于本次问题范围

---

#### 5. 其他组件（低影响）

| 组件 | 分析 |
|------|------|
| **ColumnNode** | 垂直布局，RTL 主要影响水平方向，影响较小 |
| **RefreshNode** | 主要是垂直方向的下拉刷新，不受 RTL 影响 |
| **ImageNode** | 图片显示不受文字方向影响 |
| **SpanNode** | 文本片段，跟随父 TextNode 的方向 |
| **ToggleNode** | 开关组件，ArkUI 内部应正确处理 RTL |
| **LoadingProgressNode** | 加载进度指示器，通常是对称的 |

---

### 方案 1 的组件影响分析

如果实施 **方案 1**（对绝对定位元素不设置 `NODE_DIRECTION`）：

**需要修改的核心位置**:
- `CppComponentInstance.h` 中的 `onLayoutChanged` 方法

**如何判断绝对定位**:

虽然 `LayoutMetrics` 中没有 `positionType` 字段，但可以通过 `ViewProps::yogaStyle` 获取：

```cpp
// ViewProps 继承自 YogaStylableProps，包含 yogaStyle 成员
// 文件: react/renderer/components/view/YogaStylableProps.h
class YogaStylableProps : public Props {
  yoga::Style yogaStyle{};  // 包含 positionType()
};
```

**完整的修复代码**:

```cpp
// CppComponentInstance.h - onLayoutChanged 方法
virtual void onLayoutChanged(
    facebook::react::LayoutMetrics const& layoutMetrics) {
  auto maybeLocalRoot = maybeGetLocalRoot();
  if (!maybeLocalRoot) {
    return;
  }
  auto& localRoot = *maybeLocalRoot;
  
  // 设置布局位置和尺寸
  localRoot.setLayoutRect(
      layoutMetrics.frame.origin,
      layoutMetrics.frame.size,
      layoutMetrics.pointScaleFactor);
  
  // Transform 处理...
  auto transform = m_props->resolveTransform(layoutMetrics);
  if (transform != m_transform) {
    m_transform = transform;
    localRoot.setTransform(m_transform, layoutMetrics.pointScaleFactor);
  }
  
  // Shadow 处理...
  if (layoutMetrics.pointScaleFactor != m_layoutMetrics.pointScaleFactor) {
    auto props =
        std::static_pointer_cast<const facebook::react::ViewProps>(m_props);
    localRoot.setShadow(
        props->shadowColor,
        props->shadowOffset,
        props->shadowOpacity,
        props->shadowRadius,
        layoutMetrics.pointScaleFactor);
  }
  
  // RTL 方向处理 - 绝对定位元素跳过
  if (layoutMetrics.layoutDirection != m_layoutMetrics.layoutDirection) {
    // 获取 positionType 判断是否是绝对定位
    auto viewProps =
        std::static_pointer_cast<const facebook::react::ViewProps>(m_props);
    bool isAbsolutePosition = 
        (viewProps->yogaStyle.positionType() == 
         facebook::yoga::PositionType::Absolute);
    
    // 绝对定位元素不设置 NODE_DIRECTION，避免双重镜像
    if (!isAbsolutePosition) {
      ArkUI_Direction direction =
          convertLayoutDirection(layoutMetrics.layoutDirection);
      localRoot.setDirection(direction);
    }
  }
  
  markBoundingBoxAsDirty();
}
```

**需要添加的头文件**:

```cpp
#include <yoga/enums/PositionType.h>  // 或者通过 yoga/style/Style.h 间接引入
```

**项目中已有的参考实现**:

在 `DirectNodeLayoutHelper.cpp` 和 `DirectNodeManager.cpp` 中已有类似用法：

```cpp
// DirectNodeLayoutHelper.cpp 第 55 行
auto positionType = yogaStyle.positionType();
if (positionType == facebook::yoga::PositionType::Absolute) {
  // 绝对定位处理...
}

// DirectNodeManager.cpp 第 552 行
bool isAbsolutePosition = 
    (yogaStyle.positionType() == facebook::yoga::PositionType::Absolute);
```

---

### 方案 3 的组件影响分析

如果实施 **方案 3**（使用 `NODE_POSITION` 代替 `NODE_LAYOUT_RECT`）：

**需要修改的文件**:
- `CppComponentInstance.h` 中的 `onLayoutChanged` 方法

**完整的修复代码**:

```cpp
// CppComponentInstance.h - onLayoutChanged 方法
virtual void onLayoutChanged(
    facebook::react::LayoutMetrics const& layoutMetrics) {
  auto maybeLocalRoot = maybeGetLocalRoot();
  if (!maybeLocalRoot) {
    return;
  }
  auto& localRoot = *maybeLocalRoot;
  
  // 判断是否是绝对定位
  auto viewProps =
      std::static_pointer_cast<const facebook::react::ViewProps>(m_props);
  bool isAbsolutePosition = 
      (viewProps->yogaStyle.positionType() == 
       facebook::yoga::PositionType::Absolute);
  
  if (isAbsolutePosition) {
    // 绝对定位：使用 NODE_POSITION + NODE_WIDTH/HEIGHT
    // 这些属性使用物理坐标，不受 RTL 镜像影响
    localRoot.setPosition(layoutMetrics.frame.origin);  // NODE_POSITION (vp)
    localRoot.setSize(layoutMetrics.frame.size);        // NODE_WIDTH + NODE_HEIGHT (vp)
  } else {
    // 非绝对定位：使用 NODE_LAYOUT_RECT
    localRoot.setLayoutRect(
        layoutMetrics.frame.origin,
        layoutMetrics.frame.size,
        layoutMetrics.pointScaleFactor);
  }
  
  // Transform 处理...
  auto transform = m_props->resolveTransform(layoutMetrics);
  if (transform != m_transform) {
    m_transform = transform;
    localRoot.setTransform(m_transform, layoutMetrics.pointScaleFactor);
  }
  
  // Shadow 处理...
  if (layoutMetrics.pointScaleFactor != m_layoutMetrics.pointScaleFactor) {
    localRoot.setShadow(
        viewProps->shadowColor,
        viewProps->shadowOffset,
        viewProps->shadowOpacity,
        viewProps->shadowRadius,
        layoutMetrics.pointScaleFactor);
  }
  
  // RTL 方向设置（文本等子元素仍需要）
  if (layoutMetrics.layoutDirection != m_layoutMetrics.layoutDirection) {
    ArkUI_Direction direction =
        convertLayoutDirection(layoutMetrics.layoutDirection);
    localRoot.setDirection(direction);
  }
  
  markBoundingBoxAsDirty();
}
```

**ArkUINode 中已有的方法**:
```cpp
// setPosition - 使用 NODE_POSITION (vp 单位)
ArkUINode& ArkUINode::setPosition(facebook::react::Point const& position) {
  ArkUI_NumberValue value[] = {
      static_cast<float>(position.x), static_cast<float>(position.y)};
  ArkUI_AttributeItem item = {value, sizeof(value) / sizeof(ArkUI_NumberValue)};
  m_nodeApi->setAttribute(m_nodeHandle, NODE_POSITION, &item);
  return *this;
}

// setSize - 使用 NODE_WIDTH + NODE_HEIGHT (vp 单位)
ArkUINode& ArkUINode::setSize(facebook::react::Size const& size) {
  // ...
  m_nodeApi->setAttribute(m_nodeHandle, NODE_WIDTH, &widthItem);
  m_nodeApi->setAttribute(m_nodeHandle, NODE_HEIGHT, &heightItem);
  return *this;
}
```

**注意事项**:
- `setPosition` / `setSize` 使用 **vp 单位**（无 pointScaleFactor 转换）
- `setLayoutRect` 使用 **物理像素**（有 pointScaleFactor 转换）
- 需要确保单位一致性：
  - `layoutMetrics.frame.origin` 已经是 vp 单位 ✓
  - `layoutMetrics.frame.size` 已经是 vp 单位 ✓

---

### 推荐修复路径

基于组件分析，推荐以下修复路径：

#### 判断绝对定位的方法（已解决）

通过 `ViewProps::yogaStyle.positionType()` 获取：

```cpp
auto viewProps = std::static_pointer_cast<const facebook::react::ViewProps>(m_props);
bool isAbsolutePosition = 
    (viewProps->yogaStyle.positionType() == facebook::yoga::PositionType::Absolute);
```

#### 方案对比

| 方案 | 核心思路 | 优点 | 缺点 | 推荐度 |
|------|---------|------|------|--------|
| **方案 1** | 绝对定位元素跳过 `setDirection(RTL)` | 修改量小，风险低 | 绝对定位元素内的文本方向可能需要额外处理 | ⭐⭐⭐ |
| **方案 3** | 绝对定位元素用 `NODE_POSITION` 代替 `NODE_LAYOUT_RECT` | 保留 `NODE_DIRECTION`，不影响子元素 | 修改量较大，需处理单位转换 | ⭐⭐ |

#### 建议实施步骤

1. **先验证问题根因**:
   - 创建测试用例，验证 `NODE_LAYOUT_RECT` 在 `NODE_DIRECTION: RTL` 下的实际行为
   - 对比 `NODE_POSITION` 的行为

2. **实施方案 1**（如果验证确认是双重镜像问题）:
   - 修改 `CppComponentInstance.h` 中的 `onLayoutChanged` 方法
   - 绝对定位元素跳过 `setDirection(RTL)`
   - 影响范围小，风险低

3. **备选方案 3**（如果方案 1 导致绝对定位元素内文本方向问题）:
   - 绝对定位元素使用 `NODE_POSITION` + `NODE_WIDTH/HEIGHT`
   - 保留 `NODE_DIRECTION` 设置

4. **回归测试**:
   - 测试 RTL 模式下绝对定位元素位置
   - 测试绝对定位元素内的文本方向
   - 测试普通布局元素的 RTL 行为

---

## 可能的修复方案

### 方案 1：对绝对定位元素不设置 NODE_DIRECTION（推荐）

```cpp
virtual void onLayoutChanged(
    facebook::react::LayoutMetrics const& layoutMetrics) {
  auto& localRoot = *maybeLocalRoot;
  
  bool shouldSetDirection = true;
  if (layoutMetrics.layoutDirection != m_layoutMetrics.layoutDirection) {
    // 对于绝对定位元素，跳过设置 NODE_DIRECTION
    if (layoutMetrics.positionType == facebook::react::PositionType::Absolute) {
      shouldSetDirection = false;
    }
  }
  
  localRoot.setLayoutRect(
      layoutMetrics.frame.origin,
      layoutMetrics.frame.size,
      layoutMetrics.pointScaleFactor);
  
  if (shouldSetDirection && layoutMetrics.layoutDirection != m_layoutMetrics.layoutDirection) {
    ArkUI_Direction direction =
        convertLayoutDirection(layoutMetrics.layoutDirection);
    localRoot.setDirection(direction);
  }
}
```


**优点**：简单，不改变坐标计算逻辑
**缺点**：可能影响绝对定位元素内部的文字方向（但子 Text 组件会单独设置方向）

### 方案 2：在 RTL 模式下调整坐标

```cpp
facebook::react::Point adjustedPosition = layoutMetrics.frame.origin;
if (layoutMetrics.layoutDirection == facebook::react::LayoutDirection::RightToLeft) {
  auto parentPtr = getParent().lock();
  if (parentPtr) {
    float parentWidth = parentPtr->getLayoutMetrics().frame.size.width;
    float childWidth = layoutMetrics.frame.size.width;
    // 反向镜像：newX = parentWidth - childWidth - originalX
    adjustedPosition.x = parentWidth - childWidth - layoutMetrics.frame.origin.x;
  }
}
localRoot.setLayoutRect(adjustedPosition, size, scaleFactor);
```

**优点**：保持 `NODE_DIRECTION` 设置不变
**缺点**：需要访问父节点宽度，逻辑较复杂

### 方案 3：使用 NODE_POSITION 代替 NODE_LAYOUT_RECT

对于绝对定位元素，使用 `NODE_POSITION` 或 `NODE_OFFSET` 而不是 `NODE_LAYOUT_RECT`，因为根据官方文档，`position` 属性使用物理坐标，不受 RTL 影响。

```cpp
// 对于绝对定位元素
if (layoutMetrics.positionType == facebook::react::PositionType::Absolute) {
  localRoot.setPosition(layoutMetrics.frame.origin);  // NODE_POSITION
  localRoot.setSize(layoutMetrics.frame.size);        // NODE_WIDTH + NODE_HEIGHT
} else {
  localRoot.setLayoutRect(...);  // NODE_LAYOUT_RECT
}
```

---

## 相关文件

| 文件 | 作用 |
|------|------|
| `CppComponentInstance.h` | 组件实例基类，处理布局变化 |
| `ArkUINode.cpp` | ArkUI 节点封装，设置 NODE_LAYOUT_RECT |
| `MountingManagerCAPI.cpp` | 处理 mutation，调用 setLayout |
| `YogaLayoutableShadowNode.cpp` | Yoga 布局计算，RTL swap 逻辑 |
| `AbsoluteLayout.cpp` | 绝对定位元素的布局计算 |
| `YGNodeLayout.cpp` | Yoga 布局结果获取 |

---

## 需要验证的问题

1. **ArkUI CAPI 的 `NODE_LAYOUT_RECT` 在 `NODE_DIRECTION: RTL` 下的坐标系统是否改变？**
   - 需要通过测试验证
   - 对比设置和不设置 `NODE_DIRECTION` 的效果

2. **父节点的 `NODE_DIRECTION` 是否影响子节点的 `NODE_LAYOUT_RECT` 坐标？**
   - RootViewComponentInstance 使用 StackNode
   - Stack 组件在 RTL 下会自动镜像对齐方式

3. **`NODE_POSITION` vs `NODE_LAYOUT_RECT` 在 RTL 下的行为差异？**
   - 根据官方文档，`position` 使用物理坐标
   - 需要验证 CAPI 的 `NODE_POSITION` 是否有相同行为

---

## 参考资料

### 官方文档
- [HarmonyOS ArkTS 位置设置](https://developer.huawei.com/consumer/cn/doc/harmonyos-references/ts-universal-attributes-location)
- [HarmonyOS 国际化](https://developer.huawei.com/consumer/cn/doc/harmonyos-guides/arkts-internationalization)
- [OpenHarmony ArkUI CAPI](https://docs.openharmony.cn/)

### 社区文章
- [鸿蒙 ArkTS 位置设置详解](https://blog.csdn.net/lbcyllqj/article/details/143644803)
- [ArkUI 层叠布局 Stack](https://www.cnblogs.com/lxlx1798/articles/18110274)
- [RTL 镜像测试指南](https://dev.to/lyc233333/hongmeng-interface-mirror-test-make-rtl-layout-both-and-back-look-good-5acj)

### React Native
- [Yoga 布局引擎](https://yogalayout.dev/)
- LayoutMetrics 结构体：`react/renderer/core/LayoutMetrics.h`
- LayoutContext swapLeftAndRightInRTL：`react/renderer/core/LayoutContext.h`

### 华为工单
- [RTL 布局问题反馈](https://developer.huawei.com/consumer/cn/support/feedback/#/ticketDetail?id=251218173459039)


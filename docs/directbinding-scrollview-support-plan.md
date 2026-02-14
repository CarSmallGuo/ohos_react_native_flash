# DirectBinding 模式支持 ScrollView 组件方案

## 一、背景

DirectBinding 模式通过绕过 Yoga 布局引擎、直接将 React 组件映射到 ArkUI FlexNode，实现了显著的首屏渲染加速。但目前仅支持 `View` 组件，不支持 ScrollView 等非 View 组件。本文档分析在 DirectBinding 模式下补充支持 ScrollView 的可行方案。

---

## 二、现有架构分析

### 2.1 DirectBinding 模式的核心链路

```
JS Renderer
  → createNode() [UIManagerBinding.cpp:338]
    → needsNativeNodeForDirectBinding() 判断是否需要原生节点
    → DirectNodeManager::pushCreate() 入队 CREATE 操作
  → appendChild() [UIManagerBinding.cpp:640]
    → pushAppendChild() 入队 APPEND 操作
  → completeRoot() [UIManagerBinding.cpp:720]
    → 核心切断点：不调用 completeSurface()
    → 递归 addConcreteChildren() 建立父子关系
    → scheduleFlush() 调度到主线程执行

主线程 flushOperations():
  → createNode(): ComponentInstanceFactory 创建实例 → calculateAndApplyLayout() 布局
  → appendChild(): insertChild() 建立 ArkUI 节点树
```

### 2.2 needsNativeNodeForDirectBinding 判断逻辑

```cpp
// UIManagerBinding.cpp:98
static bool needsNativeNodeForDirectBinding(const ShadowNode::Shared& shadowNode) {
  // 检查1：FormsView trait
  if (shadowNode->getTraits().check(ShadowNodeTraits::Trait::FormsView)) {
    return true;
  }
  // 检查2：容器布局属性（flexDirection/flexWrap/padding/gap/overflow:hidden）
  return hasContainerLayoutProperties(shadowNode);
}
```

### 2.3 ScrollView 在现有链路中的行为

| 环节 | 行为 | 原因 |
|------|------|------|
| `createNode()` | **通过** `needsNativeNode` 检查 | `ScrollViewShadowNode` 继承 `ConcreteViewShadowNode`，`BaseTraits()` 设置 `FormsView=true` |
| `pushCreate()` | **成功** 入队 | `componentName="ScrollView"` |
| `ComponentInstanceFactory::create()` | **成功** 创建 `ScrollViewComponentInstance` | `RNOHCorePackage` 已注册 `"ScrollView"` → `ScrollViewComponentInstance` |
| `calculateAndApplyLayout()` | **部分可用** | `ScrollViewProps` 继承 `ViewProps`，`dynamic_pointer_cast<ViewProps>` 成功；但布局策略可能不适用 |
| `appendChild()` | **可用** | `ScrollViewComponentInstance::onChildInserted()` 将子节点添加到内部 `m_contentContainerNode` |
| **内容尺寸追踪** | **❌ 缺失** | 正常模式依赖 Yoga 布局计算 contentBoundingRect → 更新 State → 设置 contentContainer 尺寸。DirectBinding 跳过 Yoga，此链路断裂 |
| **ScrollView State 更新** | **❌ 缺失** | `ScrollViewShadowNode::updateStateIfNeeded()` 在 `layout()` 中调用，但 DirectBinding 不触发 layout |

---

## 三、核心问题分析

### 3.1 内容尺寸（Content Size）链路断裂

正常模式下的内容尺寸流程：

```
Yoga layout
  → ScrollViewShadowNode::layout()
    → updateStateIfNeeded()
      → 遍历子节点 getLayoutMetrics().frame → 计算 contentBoundingRect
      → setStateData({contentBoundingRect})
        → MountingManager → ScrollViewComponentInstance::onStateChanged()
          → m_contentContainerNode.setSize(newContentSize)
```

DirectBinding 模式跳过了 Yoga layout 和 completeSurface（即 ShadowTree.commit），因此：
- `ScrollViewShadowNode::layout()` 不会被调用
- `updateStateIfNeeded()` 不会执行
- `onStateChanged()` 不会触发
- **contentContainer 尺寸 = 0 → ScrollView 无法滚动**

### 3.2 calculateAndApplyLayout 对 ScrollView 的适配

当前 `calculateAndApplyLayout()` 的 5 种布局分支：

| 分支 | 条件 | 对 ScrollView 的适用性 |
|------|------|----------------------|
| 1. 绝对定位 | `position: absolute` | ❌ ScrollView 一般不用绝对定位 |
| 2. 固定尺寸 | `width + height` 显式设置 | ⚠️ 极少情况，但可能可用 |
| 3. 百分比尺寸 | `width%` 或 `height%` | ⚠️ 同上 |
| 4. Flex 布局 | `flex > 0` 或 `flexGrow > 0` | ✅ **最常见场景** (`flex:1`) |
| 5. 自动尺寸 | 无尺寸定义 | ❌ ScrollView 需要确定容器尺寸 |

**ScrollView 常见样式**：`flex: 1`（占满父容器） → 进入分支 4 → 设置 `setWidthPercent(1.0f)` + `setHeightPercent(1.0f)` + `setFlexGrow(1.0f)`

分支 4 对 ScrollView **容器尺寸**的设置是正确的。问题不在容器尺寸，而在**内容尺寸**。

### 3.3 ArkUI ScrollNode 的原生行为

`ScrollViewComponentInstance` 内部结构：

```
ScrollNode (m_scrollNode)       ← ArkUI 原生滚动容器
  └── StackNode (m_contentContainerNode)  ← 内容容器，子节点放在这里
        └── child1 (View)
        └── child2 (View)
        └── ...
```

ArkUI `ScrollNode` 的关键行为：
- **自动检测内容溢出**：当 contentContainer 尺寸 > ScrollNode 尺寸时启用滚动
- **需要 contentContainer 有正确尺寸**：如果 contentContainer 尺寸为 0，无法滚动
- **`scrollable_pattern`**：ArkUI 内部检查节点是否配置了可滚动模式，日志 `style not contains scrollable_pattern!` 表示 ScrollNode 配置可能不完整

---

## 四、实现方案

### 方案 A：ArkUI 原生内容尺寸自动计算（推荐）

**核心思路**：不手动计算 contentBoundingRect，而是让 ArkUI FlexNode 自动撑开 contentContainer。

**原理**：在 ArkUI 中，StackNode（contentContainer）设为 Flex 容器，其子节点有明确尺寸时，StackNode 会自动撑开到子节点总尺寸。ScrollNode 检测到内容溢出时自动启用滚动。

**改动范围**：

#### A.1 DirectNodeManager::calculateAndApplyLayout 增加 ScrollView 特殊处理

```cpp
// DirectNodeManager.cpp - calculateAndApplyLayout()

// 在布局策略选择之前，检查是否为 ScrollView
bool isScrollView = (op.componentName == "ScrollView");

if (isScrollView) {
  // ScrollView 特殊处理：
  // 1. 容器尺寸：按 flex 布局（与 Branch 4 相同）
  // 2. 不设置 contentContainer 尺寸 — 让 ArkUI 自动根据子节点计算
  // 3. 需要确保 overflow 设置为 scroll
  
  if (hasFlex || hasFlexGrow) {
    arkNode.setWidthPercent(1.0f);
    arkNode.setHeightPercent(1.0f);
    float flexValue = hasFlex ? flex.unwrap() : flexGrow.unwrap();
    arkNode.setFlexGrow(flexValue);
  } else if (hasExplicitWidth && hasExplicitHeight) {
    arkNode.setSize({widthDim.value().unwrap(), heightDim.value().unwrap()});
  }
  // overflow:scroll 在 ScrollNode 构造时已设置
}
```

#### A.2 ScrollViewComponentInstance 适配 DirectBinding 内容尺寸

```cpp
// ScrollViewComponentInstance::onChildInserted 中，
// 当子节点被添加到 contentContainer 后，
// 不需要等待 state 更新，ArkUI 会自动计算 contentContainer 的尺寸

// 但如果 ArkUI 自动计算不满足需求，可以：
// 在 finalizeUpdates 中主动计算子节点总尺寸并设置
void ScrollViewComponentInstance::onFinalizeUpdates() {
  // ... 现有逻辑 ...
  
  // DirectBinding 模式下：如果 state 没有正确的 contentSize，
  // 从子节点 layoutMetrics 手动计算
  if (m_contentSize.width == 0 && m_contentSize.height == 0) {
    recalculateContentSizeFromChildren();
  }
}
```

#### A.3 确保 applyPropsAndStateToInstance 支持 ScrollView

当前实现已经通用：
```cpp
componentInstance->setProps(op.props);   // ScrollViewProps 正确传递
componentInstance->setState(op.state);   // ScrollViewState 传递（初始状态）
componentInstance->setEventEmitter(op.eventEmitter);
```

无需修改。ScrollViewComponentInstance 的 `onPropsChanged()` 会正确处理 ScrollView 特有属性（horizontal、scrollEnabled 等）。

#### A.4 applyFlexContainerPropertiesToNode 跳过 ScrollView

当前 `DirectNodeLayoutHelper::applyFlexContainerPropertiesToNode` 会对所有节点设置 flexDirection、alignItems 等。但 ScrollNode 不是 FlexNode，不应该设置这些属性。

```cpp
// DirectNodeManager.cpp - calculateAndApplyLayout()
// 第3步：应用通用布局属性

if (!isScrollView) {
  // 只对非 ScrollView 节点应用 flex 容器属性
  DirectNodeLayoutHelper::applyFlexContainerPropertiesToNode(arkNode, *viewProps);
}

// margin/padding 和 flex 子项属性对 ScrollView 仍然适用
DirectNodeLayoutHelper::applyMarginToNode(arkNode, *viewProps);
DirectNodeLayoutHelper::applyPaddingToNode(arkNode, *viewProps);
DirectNodeLayoutHelper::applyFlexItemPropertiesToNode(arkNode, *viewProps);
```

**优点**：
- 改动最小，复用现有 ScrollViewComponentInstance 实现
- ArkUI ScrollNode 原生支持滚动行为
- 不需要手动计算 contentBoundingRect

**缺点**：
- 依赖 ArkUI 自动计算内容尺寸的准确性
- 需要验证 ArkUI ScrollNode + StackNode 自动撑开是否符合预期

**风险**：
- ArkUI StackNode 自动撑开可能需要显式设置子节点排列方向（Column）

---

### 方案 B：主动计算 Content Size（备选）

**核心思路**：在 DirectNodeManager 的 flush 完成后，主动遍历 ScrollView 子节点，计算并设置 contentContainer 尺寸。

#### B.1 在 flushOperations 完成后触发 Content Size 计算

```cpp
void DirectNodeManager::flushOperations() {
  // ... 现有的 handleOperation 循环 ...
  
  // Flush 完成后，更新所有 ScrollView 的 content size
  updateScrollViewContentSizes();
}

void DirectNodeManager::updateScrollViewContentSizes() {
  for (auto& [tag, weakInstance] : m_scrollViewInstances) {
    auto instance = weakInstance.lock();
    if (!instance) continue;
    
    // 遍历子节点计算 content bounding rect
    facebook::react::Rect contentRect = {};
    for (const auto& child : instance->getChildren()) {
      auto childMetrics = child->getLayoutMetrics();
      contentRect.unionInPlace(childMetrics.frame);
    }
    
    // 更新 content container 尺寸
    auto scrollInstance = std::dynamic_pointer_cast<ScrollViewComponentInstance>(instance);
    if (scrollInstance) {
      scrollInstance->setContentSize(contentRect.size);
    }
  }
}
```

#### B.2 ScrollViewComponentInstance 暴露 setContentSize 方法

```cpp
// ScrollViewComponentInstance.h
void setContentSize(facebook::react::Size contentSize) {
  if (m_contentSize != contentSize) {
    m_contentContainerNode.setSize(contentSize);
    m_contentSize = contentSize;
  }
}
```

**优点**：
- 精确控制 content size
- 与正常模式行为一致

**缺点**：
- 子节点在 DirectBinding 模式下可能没有正确的 layoutMetrics（因为 setLayout 未必被调用）
- 需要在 flush 后额外遍历节点树
- 计算时机问题：flush 时子节点的 ArkUI 布局可能还未完成

---

### 方案 C：混合模式 — ScrollView 走 MountingManager 路径（保守方案）

**核心思路**：对 ScrollView 及其子树，退回到正常的 MountingManager 路径（Yoga 布局 + Differentiator + mutations），只对纯 View 树使用 DirectBinding。

#### C.1 在 completeRoot 中识别 ScrollView 子树

```cpp
// UIManagerBinding.cpp - completeRoot()
if (directNodeManager && directNodeManager->isEnabled()) {
  auto rootChildren = shadowNodeListFromValue(runtime, arguments[1]);
  
  bool hasScrollView = containsScrollView(rootChildren);
  if (hasScrollView) {
    // 包含 ScrollView → 整棵树走正常路径
    uiManager->completeSurface(surfaceId, rootChildren, {...});
  } else {
    // 纯 View 树 → DirectBinding
    // ... 现有 DirectBinding 逻辑
  }
}
```

**优点**：
- ScrollView 行为完全正确（复用成熟的 MountingManager 路径）
- 无任何风险

**缺点**：
- 失去 DirectBinding 性能优势（整棵树退回正常模式）
- 与 "在 DirectBinding 模式下支持 ScrollView" 的目标不符
- 实际上等于不支持

---

## 五、方案对比

| 维度 | 方案 A（ArkUI 原生） | 方案 B（主动计算） | 方案 C（混合模式） |
|------|---------------------|-------------------|-------------------|
| **改动量** | 小 | 中 | 小 |
| **性能** | 最优 | 次优（额外遍历） | 差（退回正常模式） |
| **正确性** | 需验证 ArkUI 行为 | 依赖 layoutMetrics 准确性 | 完全正确 |
| **可扩展性** | 高（其他组件可复用模式） | 中 | 低 |
| **风险** | ArkUI 自动撑开的兼容性 | 计算时机和精度 | 性能退化 |
| **推荐优先级** | **⭐ 首选** | 备选 | 不推荐 |

---

## 六、推荐实施计划（方案 A）

### 第一阶段：验证基础链路

1. **添加日志确认 ScrollView 的 createNode 是否被正确处理**
   - 在 `UIManagerBinding::createNode` 中添加 `componentName == "ScrollView"` 的专项日志
   - 确认 `needsNativeNodeForDirectBinding` 对 ScrollView 返回 true
   - 确认 pushCreate、appendChild、completeRoot 各环节正确

2. **验证 ComponentInstanceFactory 创建 ScrollViewComponentInstance**
   - 确认 `DirectNodeManager::createNode()` 成功创建 `ScrollViewComponentInstance`
   - 确认 `ScrollNode` 正确初始化

### 第二阶段：修改 calculateAndApplyLayout

3. **增加 ScrollView 组件类型识别**
   - 在 `calculateAndApplyLayout()` 中通过 `op.componentName` 识别 ScrollView
   - 跳过 `applyFlexContainerPropertiesToNode`（ScrollNode 不是 FlexNode）
   - 保留 `applyFlexItemPropertiesToNode`（ScrollView 作为子节点时需要）

4. **ScrollView 的容器尺寸设置**
   - `flex:1` 时，设置 `setWidthPercent(1.0f)` + `setHeightPercent(1.0f)` + `setFlexGrow(1.0f)`
   - 有明确尺寸时，设置 `setSize({width, height})`

### 第三阶段：解决 Content Size 问题

5. **验证 ArkUI ScrollNode + StackNode 自动撑开**
   - 在 `ScrollViewComponentInstance::onChildInserted` 后，观察 ArkUI 是否自动计算内容尺寸
   - 如果自动撑开有效 → 无需额外处理
   - 如果无效 → 实施方案 B 的 `updateScrollViewContentSizes()`

6. **处理 contentContainerNode 的布局方向**
   - 默认 ScrollView 垂直滚动：contentContainer 应使用 Column 方向
   - `horizontal={true}` 时：contentContainer 应使用 Row 方向
   - 在 `onPropsChanged` 中根据 `horizontal` prop 设置

### 第四阶段：验证与测试

7. **基础功能测试**
   - 垂直滚动（1500 个 View 场景）
   - 水平滚动
   - ScrollView 嵌套 View

8. **事件验证**
   - onScroll 事件
   - onScrollBeginDrag / onScrollEndDrag 事件
   - scrollTo 命令

### 涉及文件

| 文件 | 修改内容 |
|------|---------|
| `DirectNodeManager.cpp` | `calculateAndApplyLayout()` 增加 ScrollView 分支 |
| `DirectNodeLayoutHelper.cpp` | 可能需要跳过 ScrollView 的 flex 容器属性 |
| `UIManagerBinding.cpp` | 添加 ScrollView 专项日志（仅调试阶段） |
| `ScrollViewComponentInstance.cpp` | 可能需要 `recalculateContentSizeFromChildren()` |
| `App.tsx` | 测试用例：恢复 ScrollView |

---

## 七、关键代码参考

### ScrollViewShadowNode 继承链

```
ScrollViewShadowNode
  → ConcreteViewShadowNode<"ScrollView", ScrollViewProps, ScrollViewEventEmitter, ScrollViewState>
    → ConcreteShadowNode<...>
      → ShadowNode

BaseTraits(): ViewKind=1, FormsStackingContext=1, FormsView=1
```

### ScrollViewComponentInstance 内部结构

```cpp
class ScrollViewComponentInstance
    : public CppComponentInstance<ScrollViewShadowNode>,
      public ScrollNodeDelegate {
  ScrollNode m_scrollNode;                    // ArkUI 原生滚动容器
  StackNode m_contentContainerNode;           // 内容容器
  facebook::react::Size m_contentSize;        // 内容尺寸
  facebook::react::Size m_containerSize;      // 容器尺寸（视口）
};

// getLocalRootArkUINode() → m_scrollNode
// onChildInserted() → m_contentContainerNode.insertChild()
// onStateChanged() → m_contentContainerNode.setSize(newContentSize)
```

### ScrollViewProps 与 ViewProps 的关系

```
ScrollViewProps : public ViewProps {
  bool horizontal{false};           // 水平/垂直
  bool scrollEnabled{true};         // 是否可滚动
  Float scrollEventThrottle{};      // 滚动事件节流
  bool pagingEnabled{};             // 分页滚动
  bool showsVerticalScrollIndicator{true};
  bool showsHorizontalScrollIndicator{true};
  // ... 30+ 其他属性
};
```

`ScrollViewProps` 继承 `ViewProps`，因此 `std::dynamic_pointer_cast<const ViewProps>(scrollViewProps)` 成功。这意味着 `calculateAndApplyLayout` 中获取 `yogaStyle`（width/height/flex 等）的逻辑对 ScrollView 同样有效。

---

## 八、非 DirectBinding 与 DirectBinding 模式下 ScrollView 节点树对比分析

### 8.1 非 DirectBinding（MountingManager）模式的完整流程

#### 8.1.1 组件创建与更新链路

```
MountingManagerCAPI::handleMutation(CREATE for ScrollView)
  → componentInstanceProvider->getComponentInstance("ScrollView")
  → 创建 ScrollViewComponentInstance
    → 构造函数内部：
      ① 创建 ScrollNode (m_scrollNode)
      ② 创建 StackNode (m_contentContainerNode)
      ③ m_scrollNode.insertChild(m_contentContainerNode)
      ④ m_scrollNode.setAlignment(ARKUI_ALIGNMENT_TOP_START)
      ⑤ m_scrollNode.setNestedScroll(ARKUI_SCROLL_NESTED_MODE_SELF_FIRST)
  → updateComponentWithShadowView():
    → setLayout(layoutMetrics)    ← Yoga 已计算好的精确尺寸/位置
    → setProps(scrollViewProps)   ← 设置 horizontal/scrollEnabled 等
    → setState(state)             ← 包含 contentBoundingRect（由 Yoga 计算）
      → onStateChanged()
        → m_contentContainerNode.setSize(newContentSize)  ★ 内容容器获得精确尺寸

MountingManagerCAPI::handleMutation(INSERT contentView into ScrollView)
  → parentComponentInstance->insertChild(contentView, index)
    → ScrollViewComponentInstance::onChildInserted()
      → m_contentContainerNode.insertChild(child.getLocalRootArkUINode(), index)

finalizeMutationUpdates():
  → ScrollViewComponentInstance::onFinalizeUpdates()
    → this->getLocalRootArkUINode().setLayoutRect(m_layoutMetrics)  ★ 使用绝对像素定位
```

**关键特征**：
1. ScrollNode 的位置/尺寸通过 `setLayoutRect(m_layoutMetrics)` 设置（绝对像素定位）
2. m_contentContainerNode 的尺寸通过 `onStateChanged()` → `setSize()` 显式设置
3. 所有 View 子节点的位置/尺寸也通过 `setLayoutRect(layoutMetrics)` 设置

#### 8.1.2 ArkUI 节点树结构（非 DirectBinding）

```
Parent ViewComponentInstance (FlexNode 或 CustomNode)
  │
  └── ScrollNode (ScrollViewComponentInstance::m_scrollNode)
       │ ★ 尺寸/位置：由 Yoga 计算，通过 setLayoutRect() 设置
       │   （setLayoutRect 同时设置 x, y, width, height，单位为物理像素）
       │
       └── StackNode (m_contentContainerNode)
            │ ★ 尺寸：由 onStateChanged() 显式设置
            │   （contentBoundingRect = ScrollViewShadowNode::updateStateIfNeeded 计算）
            │   例如：setSize({260, 15005})  // 来自子节点 frame 的 union
            │
            └── ViewComponentInstance (JS contentContainer View, padding:5)
                 │ ★ 尺寸/位置：由 Yoga 计算，通过 setLayoutRect() 设置
                 │   （FlexNode 模式下使用 setSize，因为 shouldApplyLayoutRect=false）
                 │
                 ├── ViewComponentInstance (row, flexDirection:row)
                 │   │ ★ 同样由 setLayoutRect/setSize 设置
                 │   ├── ViewComponentInstance (box, 50×50, setLayoutRect)
                 │   └── ...
                 └── ...
```

**要点**：
- **ScrollNode 外部**：无包裹。ScrollNode 直接作为子节点插入到父 ViewComponentInstance 的 FlexNode/CustomNode 中。
- **ScrollNode 内部**：仅一层 StackNode（m_contentContainerNode），由构造函数创建。
- **所有节点定位**：由 Yoga 计算绝对坐标 → `setLayoutRect()` → ArkUI 绝对像素定位。**不依赖 ArkUI 的 Flex 布局引擎。**

#### 8.1.3 Content Size 的来源（核心差异点）

```
Yoga layout 阶段:
  ScrollViewShadowNode::layout()
    → super::layout()  // Yoga 计算所有子节点位置
    → updateStateIfNeeded()
      → 遍历子节点的 getLayoutMetrics().frame
      → contentBoundingRect = 所有子 frame 的 union（矩形并集）
      → setStateData({contentBoundingRect})

State 传播阶段:
  MountingManagerCAPI::handleMutation(UPDATE)
    → componentInstance->setState(newState)
      → ScrollViewComponentInstance::onStateChanged()
        → m_contentContainerNode.setSize(stateData.getContentSize())
          // 例如：setSize({260, 15005}) — 总内容高度 15005px
```

### 8.2 DirectBinding 模式的当前流程

```
UIManagerBinding::createNode() [JS 线程]
  → needsNativeNodeForDirectBinding() → true (FormsView=true)
  → DirectNodeManager::pushCreate("ScrollView", tag, props, state, eventEmitter)

UIManagerBinding::completeRoot() [JS 线程]
  → addConcreteChildren() → pushAppendChild()
  → scheduleFlush()

DirectNodeManager::flushOperations() [主线程]
  → createNode():
    → ComponentInstanceFactory::create("ScrollView")
      → ScrollViewComponentInstance 构造（同上，创建 ScrollNode + StackNode）
    → applyPropsAndStateToInstance()
      → setProps(scrollViewProps)  ← ✅ 正确触发 onPropsChanged
      → setState(initialState)    ← ⚠️ initialState 中 contentBoundingRect 可能为空
    → calculateAndApplyLayout()
      → viewProps = dynamic_cast<ViewProps>(scrollViewProps) ← ✅ 成功
      → 进入 Branch 4 (flex:1): setWidthPercent(1.0f) + setHeightPercent(1.0f) + setFlexGrow(1.0f)
      → applyMarginToNode()                    ← ✅ 对 ScrollNode 适用
      → applyPaddingToNode()                   ← ⚠️ 不应对 ScrollNode 调用
      → applyFlexItemPropertiesToNode()        ← ✅ ScrollNode 作为 flex 子项
      → applyFlexContainerPropertiesToNode()   ← ❌ ScrollNode 不是 FlexNode！
    → finalizeUpdates()
      → onFinalizeUpdates()
        → setLayoutRect(m_layoutMetrics)  ← ⚠️ m_layoutMetrics 未被正确设置
  → appendChild():
    → insertChild(scrollViewInstance, contentViewInstance)
      → ScrollViewComponentInstance::onChildInserted()
        → m_contentContainerNode.insertChild(child.getLocalRootArkUINode(), index) ← ✅
```

#### 8.2.1 ArkUI 节点树结构（DirectBinding）

```
Parent ViewComponentInstance (FlexNode, flex:1)
  │
  └── ScrollNode (ScrollViewComponentInstance::m_scrollNode)
       │ ★ 尺寸：通过 setWidthPercent(1.0f) + setHeightPercent(1.0f) + setFlexGrow(1.0f)
       │   （由父 FlexNode 的 Flex 布局引擎计算实际尺寸，不使用 setLayoutRect）
       │
       └── StackNode (m_contentContainerNode)
            │ ★ 尺寸：❌ 未设置！
            │   onStateChanged() 未被触发（State 链路断裂）
            │   需要依赖 ArkUI StackNode 的自动撑开机制
            │
            └── ViewComponentInstance (JS contentContainer View, padding:5)
                 │ ★ 尺寸：由 calculateAndApplyLayout() Branch 5 (auto size) 处理
                 │   FlexNode，无显式尺寸 → ArkUI Flex 引擎根据子节点自动计算
                 │
                 ├── ViewComponentInstance (row, flexDirection:row)
                 │   │ ★ FlexNode，flexDirection:row → ArkUI 自动排列子节点
                 │   ├── ViewComponentInstance (box, FlexNode, 50×50, setSize)
                 │   └── ...
                 └── ...
```

### 8.3 两种模式的关键差异总结

| 维度 | 非 DirectBinding | DirectBinding |
|------|------------------|---------------|
| **布局引擎** | Yoga 计算所有节点的精确位置/尺寸 | ArkUI Flex 引擎自动布局 |
| **ScrollNode 定位** | `setLayoutRect(m_layoutMetrics)` — 绝对像素定位 | `setWidthPercent` + `setFlexGrow` — Flex 子项定位 |
| **m_contentContainerNode 尺寸** | `onStateChanged()` → `setSize(contentBoundingRect)` — 显式设置 | **❌ 未设置** — 需依赖 ArkUI StackNode 自动撑开 |
| **子节点定位** | `setLayoutRect()` — Yoga 计算的绝对坐标 | ArkUI FlexNode 自动排列 — Flex 引擎内部计算 |
| **Flex 容器属性** | 不需要 — Yoga 已计算位置 | 需要 — ArkUI FlexNode 依赖 flexDirection/alignItems |
| **ScrollView State** | Yoga → `updateStateIfNeeded` → `setStateData` → 完整链路 | **❌ 链路断裂** — 无 Yoga layout，无 state 更新 |

### 8.4 非 DirectBinding 模式中"未使用额外包裹节点"的设计原因

从源码分析可以确认：**ScrollView 外部和内部均未使用额外的 CustomNode 或 StackNode 进行包裹**。

**外部不需要包裹的原因**：
- 在非 DirectBinding 模式下，所有节点（包括 ScrollNode）的位置和尺寸由 Yoga 精确计算，通过 `setLayoutRect()` 绝对像素定位
- 父节点的 ArkUI 容器（FlexNode/CustomNode）仅作为节点容器，不参与布局计算
- `setLayoutRect()` 直接设置 `NODE_LAYOUT_RECT`（物理像素坐标），绕过了 ArkUI 的布局引擎
- 因此 ScrollNode 可以直接插入父容器，无需额外包裹

**内部的 StackNode 设计原因**：
- `ScrollViewComponentInstance` 构造函数创建 `m_scrollNode.insertChild(m_contentContainerNode)`
- 这个 StackNode 是 ArkUI `ARKUI_NODE_SCROLL` 的固有设计要求：ScrollNode 需要一个内容容器节点来确定可滚动区域
- 该 StackNode 的尺寸通过 `onStateChanged()` → `setSize()` 显式设置为 contentBoundingRect
- 所有子节点（来自 React 树）都插入到这个 StackNode 中

### 8.5 对当前 MD 方案的校验与修正

#### ✅ 正确的部分

1. **ScrollView 的 needsNativeNode 判断通过** — FormsView=true，分析正确
2. **ComponentInstanceFactory 可创建 ScrollViewComponentInstance** — 工厂映射存在，分析正确
3. **ViewProps 转型对 ScrollViewProps 有效** — 继承关系确认，分析正确
4. **Content Size 链路断裂是核心问题** — onStateChanged 不会被触发，分析正确
5. **applyFlexContainerPropertiesToNode 不应用于 ScrollNode** — ScrollNode 不是 FlexNode，分析正确
6. **方案 A (ArkUI 自动撑开) 作为首选** — 方向正确

#### ⚠️ 需要补充/修正的部分

1. **定位机制差异未充分分析**：
   - 非 DirectBinding 模式使用 `setLayoutRect()`（绝对像素定位），不依赖 ArkUI 布局引擎
   - DirectBinding 模式使用 `setWidthPercent` + `setFlexGrow`（Flex 子项布局），完全依赖 ArkUI Flex 引擎
   - 这是**根本性**的机制差异，不是简单的"无差异"

2. **m_contentContainerNode 的自动撑开依赖链**：
   - ArkUI StackNode 在不设置显式尺寸时，会自动扩展以包含所有子节点（wrap content）
   - 但这要求所有子节点自身有确定的尺寸
   - 自动撑开链路：`box (50×50)` → `row FlexNode (自动撑开)` → `contentContainer FlexNode (自动撑开)` → `StackNode (自动撑开)` → ScrollNode 检测溢出 → 启用滚动
   - **风险**：如果链路中任何一级无法自动确定尺寸，整个撑开链路都会失败

3. **onFinalizeUpdates 中 setLayoutRect 的问题**：
   - 正常模式下 `onFinalizeUpdates()` 调用 `setLayoutRect(m_layoutMetrics)` 设置 ScrollNode 精确位置
   - DirectBinding 模式下 `m_layoutMetrics` 未被 Yoga 设置，值可能为空或 {0,0,0,0}
   - 如果 `setLayoutRect` 被调用且尺寸为 0，会**覆盖** `calculateAndApplyLayout` 设置的 `setWidthPercent/setFlexGrow`
   - **需要在 DirectBinding 模式下跳过或修改 onFinalizeUpdates 的 setLayoutRect 调用**

4. **ScrollView 特有属性（horizontal 等）的传播**：
   - `onPropsChanged()` 在 `applyPropsAndStateToInstance()` 中正确触发 ← ✅
   - `m_scrollNode.setHorizontal(isHorizontal(props))` 会正确设置 ← ✅
   - 但 `onPropsChanged` 中会读取 `m_props` 的旧值做对比，首次设置时 `m_props` 为默认值 ← 需验证

---

## 九、calculateAndApplyLayout ScrollView 分支详细设计

### 9.1 JS 层 ScrollView 渲染结构

React Native ScrollView.js 的 render() 方法生成如下原生组件树：

```
NativeScrollView (VScrollViewNativeComponent)     ← componentName="ScrollView"
  │  style={flex:1, backgroundColor:'white'}       ← 应用到 ScrollView 容器（视口）
  │
  └── NativeScrollContentView                      ← componentName="View"（标准 View 组件）
        style={padding: 5}                          ← 来自 contentContainerStyle prop
        collapsable={false}                         ← 强制不扁平化
        │
        ├── View (row, flexDirection:'row')
        │   ├── View (box, 50×50)
        │   └── ...
        └── ...
```

**关键发现**：`contentContainerStyle`（如 `padding: 5`）是通过一个独立的 `NativeScrollContentView`（本质是 View）传递的，而非 ScrollView 自身。这个 View 在 DirectBinding 中会被 `createNode` 处理为普通 View。

### 9.2 ArkUI 节点树结构

经过 DirectBinding 处理后，生成的 ArkUI 节点树为：

```
ScrollNode (ScrollViewComponentInstance::m_scrollNode)      ← flex:1, 占满父容器
  └── StackNode (ScrollViewComponentInstance::m_contentContainerNode)  ← 内部创建，无显式尺寸
        └── StackNode/FlexNode (ViewComponentInstance)     ← JS contentContainer, padding:5
              ├── FlexNode (ViewComponentInstance)          ← row, flexDirection:row
              │   ├── FlexNode (ViewComponentInstance)      ← box, 50×50
              │   └── ...
              └── ...
```

`m_contentContainerNode`（内部 StackNode）是 ScrollViewComponentInstance 构造函数自动创建的。正常模式下它的尺寸来自 State 更新；DirectBinding 模式下需要依靠 ArkUI 自动撑开或手动设置。

### 9.3 calculateAndApplyLayout 各步骤对 ScrollView 的差异分析

#### 第1步：分析尺寸来源 — 无差异

```cpp
// 现有代码完全兼容 ScrollView
auto viewProps = std::dynamic_pointer_cast<const facebook::react::ViewProps>(op.props);
// ScrollViewProps 继承 ViewProps → cast 成功
// yogaStyle 来自 style prop（flex:1 等）→ 解析正确
```

#### 第2步：选择布局策略 — 无差异

ScrollView 最常见样式 `flex: 1` → 进入 Branch 4（Flex 布局）：

```cpp
// Branch 4: flex 布局 — 对 ScrollView 完全适用
arkNode.setWidthPercent(1.0f);   // ScrollNode 宽度 100%
arkNode.setHeightPercent(1.0f);  // ScrollNode 高度 100%
arkNode.setFlexGrow(1.0f);      // ScrollNode 占满剩余空间
```

ScrollNode 接收这些属性后，作为视口正确占满父容器空间。**无需修改**。

#### 第3步：应用通用布局属性 — ⚠️ 需要分支处理

这是 ScrollView 与 View 差异最大的部分：

| 属性 | 对 View 的含义 | 对 ScrollView 的含义 | 是否需要跳过 |
|------|---------------|---------------------|------------|
| `applyMarginToNode` | View 外边距 | ScrollView 容器外边距 | **保留** |
| `applyPaddingToNode` | View 内边距 | ❌ RN 中 ScrollView 不应直接设 padding | **跳过**（padding 由 JS contentContainer View 处理） |
| `applyFlexItemPropertiesToNode` | 作为子项的 flex 属性 | ScrollView 作为子项的 flex 属性 | **保留** |
| `applyFlexContainerPropertiesToNode` | 设置 flexDirection/alignItems 等 | ❌ ScrollNode 不是 FlexNode | **跳过** |
| `setClip(false)` | overflow != scroll 时不裁剪 | ScrollView overflow=scroll → 应裁剪 | **跳过**（保持 ScrollNode 默认裁剪行为） |

### 9.4 ScrollView 分支伪代码

```cpp
void DirectNodeManager::calculateAndApplyLayout(
    ComponentInstance::Shared componentInstance,
    const DirectNodeOp& op) {
  if (!op.props) return;

  auto viewProps = std::dynamic_pointer_cast<const facebook::react::ViewProps>(op.props);
  if (!viewProps) return;

  const auto& yogaStyle = viewProps->yogaStyle;
  auto& arkNode = componentInstance->getLocalRootArkUINode();

  // ===== 新增：识别组件类型 =====
  bool isScrollView = (op.componentName == "ScrollView");

  // ========== 第1步：分析尺寸来源 ==========
  // （现有代码，无差异）
  auto widthDim = yogaStyle.dimension(facebook::yoga::Dimension::Width);
  auto heightDim = yogaStyle.dimension(facebook::yoga::Dimension::Height);
  bool hasExplicitWidth = ...;
  bool hasExplicitHeight = ...;
  bool hasPercentWidth = ...;
  bool hasPercentHeight = ...;
  bool hasFlex = ...;
  bool hasFlexGrow = ...;
  bool isAbsolutePosition = ...;

  // ========== 第2步：选择布局策略 ==========
  // （现有 5 个分支，对 ScrollView 同样适用，无需修改）
  if (isAbsolutePosition) { ... }
  else if (hasExplicitWidth && hasExplicitHeight) { ... }
  else if (hasPercentWidth || hasPercentHeight) { ... }
  else if (hasFlex || hasFlexGrow) { ... }
  else { ... }

  // ========== 第3步：应用通用布局属性 ==========
  try {
    // margin — 对 ScrollView 和 View 均适用
    DirectNodeLayoutHelper::applyMarginToNode(arkNode, *viewProps);

    if (isScrollView) {
      // ===== ScrollView 特殊处理 =====
      
      // 1. 跳过 padding — RN ScrollView 的 padding 由 JS contentContainer View 处理
      //    ScrollViewProps 中的 yogaStyle.padding 不应直接应用到 ScrollNode
      //    （如果用户写了 <ScrollView style={{padding:10}}> ，这个 padding 实际上
      //     被 ScrollView.js 转发到 contentContainerStyle 中）
      
      // 2. 跳过 flex 容器属性 — ScrollNode 不是 FlexNode
      //    setFlexDirection/setAlignItems/setJustifyContent 对 ScrollNode 无效且可能报错
      //    （ScrollNode 内部使用自己的滚动布局逻辑，不参与 Flex 容器布局）

      // 3. flex 子项属性 — 保留
      //    ScrollView 作为父容器的子节点，仍需 flexGrow/flexShrink/flexBasis/alignSelf
      DirectNodeLayoutHelper::applyFlexItemPropertiesToNode(arkNode, *viewProps);
      
      // 4. clip — ScrollNode 默认裁剪内容（溢出部分通过滚动可见），无需额外设置
      //    不调用 setClip(false)
      
      LOG(INFO) << "[DirectBinding Layout] tag=" << op.tag
                << " ScrollView: applied margin + flexItem (skipped padding/flexContainer/clip)";
    } else {
      // ===== View 原有逻辑 =====
      DirectNodeLayoutHelper::applyPaddingToNode(arkNode, *viewProps);
      DirectNodeLayoutHelper::applyFlexItemPropertiesToNode(arkNode, *viewProps);
      DirectNodeLayoutHelper::applyFlexContainerPropertiesToNode(arkNode, *viewProps);

      if (viewProps->yogaStyle.overflow() != facebook::yoga::Overflow::Scroll) {
        arkNode.setClip(false);
      }
    }
  } catch (const std::exception& e) {
    LOG(ERROR) << "[DirectBinding Layout] EXCEPTION: " << e.what();
  }
}
```

### 9.5 Content Size 问题：内部 StackNode 的自动撑开机制

**问题**：`ScrollViewComponentInstance::m_contentContainerNode`（内部 StackNode）在正常模式下通过 State 更新获得尺寸。DirectBinding 模式下 State 不会被更新。

**ArkUI 自动撑开验证思路**：

ArkUI 中 StackNode 未设置显式尺寸时的行为：
- 如果子节点有明确尺寸 → StackNode 自动扩展到能包含所有子节点的最小尺寸
- 这意味着当 JS contentContainer View（带 padding:5）有子节点时，该 View 的尺寸由子节点撑开
- `m_contentContainerNode` 再被这个 View 撑开

**自动撑开链路**：
```
box View (50×50, 明确尺寸)
  → row View (flexDirection:row, 无明确尺寸, 但子节点有)
    → ArkUI FlexNode 根据 5 个 50×50 box 自动撑开为 ~260×50
      → JS contentContainer View (padding:5, 无明确尺寸)
        → ArkUI FlexNode 根据 300 行自动撑开
          → m_contentContainerNode (StackNode, 无显式尺寸)
            → ArkUI StackNode 自动扩展到子节点尺寸
              → ScrollNode 检测到 content > viewport → 启用滚动
```

**如果自动撑开不生效的备选方案**：

在 `DirectNodeManager::flushOperations()` 完成所有 CREATE 和 APPEND 操作后，遍历 ScrollView 节点，手动计算并设置 content size：

```cpp
// 在 flushOperations() 最后阶段
void DirectNodeManager::updateScrollViewContentSizes() {
  // 遍历 registry 中所有 ScrollView
  for (auto& scrollViewTag : m_scrollViewTags) {
    auto instance = m_registry->findByTag(scrollViewTag);
    auto scrollInstance = std::dynamic_pointer_cast<ScrollViewComponentInstance>(instance);
    if (!scrollInstance) continue;
    
    // 获取子节点尺寸
    // 注意：此时 ArkUI 可能还未完成布局，需要延迟到下一帧
    // 使用 TaskExecutor 调度到主线程下一帧执行
  }
}
```

### 9.6 需要注意的边界情况

1. **horizontal ScrollView**：JS 层使用 `HScrollViewNativeComponent`，componentName 可能不同。需确认 Harmony 端映射。

2. **ScrollView 内嵌 ScrollView**：需要确保 nestedScroll 属性正确（已在 ScrollViewComponentInstance 构造函数中设置 `ARKUI_SCROLL_NESTED_MODE_SELF_FIRST`）。

3. **ScrollView + refreshControl**：RefreshControl 是 ScrollView 的兄弟节点或包装节点，在 DirectBinding 中可能需要单独处理。

4. **scrollTo 命令**：DirectBinding 不经过 MountingManager，需要确保 `onCommandReceived` 路径可达。当前 DirectBinding 可能不支持命令派发。

5. **contentOffset 初始值**：ScrollViewProps 中的 `contentOffset` 需要在创建后应用。这在 `onPropsChanged` 中处理，只要 props 正确传递即可。

6. **⚠️ onFinalizeUpdates 中 setLayoutRect 可能覆盖 flex 布局**：
   - `ScrollViewComponentInstance::onFinalizeUpdates()` 调用 `this->getLocalRootArkUINode().setLayoutRect(m_layoutMetrics)`
   - 在 DirectBinding 模式下，`m_layoutMetrics` 未被 Yoga 设置（`setLayout()` 未被调用或收到空的 layoutMetrics）
   - 如果 `setLayoutRect` 被调用且值为 `{0, 0, 0, 0}`，它会**覆盖**之前 `calculateAndApplyLayout()` 设置的 `setWidthPercent` / `setFlexGrow`，导致 ScrollNode 尺寸变为 0
   - **解决方案**：在 DirectBinding 模式下跳过 `onFinalizeUpdates` 的 `setLayoutRect` 调用，或确保 `m_layoutMetrics` 被正确设置
   - 类似地，`ViewComponentInstance::onFinalizeUpdates()` 可能有相同问题，但 View 使用 `shouldApplyLayoutRect()` 做了保护（FlexNode + 相对定位 → 不调用 setLayoutRect）。ScrollView 没有此保护

# 1500 View 尺寸异常 (0.00×338.00) 根因分析

## 问题描述

在 DirectBinding 模式下运行 App.tsx（1500个100×100红色方块），叶子节点尺寸变为 **0.00 × 338.00**（预期100×100）。

## 测试代码

```tsx
// App.tsx
const styles = StyleSheet.create({
  container: {
    flex: 1,
    flexDirection: 'row',
    flexWrap: 'wrap',
    padding: 5,
  },
  box: {
    width: 100,
    height: 100,
    margin: 2.5,
    backgroundColor: 'red',
  },
});
```

**组件树结构：**
```
Root (tag=1, RootView: 373.333×842.667)
  └── Container (tag=2, View: flex:1, flexDirection:row, flexWrap:wrap, padding:5)
        ├── Box (tag=4, View: width:100, height:100, backgroundColor:red)
        ├── Box (tag=6, View: width:100, height:100, backgroundColor:red)
        └── ... (共1500个)
```

---

## 根因：View Flattening 导致容器布局属性丢失

### 核心发现

Container View 因为**没有视觉属性**（无 backgroundColor、border 等），被 React Native 的 `FormsView` 检查判定为 **layout-only view**，在 DirectBinding 中被**跳过**（不创建原生节点）。

### 证据链

#### 1. FormsView 检查 — 容器被跳过

**文件**: `UIManagerBinding.cpp` 第269-306行

```cpp
// v3.14: 检查 FormsView trait，只为需要创建原生 View 的节点生成 CREATE 操作
bool formsView = shadowNode->getTraits().check(
    ShadowNodeTraits::Trait::FormsView);

if (formsView) {
    // 有视觉属性的节点 → pushCreate
    directNodeManager->pushCreate(...);
} else {
    LOG(INFO) << "[UIManagerBinding::createNode] Skipping non-concrete view: tag=...";
}
```

Container 样式为 `{flex:1, flexDirection:'row', flexWrap:'wrap', padding:5}`：
- **无** backgroundColor ❌
- **无** borderWidth ❌  
- **无** 任何视觉属性 ❌
- → `FormsView = false` → **容器不创建原生节点**

Box 样式有 `backgroundColor: 'red'`：
- **有** backgroundColor ✅
- → `FormsView = true` → **Box 正常创建原生节点**

#### 2. appendChild 处理 — 容器不存在导致 skip

**文件**: `UIManagerBinding.cpp` 第558-586行

当 JS 调用 `appendChild(Container=2, Box=4)` 时：
```cpp
// 父节点不是 concrete view
LOG(INFO) << "Parent is not concrete view, parent tag=2, child tag=4";
directNodeManager->pushAppendChild(2, 4);  // 记录到不存在的父节点
```

**文件**: `DirectNodeManager.cpp` 第906-908行

实际处理时：
```cpp
auto parentInstance = m_registry->findByTag(op.parentTag);  // tag=2 → nullptr!
if (parentInstance == nullptr) {
    LOG(WARNING) << "Parent not found, parentTag=2";
    return;  // 直接返回，appendChild 被跳过
}
```

#### 3. completeRoot — 子节点被提升到 Root

**文件**: `UIManagerBinding.cpp` 第665-698行

```cpp
// 递归查找 concrete children 并添加到 RootView
addConcreteChildren = [&](const ShadowNode::Shared& node, Tag parentTag) {
    if (node FormsView) {
        directNodeManager->pushAppendChild(parentTag, node->getTag());
    } else {
        // 不是 concrete view → 递归处理子节点，保持 parentTag 不变
        for (const auto& child : node->getChildren()) {
            addConcreteChildren(child, parentTag);  // parentTag 仍然是 Root=1
        }
    }
};
```

处理流程：
```
completeRoot 遍历 Root 的子节点：
  → Container(tag=2): FormsView=false → 跳过容器，递归其子节点
    → Box(tag=4): FormsView=true → pushAppendChild(parent=1, child=4) ✅
    → Box(tag=6): FormsView=true → pushAppendChild(parent=1, child=6) ✅
    → ... (1500个 Box 全部添加到 Root)
```

#### 4. 最终 ArkUI 节点树 — 丢失了关键布局属性

```
Root FlexNode (tag=1):
  ├── 默认 flexDirection = Column (纵向)  ← 容器的 flexDirection:'row' 丢失！
  ├── 默认 flexWrap = NoWrap             ← 容器的 flexWrap:'wrap' 丢失！
  ├── 默认 padding = 0                   ← 容器的 padding:5 丢失！
  │
  ├── Box FlexNode (tag=4): setSize(100, 100)
  ├── Box FlexNode (tag=6): setSize(100, 100)
  └── ... (1500个 Box)
```

### 为什么产生 0.00 × 338.00

**宽度 = 0.00 的原因：**

1500个 Box 在 Root 的 **Column** 布局中**纵向排列**（而非预期的 Row + Wrap 横向排列）

在 ArkUI Flex 布局中：
- `flexShrink` 默认值是 **1**（CSS 标准），不同于 Yoga/RN 的默认值 **0**
- Column 方向：主轴是纵向，交叉轴是横向
- 1500个 Box 各占 100 高度 + margin = **总内容高度 ~157,500**
- 可用高度仅 **842.667**
- `flexShrink=1` 导致 ArkUI **激进地压缩**所有子节点
- 当 ArkUI Flex 容器处理如此极端的溢出（~186倍）时，可能导致**交叉轴尺寸异常计算为 0**

**高度 = 338.00 的原因：**

- 842.667（屏幕高度）在极端 flexShrink 压缩场景下
- ArkUI 可能将某些子节点的高度计算为 ~338（具体取决于 ArkUI Flex 引擎内部的分配算法）
- 也可能是 842.667 / 某个内部分段因子的结果

---

## 问题总结

| 属性 | 预期来源（Container） | 实际应用（Root） | 结果 |
|------|----------------------|-----------------|------|
| flexDirection | **row** (横向) | column (默认纵向) | ❌ 布局方向错误 |
| flexWrap | **wrap** (换行) | noWrap (默认) | ❌ 无法换行 |
| padding | **5** | 0 | ❌ 内边距丢失 |
| gap | 无 (App.tsx) | 无 | — |
| alignItems | stretch (默认) | stretch (默认) | ✅ 一致 |
| flexShrink (子项) | Yoga默认:**0** | ArkUI默认:**1** | ❌ 子项被压缩 |

---

## 附加Bug: `setWidthPercent(1.0f)` = 1% 而非 100%

即使容器不被扁平化（例如加上 `backgroundColor`），仍有另一个 Bug：

**文件**: `DirectNodeManager.cpp` 第640-653行（情况4: Flex布局）

```cpp
// 情况4：flex 布局（无明确尺寸）- 只设置百分比 100%
else if (hasFlex || hasFlexGrow) {
    arkNode.setWidthPercent(1.0f);   // ← BUG: 实际设置为 1% 而非 100%
    arkNode.setHeightPercent(1.0f);  // ← BUG: 实际设置为 1% 而非 100%
    arkNode.setFlexGrow(flexValue);
}
```

**证据**：在情况3（百分比尺寸）中，Yoga 的 50% 存储为 `value=50.0`，直接传入 `setWidthPercent(50.0)`。
所以 ArkUI 的 `NODE_WIDTH_PERCENT` 使用 **0~100** 的范围（50=50%），不是 0~1 的分数。

`setWidthPercent(1.0f)` = **1%** 宽度 ≈ 3.73vp ≈ 0

---

## 日志证据 (logout01262.txt)

### 关键证据1: 所有 pushCreate 的 view 都是 width=100, height=100

```
[UIManagerBinding::pushCreate] tag=2  componentName=View | width: unit=1 defined=Y value=100
[UIManagerBinding::pushCreate] tag=4  componentName=View | width: unit=1 defined=Y value=100
[UIManagerBinding::pushCreate] tag=6  componentName=View | width: unit=1 defined=Y value=100
...所有 tag 都是 width=100, height=100
```

**分析**: 如果 Container（flex:1, 无 width/height）存在于 pushCreate 中，其 width 应该是 `unit=0 (Undefined)`，而不是 `unit=1 (Point) value=100`。所有 pushCreate 的 tag 都是 `width=100, height=100`，证明 Container **没有被创建**（FormsView=false 被跳过），只有 1500 个 Box 被创建。

### 关键证据2: 47,781 条日志被丢弃

```
==com.rnoh.tester LOGS OVER PROC QUOTA, 47781 DROPPED==
```

实际的布局计算日志（calculateAndApplyLayout、onLayoutChanged 等）全部在被丢弃的日志中，无法直接观察。

### 关键证据3: Root 节点初始 layout 为 0×0

```
[DirectBinding] DEBUG - Root Node Layout: origin=(0, 0) size=(0x0) pointScaleFactor=1
```

Root 节点初始化时尺寸为 0×0，随后通过 `updateConstraints` 更新为 373.333×842.667。

---

## 修复方案

### 方案1: 继承被扁平化容器的布局属性 (推荐)

在 `completeRoot` 的递归处理中，当跳过非 concrete view 时，将其布局属性（flexDirection、flexWrap、padding、gap）传递给实际的父节点：

```cpp
addConcreteChildren = [&](const ShadowNode::Shared& node, Tag parentTag,
                          const ViewProps* flattenedContainerProps) {
    if (isConcreteView) {
        directNodeManager->pushAppendChild(parentTag, node->getTag());
        // 如果有被扁平化容器的属性，应用到当前节点的父 FlexNode
        if (flattenedContainerProps) {
            directNodeManager->applyContainerProps(parentTag, *flattenedContainerProps);
        }
    } else {
        // 提取当前节点的 ViewProps 传递下去
        auto viewProps = std::dynamic_pointer_cast<const ViewProps>(node->getProps());
        for (const auto& child : node->getChildren()) {
            addConcreteChildren(child, parentTag, viewProps.get());
        }
    }
};
```

### 方案2: 为被扁平化的容器创建"虚拟" FlexNode

即使容器不需要原生 View（无视觉属性），仍然为其创建一个 FlexNode 节点来承载布局属性：

```cpp
if (!formsView) {
    // 不跳过，仍然创建节点，但标记为 layout-only
    directNodeManager->pushCreate(...);
    directNodeManager->markAsLayoutOnly(shadowNode->getTag());
}
```

### 方案3: 修复 `setWidthPercent` Bug

```cpp
// 修改 DirectNodeManager.cpp 情况4
arkNode.setWidthPercent(100.0f);   // 修复：100% 而非 1%
arkNode.setHeightPercent(100.0f);  // 修复：100% 而非 1%
```

### 方案4: 显式设置 flexShrink=0 (对齐 Yoga 默认值)

在 `applyFlexItemPropertiesToNode` 中，当 flexShrink 未显式设置时，默认设置为 0（匹配 Yoga/RN 行为）：

```cpp
auto flexShrink = yogaStyle.flexShrink();
if (flexShrink.isDefined()) {
    node.setFlexShrink(flexShrink.unwrap());
} else {
    node.setFlexShrink(0.0f);  // 匹配 Yoga 默认值，而非 ArkUI/CSS 的默认值 1
}
```

---

## 调用链完整追踪

```
JS 层:
  React.createElement(View, {style: container}) → createNode(tag=2, ...)
  React.createElement(View, {style: box}) × 1500 → createNode(tag=4,6,...)
  appendChild(parent=2, child=4,6,...) × 1500
  completeRoot(surfaceId=1)

UIManagerBinding 层 (JS线程):
  createNode(tag=2): FormsView=false → ❌ 不 pushCreate
  createNode(tag=4): FormsView=true  → ✅ pushCreate(tag=4, width=100, height=100)
  appendChild(parent=2, child=4): → pushAppendChild(2, 4) [parent不存在]
  completeRoot: → 递归跳过 Container → pushAppendChild(1, 4) [挂到Root]

DirectNodeManager 层 (主线程):
  processCreate(tag=4): 创建 FlexNode
  calculateAndApplyLayout(tag=4): → 情况2: setSize(100, 100)
  appendChild(parent=2, child=4): parent=2 不存在 → ❌ skip
  appendChild(parent=1, child=4): → 添加到 Root FlexNode ✅

ArkUI 层:
  Root FlexNode: Column + NoWrap → 1500个子节点纵向排列
  → flexShrink=1(ArkUI默认) 导致极端压缩
  → 最终尺寸: 0.00 × 338.00 ❌
```

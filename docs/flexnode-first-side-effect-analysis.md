# FlexNode-First 补丁副作用分析与隔离修复方案

## 一、问题描述

FlexNode-First 补丁为解决 DirectBinding 模式下 `alignSelf: 'center'` 不生效的问题，将 `ViewComponentInstance` 构造函数从默认 CustomNode 改为默认 FlexNode。该修改是 **全局性** 的，未区分 DirectBinding 与非 DirectBinding 流程，导致非 DirectBinding 流程中 View 也被实现为 FlexNode（`ARKUI_NODE_FLEX`），偏离了原始设计（CustomNode + Yoga 绝对定位）。

**修复原则**：
- **DirectBinding 流程**：已有实现不改，View 继续使用 FlexNode
- **非 DirectBinding 流程**：恢复为原始实现，View 使用 CustomNode（Yoga 全权控制布局）
- **两条路径完全隔离**，互不影响

## 二、原始设计（RNOH 上游）

### 2.1 节点类型选择策略

RNOH 上游的 `ViewComponentInstance` 默认使用 `CustomNode`（Stack 布局），仅在特定条件下升级为 `FlexNode`：

```cpp
// 原始 shouldUseFlexNode() — 条件式判断
bool ViewComponentInstance::shouldUseFlexNode(const ViewProps& props) {
  const auto& yogaStyle = props.yogaStyle;

  // flexWrap 不是 nowrap → 需要 FlexNode
  if (flexWrap == Wrap::Wrap || flexWrap == Wrap::WrapReverse) return true;
  // flexDirection 不是 column → 需要 FlexNode
  if (flexDirection != FlexDirection::Column) return true;
  // justifyContent 是 space-* → 需要 FlexNode
  if (justifyContent == SpaceBetween/SpaceAround/SpaceEvenly) return true;
  // 非默认的 justifyContent/alignItems → 需要 FlexNode
  if (justifyContent != FlexStart ||
      (alignItems != Stretch && alignItems != Auto)) return true;

  return false;  // 默认使用 CustomNode
}
```

### 2.2 布局流程（纯 Yoga 控制）

```
Yoga 计算 → {origin: (x, y), size: (w, h)} → setLayoutRect(origin, size, scale)
                                                → 所有节点绝对像素定位
```

基类 `CppComponentInstance::onLayoutChanged()` 始终调用 `setLayoutRect()`，将 Yoga 计算的 position + size 完整应用到 ArkUI 节点。ArkUI 节点本身的布局引擎不参与定位。

### 2.3 节点类型的属性支持差异

| 属性 | CustomNode (Stack) | FlexNode (Flex) |
|------|-------------------|-----------------|
| `flexDirection` | ✗（设置的是文本方向） | ✓ |
| `flexWrap` | ✗（空操作） | ✓ |
| `justifyContent` | △（仅 stackAlign 近似） | ✓ |
| `alignItems` | △（仅 stackAlign 近似） | ✓ |
| 子节点 `alignSelf` | ✗（父非 Flex 无效） | ✓ |

> 在原始设计中，这些差异 **不影响布局结果**，因为所有定位都由 Yoga + `setLayoutRect()` 完成，ArkUI 节点类型只影响事件处理和渲染。

## 三、FlexNode-First 修改的引入及副作用

### 3.1 触发问题

DirectBinding 模式下 `alignSelf: 'center'` 不生效。根因：父容器 props 全默认值，`shouldUseFlexNode()` 返回 false，创建了 CustomNode。但 DirectBinding 依赖 ArkUI 节点自身的布局引擎，CustomNode 不支持 `alignSelf`。

### 3.2 FlexNode-First 实施（当前代码状态）

```cpp
// 当前 ViewComponentInstance.cpp 构造函数
ViewComponentInstance::ViewComponentInstance(Context context)
    : CppComponentInstance(std::move(context)) {
  // FlexNode-First: 直接创建 FlexNode（不区分模式）
  m_flexNode = std::make_unique<FlexNode>(m_arkUINodeCtx);
  m_flexNode->setFlexNodeDelegate(this);
  m_useFlexNode = true;
  m_nodeInitialized = true;
}
```

### 3.3 配套修改

为防止 FlexNode 的 Flex 引擎与 `setLayoutRect` 冲突，新增了 `shouldApplyLayoutRect()`：

```cpp
// 当前 shouldApplyLayoutRect()
bool ViewComponentInstance::shouldApplyLayoutRect() const {
  if (!m_useFlexNode || !m_flexNode) return true;   // CustomNode → 需要
  if (positionType == Absolute) return true;          // 绝对定位 → 需要
  return false;  // FlexNode + relative → 不需要（让 Flex 引擎处理）
}
```

`onLayoutChanged()` 对应修改：`shouldApplyLayoutRect()` 返回 false 时只调 `setSize()`，丢弃 Yoga 的 origin。

### 3.4 对非 DirectBinding 流程的副作用

| 维度 | 原始设计 | FlexNode-First 后 |
|------|---------|-------------------|
| ArkUI 节点类型 | CustomNode (Stack) | FlexNode (Flex) |
| setLayoutRect 调用 | 始终调用 | 仅 absolute 时调用 |
| Yoga 位置信息 | 完整应用 (origin + size) | **仅 size，origin 丢弃** |
| 布局模式 | 纯 Yoga 绝对定位 | **混合（Yoga 尺寸 + FlexNode 位置）** |

### 3.5 因果链

```
alignSelf 不生效（DirectBinding 专有问题）
    ↓
FlexNode-First：构造函数直接创建 FlexNode（全局修改）  ← 过度修改
    ↓
FlexNode 的 Flex 引擎与 Yoga 的 setLayoutRect 冲突
    ↓
shouldApplyLayoutRect() 跳过 setLayoutRect
    ↓
非 DirectBinding 流程的 Yoga 位置信息被丢弃
    ↓
非 DirectBinding 布局从「纯 Yoga」变为「混合模式」
```

**核心错误**：FlexNode-First 修改没有区分 DirectBinding 和非 DirectBinding 模式。DirectBinding **需要** FlexNode，非 DirectBinding **不需要**。

## 四、修复方案：通过 Context 标记隔离两条路径

### 4.1 方案思路

`DirectNodeManager::isEnabled()` 已经能判断当前是否为 DirectBinding 模式。在组件创建时，将该信息通过 `ComponentInstance::Context` 传递给各 ComponentInstance，由 `DirectNodeManager` 创建时传入 `true`，非 DirectBinding 路径使用默认值 `false`。

ViewComponentInstance 根据该标记选择行为：
- `isDirectBinding = true` → **保持当前 FlexNode 实现不变**（已有代码不改）
- `isDirectBinding = false` → **始终使用 CustomNode**（非 DirectBinding 流程中永不使用 FlexNode）

**最小改动原则**：仅在关键分支点添加 `m_isDirectBinding` 判断，现有存量代码（如 `shouldUseFlexNode` 返回 true、`initializeNode` 空操作、`onChildInserted` 注释掉的升级逻辑等）全部保持原样不动。

### 4.2 当前两条创建路径

```
DirectBinding 路径（不改）：
  DirectNodeManager::createNode/createNodeLightweight()
    → m_factory->create(tag, handle, name)  // 需改为传入 isDirectBinding=true
      → new ViewComponentInstance(ctx)
      → 当前：FlexNode ✓（正确，保持）

非 DirectBinding 路径（恢复）：
  ComponentInstanceProvider::getComponentInstance()
    → m_componentInstanceFactory->create(tag, handle, name)  // 默认 false，无需改
      → new ViewComponentInstance(ctx)
      → 当前：FlexNode ✗（错误，应恢复为 CustomNode）
```

### 4.3 需要修改的文件

```
packages/tester/harmony/react_native_openharmony/src/main/cpp/RNOH/
├── ComponentInstance.h           // 1. Context 增加 isDirectBinding + 成员变量 + 查询方法
├── ComponentInstance.cpp         // 2. 构造函数保存 isDirectBinding
├── ComponentInstanceFactory.h    // 3. create() 增加 isDirectBinding 参数
├── DirectNodeManager.cpp         // 4. 传入 isDirectBinding=true
└── RNOHCorePackage/ComponentInstances/
    ├── ViewComponentInstance.cpp  // 5. 非 DirectBinding 恢复 CustomNode
    └── ScrollViewComponentInstance.cpp  // 6. 用 isDirectBinding() 替代 size>0 判断
```

### 4.4 修改详情

#### 4.4.1 ComponentInstance.h — Context 增加标记

```cpp
struct Context {
    Tag tag;
    ComponentHandle componentHandle;
    std::string componentName;
    Dependencies::Shared dependencies;
    ArkUINode::Context::Shared arkUINodeContext;

    // ===== 新增 =====
    /**
     * @brief 标记是否由 DirectBinding 模式创建。
     * DirectBinding 模式下依赖 ArkUI 自身的布局引擎（FlexNode）。
     * 非 DirectBinding 模式下走 Yoga 布局 + setLayoutRect 绝对定位（CustomNode）。
     */
    bool isDirectBinding = false;
};
```

protected 成员区域增加：

```cpp
protected:
  // ... 现有成员 ...

  /**
   * @brief 标记此组件是否由 DirectBinding 模式创建。
   */
  bool m_isDirectBinding = false;
```

public 区域增加查询方法：

```cpp
public:
  bool isDirectBinding() const { return m_isDirectBinding; }
```

#### 4.4.2 ComponentInstance.cpp — 保存标记

```cpp
ComponentInstance::ComponentInstance(Context ctx)
    : m_tag(ctx.tag),
      m_componentHandle(ctx.componentHandle),
      m_componentName(std::move(ctx.componentName)),
      m_deps(std::move(ctx.dependencies)),
      m_arkUINodeCtx(std::move(ctx.arkUINodeContext)),
      m_isDirectBinding(ctx.isDirectBinding) {       // ← 新增
  // ...
}
```

#### 4.4.3 ComponentInstanceFactory.h — create() 增加参数

```cpp
ComponentInstance::Shared create(
    facebook::react::Tag tag,
    facebook::react::ComponentHandle componentHandle,
    std::string componentName,
    bool isDirectBinding = false) {             // ← 新增，默认 false
  m_threadGuard.assertThread();
  ComponentInstance::Context ctx = {
      .tag = tag,
      .componentHandle = componentHandle,
      .componentName = componentName,
      .dependencies = m_dependencies,
      .arkUINodeContext = m_arkUINodeContext,
      .isDirectBinding = isDirectBinding};      // ← 新增
  // ... 后续不变
}
```

> 默认值 `false` 保证非 DirectBinding 调用方（ComponentInstanceProvider、三方库等）无需修改。

#### 4.4.4 DirectNodeManager.cpp — 传入 true

DirectBinding 创建入口（两处 `m_factory->create()` 调用）增加第 4 参数：

```cpp
// createNode()（约 L745）
auto componentInstance =
    m_factory->create(op.tag, op.componentHandle, op.componentName,
                      /*isDirectBinding=*/true);

// createNodeLightweight()（约 L781）
auto componentInstance =
    m_factory->create(op.tag, op.componentHandle, op.componentName,
                      /*isDirectBinding=*/true);
```

**非 DirectBinding 调用方无需任何修改**（使用默认值 `false`）。

#### 4.4.5 ViewComponentInstance.cpp — 核心修改

**原则：DirectBinding 的已有代码不动，非 DirectBinding 始终 CustomNode，存量代码保持原样。**

**实际只需修改两处：构造函数 + shouldApplyLayoutRect。** 其余函数（shouldUseFlexNode、initializeNode、onChildInserted、onLayoutChanged）保持当前代码不动。

**构造函数**：增加 `m_isDirectBinding` 分支

```cpp
ViewComponentInstance::ViewComponentInstance(Context context)
    : CppComponentInstance(std::move(context)) {
  if (m_isDirectBinding) {
    // DirectBinding 模式：使用 FlexNode（已有实现，不改）
    m_flexNode = std::make_unique<FlexNode>(m_arkUINodeCtx);
    m_flexNode->setFlexNodeDelegate(this);
    m_useFlexNode = true;
    m_nodeInitialized = true;
  } else {
    // 非 DirectBinding 模式：始终使用 CustomNode，永不使用 FlexNode
    m_customNode = std::make_unique<CustomNode>(m_arkUINodeCtx);
    m_customNode->setCustomNodeDelegate(this);
    m_useFlexNode = false;
    m_nodeInitialized = true;  // 直接标记完成，不需要延迟初始化
  }
  
  LOG(INFO) << "[ViewCI] Created with "
            << (m_useFlexNode ? "FlexNode" : "CustomNode")
            << ", tag=" << getTag()
            << ", directBinding=" << m_isDirectBinding;
}
```

> **关于非 DirectBinding 永不用 FlexNode 的说明**：
> 原有流程中所有布局均由 Yoga 计算 + `setLayoutRect()` 绝对定位，CustomNode 作为纯容器即可。
> 即使 `flexWrap`、`alignSelf` 等属性在 CustomNode 上不生效，也不影响布局结果，
> 因为 ArkUI 节点本身不参与定位计算。
> `m_nodeInitialized = true` 确保 `initializeNode()` 不会再做任何事。

**shouldUseFlexNode() / initializeNode() / onChildInserted()**：**保持当前代码不动**

这些函数在当前实现中已经是：
- `shouldUseFlexNode()`：always return true（FlexNode-First 遗留）
- `initializeNode()`：空操作（FlexNode-First 遗留）
- `onChildInserted()`：升级逻辑已注释（FlexNode-First 遗留）

由于构造函数中 `m_nodeInitialized = true`，这些代码对非 DirectBinding 路径不产生任何影响，保持原样即可。

**shouldApplyLayoutRect()**：在最前面增加 isDirectBinding 判断

```cpp
bool ViewComponentInstance::shouldApplyLayoutRect() const {
  if (!m_isDirectBinding) {
    // 非 DirectBinding：始终需要 setLayoutRect（Yoga 绝对定位）
    return true;
  }

  // 以下为 DirectBinding 已有逻辑，不改 ↓
  if (!m_useFlexNode || !m_flexNode) {
    return true;
  }
  if (m_props) {
    const auto& yogaStyle = m_props->yogaStyle;
    if (yogaStyle.positionType() == facebook::yoga::PositionType::Absolute) {
      return true;
    }
  }
  return false;
}
```

**onLayoutChanged()**：**保持当前代码不动**

`shouldApplyLayoutRect()` 的修改已经确保非 DirectBinding 始终走 `setLayoutRect` 分支，
`onLayoutChanged` 中的 `else` 分支（`setSize`）对非 DirectBinding 是死代码，无需修改。

#### 4.4.6 ScrollViewComponentInstance.cpp — 改用 isDirectBinding 判断

```cpp
// onFinalizeUpdates() 中 setLayoutRect 保护
if (parent && !isRefresh) {
    if (this->isDirectBinding()) {
        // DirectBinding 模式：不调用 setLayoutRect（已有逻辑不改）
        // 尺寸由 calculateAndApplyLayout() 设置的 flex 属性控制
    } else {
        // 非 DirectBinding 模式：Yoga 已设置 m_layoutMetrics，正常调用
        this->getLocalRootArkUINode().setLayoutRect(m_layoutMetrics);
    }
}
```

### 4.5 修改影响范围

| 调用方 | 是否需要修改 | 说明 |
|--------|------------|------|
| `DirectNodeManager::createNode()` | ✅ | 传入 `isDirectBinding=true` |
| `DirectNodeManager::createNodeLightweight()` | ✅ | 传入 `isDirectBinding=true` |
| `ComponentInstanceProvider::getComponentInstance()` | ❌ | 默认值 `false` |
| `ComponentInstanceProvider::processPreallocationRequest()` | ❌ | 默认值 `false` |
| `ComponentInstanceFactory::createArkTSComponent()` | ❌ | ArkTS 组件不走此路径 |
| 三方库调用 `create()` | ❌ | 默认值 `false`，向后兼容 |

### 4.6 修改前后行为对比

| 流程 | 修改前（当前） | 修改后 |
|------|--------------|-------|
| 非 DirectBinding View 节点类型 | FlexNode（错误） | **CustomNode（始终）** |
| 非 DirectBinding onLayoutChanged | 跳过 setLayoutRect（错误） | **始终 setLayoutRect** |
| 非 DirectBinding shouldUseFlexNode | always true | 保持不变（不会被调用到） |
| 非 DirectBinding initializeNode | 空操作 | 保持不变（m_nodeInitialized=true） |
| 非 DirectBinding onChildInserted | 升级逻辑已注释 | 保持不变 |
| DirectBinding View 节点类型 | FlexNode | FlexNode（**不变**） |
| DirectBinding onLayoutChanged | setSize only | setSize only（**不变**） |
| DirectBinding calculateAndApplyLayout | 正常工作 | 正常工作（**不变**） |

### 4.7 实际代码改动量总结

| 文件 | 改动类型 | 改动量 |
|------|---------|--------|
| `ComponentInstance.h` | Context 新增字段 + 成员变量 + getter | ~8 行 |
| `ComponentInstance.cpp` | 构造函数初始化列表 | 1 行 |
| `ComponentInstanceFactory.h` | create() 新增参数 + Context 赋值 | 2 行 |
| `DirectNodeManager.cpp` | 两处 create() 传参 | 2 行 |
| `ViewComponentInstance.cpp` | 构造函数 if/else + shouldApplyLayoutRect 头部判断 | ~15 行 |
| `ScrollViewComponentInstance.cpp` | size>0 替换为 isDirectBinding() | 2 行 |
| **合计** | | **~30 行** |

### 4.8 验证要点

1. **非 DirectBinding 回归**：确认 View 为 CustomNode，`setLayoutRect` 被调用，布局结果与 RNOH 上游一致
2. **DirectBinding 不受影响**：确认 View 仍为 FlexNode，`calculateAndApplyLayout` 正常工作
3. **ScrollView DirectBinding**：确认 `isDirectBinding()` 正确返回 true，`onFinalizeUpdates` 跳过 `setLayoutRect`

## 五、相关文件

| 文件 | 说明 |
|------|------|
| `ComponentInstance.h` | Context 和成员变量定义（已修改 ✅） |
| `ComponentInstance.cpp` | 构造函数（已修改 ✅） |
| `ComponentInstanceFactory.h` | 工厂方法（已修改 ✅） |
| `DirectNodeManager.cpp` | DirectBinding 创建入口（已修改 ✅） |
| `ViewComponentInstance.cpp` | 节点类型选择核心逻辑（已修改 ✅） |
| `ViewComponentInstance.h` | `shouldApplyLayoutRect()` 声明（无需修改） |
| `ScrollViewComponentInstance.cpp` | `onFinalizeUpdates` setLayoutRect 保护（已修改 ✅） |
| `CppComponentInstance.h` | 基类 `onLayoutChanged()` 原始实现（无需修改） |
| `ComponentInstanceProvider.cpp` | 非 DirectBinding 创建入口（无需修改，使用默认值） |
| `docs/alignSelf-issue-analysis.md` | FlexNode-First 的原始需求分析 |

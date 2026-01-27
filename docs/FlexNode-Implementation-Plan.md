# FlexNode 实现方案详细文档

## 0. Direct Binding 架构概述

### 0.1 架构流程图

```
┌─────────────┐    ┌─────────┐    ┌─────────────┐    ┌───────────────────┐    ┌─────────────────┐
│   React     │───►│   JSI   │───►│  UIManager  │───►│ DirectNodeManager │───►│   ArkUI C-API   │
│ (JS Layer)  │    │         │    │             │    │                   │    │                 │
└─────────────┘    └─────────┘    └─────────────┘    └───────────────────┘    └─────────────────┘
                                                              │                        │
                                                              ▼                        ▼
                                                     ┌───────────────────┐    ┌─────────────────┐
                                                     │ ComponentInstance │    │  ArkUI Native   │
                                                     │    (C++ 层)       │    │   Layout Engine │
                                                     └───────────────────┘    └─────────────────┘
```

### 0.2 核心要点

**关键理解**：在 Direct Binding 架构中：

1. **不依赖 Yoga 进行布局测量**
   - React Native 的 Yoga 布局引擎不参与实际的布局计算
   - 布局完全由 ArkUI 原生布局引擎完成

2. **创建和插入流程**
   ```
   React 组件渲染
        ↓
   JSI 调用 UIManager
        ↓
   DirectNodeManager.pushCreate() / insertChild()
        ↓
   ComponentInstance.create() (创建 C++ 包装对象)
        ↓
   ArkUINode (如 CustomNode/FlexNode) 创建原生节点
        ↓
   insertChild() 将子节点插入父节点
        ↓
   ArkUI 原生布局引擎自动完成布局测量
   ```

3. **CustomNode 的布局行为**
   - CustomNode 底层使用 `ARKUI_NODE_CUSTOM`
   - 其行为类似于 ArkUI 的 Stack 组件（子节点层叠）
   - **不是通过 Yoga 计算位置再应用**，而是设置 ArkUI 属性让 ArkUI 原生引擎处理
   - 但 Stack 容器能力非常有限，大量 Flex 容器属性实际上不生效

4. **属性传递方式**
   ```cpp
   // DirectNodeManager::calculateAndApplyLayout
   // 设置 Flex 属性到 ArkUI 节点
   DirectNodeLayoutHelper::applyFlexItemPropertiesToNode(arkNode, *viewProps);
   DirectNodeLayoutHelper::applyFlexContainerPropertiesToNode(arkNode, *viewProps);
   ```

### 0.3 CustomNode 的能力边界（代码审计结果）

**重要：以下分析基于实际代码审计，而非假设。**

`applyFlexContainerPropertiesToNode` 在 CustomNode 上调用时，各属性的实际效果：

| 属性调用 | 实际设置的 ArkUI 属性 | 对 CustomNode 的效果 |
|---------|---------------------|---------------------|
| `setStackAlignment(stackAlign)` | `NODE_STACK_ALIGN_CONTENT` | **有效** — 这是 Stack 容器唯一有效的对齐方式 |
| `setJustifyContent(value)` | `NODE_COLUMN_JUSTIFY_CONTENT` | **无效** — 只对 ColumnNode 有效 |
| `setAlignItems(value)` | `NODE_COLUMN_ALIGN_ITEMS` | **无效** — 只对 ColumnNode 有效 |
| `setFlexDirection(value)` | `NODE_DIRECTION` | **无效** — 这是文本方向(LTR/RTL)，不是 Flex direction |
| `setFlexWrap(value)` | **空操作（只打日志）** | **无效** — 代码中明确注释需要 ARKUI_NODE_FLEX |

`applyFlexItemPropertiesToNode` 设置的子项属性：

| 属性调用 | 实际设置的 ArkUI 属性 | 对 CustomNode 子节点的效果 |
|---------|---------------------|--------------------------|
| `setFlexGrow(value)` | `NODE_FLEX_GROW` | **无效** — 父容器不是 Flex/Column/Row 时不生效 |
| `setFlexShrink(value)` | `NODE_FLEX_SHRINK` | **无效** — 同上 |
| `setFlexBasis(value)` | `NODE_FLEX_BASIS` | **无效** — 同上 |
| `setAlignSelf(value)` | `NODE_ALIGN_SELF` | **无效** — 同上 |

### 0.4 为什么需要 FlexNode

基于上述代码审计，CustomNode (Stack) 实际上只支持通过 `NODE_STACK_ALIGN_CONTENT` 做简单的 9 宫格对齐（如居中、左上角等），**不支持真正的 Flex 布局**。

| 场景 | CustomNode (Stack) | FlexNode |
|------|-------------------|----------|
| 子节点层叠 | ✓ 原生支持 | ✓ |
| 9宫格对齐（center, topStart等） | ✓ `NODE_STACK_ALIGN_CONTENT` | ✓ |
| **flexDirection** | **✗ 不支持** (`NODE_DIRECTION` 是文本方向) | **✓ 原生支持** |
| **justifyContent** | **△ 仅通过 stackAlign 近似** | **✓ 原生支持（含 space-between 等）** |
| **alignItems** | **△ 仅通过 stackAlign 近似** | **✓ 原生支持** |
| **flexWrap** | **✗ 不支持**（空操作） | **✓ 原生支持** |
| **flexGrow/flexShrink** | **✗ 不生效**（父容器不是 Flex） | **✓ 原生支持** |
| alignContent | ✗ | ✓ 原生支持 |

> △ 表示 `setStackAlignment` 只能将 `justifyContent` 和 `alignItems` 的简单组合（如 `center+center`、`flexEnd+flexStart`）映射为 Stack 的 9 个对齐位置之一，**无法支持** `space-between`、`space-around`、`space-evenly` 等复杂对齐。

**结论**：
- CustomNode 只适用于最简单的布局场景（子节点层叠 + 简单对齐）
- 任何涉及 **flexDirection: row**、**flexWrap**、**space-between** 等 Flex 布局的场景都需要 FlexNode
- 子节点的 `flexGrow`、`flexShrink`、`flexBasis` 也需要父容器是 FlexNode 才能生效

---

## 1. 背景与目标

### 1.1 当前问题
- `ViewComponentInstance` 使用 `CustomNode`（底层是 `ARKUI_NODE_CUSTOM`）
- `CustomNode` 的布局行为类似 Stack（子节点层叠）
- 代码中虽然调用了 `setFlexDirection`、`setJustifyContent`、`setAlignItems` 等，但实际设置的 ArkUI 属性对 CustomNode **不生效**（详见 0.3 节代码审计）
- `setFlexWrap` 甚至是空操作（只打日志）
- 唯一有效的容器布局属性是 `setStackAlignment`（`NODE_STACK_ALIGN_CONTENT`），只支持 9 宫格对齐
- 导致 React Native 的 Flex 布局（`flexDirection: 'row'`、`flexWrap: 'wrap'`、`justifyContent: 'space-between'` 等）无法正常工作

### 1.2 解决方案
- 新建 `FlexNode` 类，使用 `ARKUI_NODE_FLEX` 节点类型
- 修改 `ViewComponentInstance`，根据 props 动态选择使用 `FlexNode` 或 `CustomNode`

---

## 2. 文件结构

```
packages/tester/harmony/react_native_openharmony/src/main/cpp/
├── RNOH/arkui/
│   ├── FlexNode.h          # 新建
│   ├── FlexNode.cpp        # 新建
│   ├── CustomNode.h        # 已存在
│   ├── CustomNode.cpp      # 已存在
│   └── ColumnNode.h/cpp    # 参考实现
└── RNOHCorePackage/ComponentInstances/
    ├── ViewComponentInstance.h    # 需修改
    └── ViewComponentInstance.cpp  # 需修改
```

---

## 3. 详细实现步骤

### 步骤 1：创建 FlexNode.h

**文件路径**: `RNOH/arkui/FlexNode.h`

```cpp
/**
 * Copyright (c) 2024 Huawei Technologies Co., Ltd.
 * This source code is licensed under the MIT license.
 */

#pragma once

#include "ArkUINode.h"

namespace rnoh {

/**
 * @brief Delegate interface for handling FlexNode events.
 */
class FlexNodeDelegate {
 public:
  virtual ~FlexNodeDelegate() = default;
  virtual void onClick(){};
  virtual void onHoverIn(){};
  virtual void onHoverOut(){};
};

/**
 * @brief Flex container node that supports flexDirection, flexWrap, etc.
 *
 * Unlike CustomNode (which behaves like Stack), FlexNode uses ARKUI_NODE_FLEX
 * and properly supports all Flex layout properties including wrap.
 */
class FlexNode : public ArkUINode {
 protected:
  FlexNodeDelegate* m_flexNodeDelegate;

 public:
  explicit FlexNode(const ArkUINode::Context::Shared& context = nullptr);
  ~FlexNode() override;

  // Disable copy/move
  FlexNode(const FlexNode& other) = delete;
  FlexNode& operator=(const FlexNode& other) = delete;
  FlexNode(FlexNode&& other) = delete;
  FlexNode& operator=(FlexNode&& other) = delete;

  // Child management
  void insertChild(ArkUINode& child, std::size_t index);
  void addChild(ArkUINode& child);
  void removeChild(ArkUINode& child);

  // Event handling
  void onNodeEvent(ArkUI_NodeEventType eventType, EventArgs& eventArgs) override;
  void onClick();

  // Delegate
  void setFlexNodeDelegate(FlexNodeDelegate* delegate);

  // Flex-specific properties (inherited from ArkUINode but listed for clarity)
  // - setFlexDirection(int32_t)
  // - setFlexWrap(int32_t)
  // - setJustifyContent(int32_t)
  // - setAlignItems(int32_t)
  // - setAlignContent(int32_t)

  // Focus
  FlexNode& setFocusable(bool focusable);
};

} // namespace rnoh
```

### 步骤 2：创建 FlexNode.cpp

**文件路径**: `RNOH/arkui/FlexNode.cpp`

```cpp
/**
 * Copyright (c) 2024 Huawei Technologies Co., Ltd.
 * This source code is licensed under the MIT license.
 */

#include "FlexNode.h"

#include <glog/logging.h>
#include "NativeNodeApi.h"

namespace rnoh {

FlexNode::FlexNode(const ArkUINode::Context::Shared& context)
    : ArkUINode(context, ArkUI_NodeType::ARKUI_NODE_FLEX),
      m_flexNodeDelegate(nullptr) {
  LOG(INFO) << "[FlexNode] Constructor called, handle="
            << reinterpret_cast<uintptr_t>(m_nodeHandle);

#ifdef ALL_CONTAINERS_CLICKABLE
  registerNodeEvent(NODE_ON_CLICK);
#endif
  registerNodeEvent(NODE_ON_HOVER);

  // Set default z-index to prevent focus issues
  ArkUI_NumberValue zIndexValue[] = {{.i32 = 0}};
  ArkUI_AttributeItem zIndexItem = {.value = zIndexValue, .size = 1};
  m_nodeApi->setAttribute(m_nodeHandle, NODE_Z_INDEX, &zIndexItem);
}

FlexNode::~FlexNode() {
  unregisterNodeEvent(NODE_ON_CLICK);
  unregisterNodeEvent(NODE_ON_HOVER);
  NativeNodeApi::getInstance()->removeAllChildren(m_nodeHandle);
}

void FlexNode::insertChild(ArkUINode& child, std::size_t index) {
  m_nodeApi->insertChildAt(
      m_nodeHandle, child.getArkUINodeHandle(), static_cast<int32_t>(index));
}

void FlexNode::addChild(ArkUINode& child) {
  m_nodeApi->addChild(m_nodeHandle, child.getArkUINodeHandle());
}

void FlexNode::removeChild(ArkUINode& child) {
  if (child.isFocused()) {
    child.setFocusStatus(0);
  }
  maybeThrow(NativeNodeApi::getInstance()->removeChild(
      m_nodeHandle, child.getArkUINodeHandle()));
}

void FlexNode::setFlexNodeDelegate(FlexNodeDelegate* delegate) {
  m_flexNodeDelegate = delegate;
}

void FlexNode::onNodeEvent(
    ArkUI_NodeEventType eventType,
    EventArgs& eventArgs) {
  ArkUINode::onNodeEvent(eventType, eventArgs);

  if (eventType == ArkUI_NodeEventType::NODE_ON_CLICK &&
      eventArgs[3].i32 != UI_INPUT_EVENT_SOURCE_TYPE_TOUCH_SCREEN &&
      eventArgs[3].i32 != UI_INPUT_EVENT_SOURCE_TYPE_MOUSE) {
    onClick();
  }

  if (eventType == ArkUI_NodeEventType::NODE_ON_HOVER) {
    if (m_flexNodeDelegate != nullptr) {
      if (eventArgs[0].i32 != 0) {
        m_flexNodeDelegate->onHoverIn();
      } else {
        m_flexNodeDelegate->onHoverOut();
      }
    }
  }
}

void FlexNode::onClick() {
  if (m_flexNodeDelegate != nullptr) {
    m_flexNodeDelegate->onClick();
  }
}

FlexNode& FlexNode::setFocusable(bool focusable) {
#ifndef ALL_CONTAINERS_CLICKABLE
  if (focusable) {
    registerNodeEvent(NODE_ON_CLICK);
  } else {
    unregisterNodeEvent(NODE_ON_CLICK);
  }
#endif
  int32_t focusableValue = focusable;
  ArkUI_NumberValue preparedFocusable[] = {{.i32 = focusableValue}};
  ArkUI_AttributeItem focusItem = {
      preparedFocusable, sizeof(preparedFocusable) / sizeof(ArkUI_NumberValue)};
  m_nodeApi->setAttribute(m_nodeHandle, NODE_FOCUSABLE, &focusItem);
  return *this;
}

} // namespace rnoh
```

### 步骤 3：修改 ViewComponentInstance.h

**文件路径**: `RNOHCorePackage/ComponentInstances/ViewComponentInstance.h`

**修改内容**:

```cpp
#pragma once
#include <react/renderer/components/view/ViewShadowNode.h>
#include "RNOH/CppComponentInstance.h"
#include "RNOH/arkui/CustomNode.h"
#include "RNOH/arkui/FlexNode.h"    // 新增

namespace rnoh {

// 统一的委托接口，同时支持 CustomNode 和 FlexNode
class ViewNodeDelegate : public CustomNodeDelegate, public FlexNodeDelegate {
 public:
  virtual ~ViewNodeDelegate() = default;
};

class ViewComponentInstance
    : public CppComponentInstance<facebook::react::ViewShadowNode>,
      public ViewNodeDelegate {   // 改为继承 ViewNodeDelegate
 private:
  facebook::react::Size m_contentSize;

  // 使用 variant 或 union 来持有不同类型的节点
  // 方案1：使用指针 + 标志位
  bool m_useFlexNode = false;
  std::unique_ptr<CustomNode> m_customNode;
  std::unique_ptr<FlexNode> m_flexNode;

  // 辅助方法：获取当前使用的节点
  ArkUINode& getCurrentNode();

  std::unordered_map<facebook::react::Tag, bool> m_childrenClippedState;
  facebook::react::Point m_previousOffset;
  bool m_isJSResponder = false;

  bool isViewClipped(...);
  void setIsJSResponder(bool isJSResponder) override;

  // 判断是否需要使用 FlexNode
  static bool shouldUseFlexNode(const facebook::react::ViewProps& props);

 public:
  ViewComponentInstance(Context context);

  // 新增：根据 props 初始化节点类型
  void initializeNode(const facebook::react::ViewProps* props);

  void onChildInserted(...) override;
  void onChildRemoved(...) override;
  void onPropsChanged(SharedConcreteProps const& props) override;

  // ... 其他方法保持不变

  ArkUINode& getLocalRootArkUINode() override;  // 返回类型改为 ArkUINode&
};
} // namespace rnoh
```

### 步骤 4：修改 ViewComponentInstance.cpp

**文件路径**: `RNOHCorePackage/ComponentInstances/ViewComponentInstance.cpp`

**关键修改**:

```cpp
#include "ViewComponentInstance.h"
#include "conversions.h"
#include <glog/logging.h>

namespace rnoh {

// 判断是否需要使用 FlexNode
bool ViewComponentInstance::shouldUseFlexNode(
    const facebook::react::ViewProps& props) {
  const auto& yogaStyle = props.yogaStyle;
  auto flexWrap = yogaStyle.flexWrap();

  // 如果设置了 flexWrap，必须使用 FlexNode
  if (flexWrap == facebook::yoga::Wrap::Wrap ||
      flexWrap == facebook::yoga::Wrap::WrapReverse) {
    return true;
  }

  // 可以根据需要添加更多条件
  // 例如：如果 flexDirection 是 row 且有多个子节点

  return false;
}

ViewComponentInstance::ViewComponentInstance(Context context)
    : CppComponentInstance(std::move(context)) {
  // 默认创建 CustomNode，稍后可能在 onPropsChanged 中切换
  m_customNode = std::make_unique<CustomNode>(m_arkUINodeCtx);
  m_customNode->setCustomNodeDelegate(this);
  m_useFlexNode = false;

  LOG(INFO) << "[ViewComponentInstance] Constructor, tag=" << getTag()
            << ", using CustomNode (default)";
}

void ViewComponentInstance::initializeNode(
    const facebook::react::ViewProps* props) {
  if (!props) return;

  bool needFlexNode = shouldUseFlexNode(*props);

  if (needFlexNode && !m_useFlexNode) {
    // 切换到 FlexNode
    LOG(INFO) << "[ViewComponentInstance] Switching to FlexNode, tag=" << getTag();

    m_flexNode = std::make_unique<FlexNode>(m_arkUINodeCtx);
    m_flexNode->setFlexNodeDelegate(this);
    m_customNode.reset();
    m_useFlexNode = true;
  } else if (!needFlexNode && m_useFlexNode) {
    // 切换回 CustomNode
    LOG(INFO) << "[ViewComponentInstance] Switching to CustomNode, tag=" << getTag();

    m_customNode = std::make_unique<CustomNode>(m_arkUINodeCtx);
    m_customNode->setCustomNodeDelegate(this);
    m_flexNode.reset();
    m_useFlexNode = false;
  }
}

ArkUINode& ViewComponentInstance::getCurrentNode() {
  if (m_useFlexNode && m_flexNode) {
    return *m_flexNode;
  }
  return *m_customNode;
}

ArkUINode& ViewComponentInstance::getLocalRootArkUINode() {
  return getCurrentNode();
}

void ViewComponentInstance::onChildInserted(
    ComponentInstance::Shared const& childComponentInstance,
    std::size_t index) {
  CppComponentInstance::onChildInserted(childComponentInstance, index);
  if (m_props->removeClippedSubviews && !m_parent.expired()) {
    return;
  }

  if (m_useFlexNode && m_flexNode) {
    m_flexNode->insertChild(
        childComponentInstance->getLocalRootArkUINode(), index);
  } else if (m_customNode) {
    m_customNode->insertChild(
        childComponentInstance->getLocalRootArkUINode(), index);
  }
}

void ViewComponentInstance::onChildRemoved(
    ComponentInstance::Shared const& childComponentInstance) {
  CppComponentInstance::onChildRemoved(childComponentInstance);
  m_childrenClippedState.erase(childComponentInstance->getTag());

  if (m_useFlexNode && m_flexNode) {
    m_flexNode->removeChild(childComponentInstance->getLocalRootArkUINode());
  } else if (m_customNode) {
    m_customNode->removeChild(childComponentInstance->getLocalRootArkUINode());
  }
}

void ViewComponentInstance::onPropsChanged(SharedConcreteProps const& props) {
  // 在应用 props 之前，检查是否需要切换节点类型
  // 注意：首次调用时可能需要初始化
  initializeNode(props.get());

  CppComponentInstance::onPropsChanged(props);

  // ... 其余逻辑保持不变，但需要使用 getCurrentNode()

  if (props->accessible) {
    if (m_useFlexNode && m_flexNode) {
      m_flexNode->setFocusable(props->accessible);
    } else if (m_customNode) {
      m_customNode->setFocusable(props->accessible);
    }
  }
}

// ... 其他方法类似修改，使用 getCurrentNode() 或条件判断
} // namespace rnoh
```

---

## 4. 构建配置

### 4.1 更新 CMakeLists.txt

在 `RNOH/arkui/CMakeLists.txt` 或相关构建文件中添加：

```cmake
set(ARKUI_SOURCES
    # ... 已有文件
    FlexNode.cpp
)
```

### 4.2 更新头文件包含

确保 `FlexNode.h` 被正确包含到构建系统中。

---

## 5. 测试验证

### 5.1 测试用例 1：基本 Flex Wrap

```tsx
// App.tsx
<View style={{ flexDirection: 'row', flexWrap: 'wrap' }}>
  {[...Array(20)].map((_, i) => (
    <View key={i} style={{ width: 100, height: 100, margin: 5, backgroundColor: 'red' }} />
  ))}
</View>
```

**预期结果**：20 个红色方块从左到右排列，自动换行

### 5.2 测试用例 2：不带 Wrap 的普通 View

```tsx
<View style={{ flex: 1, justifyContent: 'center', alignItems: 'center' }}>
  <View style={{ width: 200, height: 200, backgroundColor: 'red' }} />
</View>
```

**预期结果**：仍使用 CustomNode，红色方块居中显示

### 5.3 日志验证

```
[ViewComponentInstance] Constructor, tag=2, using CustomNode (default)
[ViewComponentInstance] Switching to FlexNode, tag=2  # 如果有 flexWrap
[FlexNode] Constructor called, handle=xxx
```

---

## 6. 风险与注意事项

### 6.1 节点类型切换的时机
- 当前实现在 `onPropsChanged` 时切换节点类型
- 如果子节点已经挂载，切换会导致问题
- 建议：首次 `onPropsChanged` 时确定节点类型，之后不再切换

### 6.2 性能考虑
- 使用 `unique_ptr` 确保只持有一个节点实例
- 避免频繁切换节点类型

### 6.3 兼容性
- `ARKUI_NODE_FLEX` 需要确认鸿蒙 SDK 版本支持
- 如果不支持，需要回退到其他方案

### 6.4 返回类型变更
- `getLocalRootArkUINode()` 返回类型从 `CustomNode&` 改为 `ArkUINode&`
- 需要检查所有调用处是否兼容

---

## 7. 节点类型选择策略详细说明

### 7.1 可用节点类型概览

| 节点类型 | ArkUI 底层类型 | 布局行为 | 主要用途 |
|---------|---------------|---------|---------|
| `CustomNode` | `ARKUI_NODE_CUSTOM` | Stack 层叠布局 | 通用容器，子节点层叠 |
| `StackNode` | `ARKUI_NODE_STACK` | Stack 层叠布局 | 根节点容器 |
| `FlexNode` | `ARKUI_NODE_FLEX` | Flex 弹性布局 | 需要 flexWrap 的容器 |
| `ColumnNode` | `ARKUI_NODE_COLUMN` | 垂直线性布局 | 纯垂直排列 |
| `RowNode`* | `ARKUI_NODE_ROW` | 水平线性布局 | 纯水平排列 |

> *注：RowNode 当前未实现，如需要可参考 ColumnNode 实现

### 7.2 节点选择决策树

```
开始
  │
  ▼
是否仅需子节点层叠 + 简单对齐（center, topStart 等）？
  │
  ├─ 是 ──► 使用 CustomNode (ARKUI_NODE_CUSTOM)
  │         CustomNode 的 Stack 行为可以满足
  │
  └─ 否（需要 Flex 布局功能）
      │
      ▼
    使用 FlexNode (ARKUI_NODE_FLEX)
    支持完整的 Flex 布局：
    - flexDirection（row/column/reverse）
    - flexWrap（wrap/wrap-reverse）
    - justifyContent（含 space-between 等）
    - alignItems / alignContent
    - 子节点的 flexGrow / flexShrink / flexBasis
```

**判断"需要 Flex 布局功能"的条件**（满足任一即需要 FlexNode）：
- `flexWrap` 不为 `nowrap`
- `flexDirection` 不为默认的 `column`（如 `row`）
- `justifyContent` 为 `space-between`、`space-around`、`space-evenly`
- 子节点使用了 `flexGrow`、`flexShrink`、`flexBasis`
- 需要 `alignContent`（多行对齐）

### 7.3 详细选择条件

#### 7.3.1 必须使用 FlexNode 的情况

```cpp
bool shouldUseFlexNode(const facebook::react::ViewProps& props) {
  const auto& yogaStyle = props.yogaStyle;

  // 条件1：设置了 flexWrap: 'wrap' 或 'wrap-reverse'
  auto flexWrap = yogaStyle.flexWrap();
  if (flexWrap == facebook::yoga::Wrap::Wrap ||
      flexWrap == facebook::yoga::Wrap::WrapReverse) {
    return true;
  }

  // 条件2：flexDirection 不是默认的 column
  // CustomNode (Stack) 的 setFlexDirection 实际设置的是 NODE_DIRECTION（文本方向），
  // 不是 flex direction，所以 row/row-reverse/column-reverse 都需要 FlexNode
  auto flexDirection = yogaStyle.flexDirection();
  if (flexDirection != facebook::yoga::FlexDirection::Column) {
    return true;
  }

  // 条件3：justifyContent 为 space-between/space-around/space-evenly
  // Stack 的 NODE_STACK_ALIGN_CONTENT 只支持 9 宫格对齐，不支持间距分配
  auto justifyContent = yogaStyle.justifyContent();
  if (justifyContent == facebook::yoga::Justify::SpaceBetween ||
      justifyContent == facebook::yoga::Justify::SpaceAround ||
      justifyContent == facebook::yoga::Justify::SpaceEvenly) {
    return true;
  }

  // 条件4：子节点使用了 flexGrow/flexShrink/flexBasis
  // 这些子项属性只有在父容器是 Flex/Column/Row 时才生效
  // 注意：这个检查需要在子节点层面进行，这里仅示意
  // 实际实现中可能需要更保守的策略（见下文讨论）

  return false;
}
```

**解释**：
- `flexWrap` — CustomNode 的 `setFlexWrap` 是空操作，完全不支持
- `flexDirection: row` — `setFlexDirection` 实际设置的是 `NODE_DIRECTION`（文本方向 LTR/RTL），不是布局方向
- `justifyContent: space-between` — `setStackAlignment` 只支持 9 个固定对齐位（如 center、topStart），不支持间距分配
- `flexGrow/flexShrink` — `NODE_FLEX_GROW/NODE_FLEX_SHRINK` 需要父容器是 Flex/Column/Row 类型才生效

#### 7.3.2 可以使用 CustomNode 的情况

CustomNode (Stack) 唯一有效的容器布局能力是 `NODE_STACK_ALIGN_CONTENT`（9 宫格对齐）。

以下场景 CustomNode 能够正确工作：

| 场景 | Stack 对齐值 | 效果 |
|-----|------------|------|
| 默认（column + flexStart + stretch） | `ARKUI_ALIGNMENT_TOP_START` | 子节点从左上角开始层叠 |
| `justifyContent: 'center'` + `alignItems: 'center'` | `ARKUI_ALIGNMENT_CENTER` | 子节点居中层叠 |
| `justifyContent: 'flexEnd'` + `alignItems: 'flexEnd'` | `ARKUI_ALIGNMENT_BOTTOM_END` | 子节点右下角层叠 |
| 子节点有明确的 `width`/`height` + 绝对位置 | N/A | 通过 `setPosition`/`setSize` 精确定位 |

**关键限制**：
- Stack 中子节点是层叠的，**不是排列的**。即使 `justifyContent: 'center'`，多个子节点也会在同一位置叠在一起
- 没有 flex direction 的概念 — 子节点不会沿主轴排列
- `flexGrow`/`flexShrink` 对子节点不生效 — 子节点不会按比例分配空间

**因此 CustomNode 实际只适用于**：
1. 只有一个子节点的简单对齐
2. 所有子节点都有明确位置和尺寸的绝对定位场景
3. 子节点层叠（如背景 + 前景 overlapping）

#### 7.3.3 保守策略 vs 激进策略

在实际实现中，`shouldUseFlexNode` 的判断粒度有两种选择：

**保守策略（推荐）：绝大多数 View 都使用 FlexNode**
```cpp
bool shouldUseFlexNode(const facebook::react::ViewProps& props) {
  // 只有最简单的场景使用 CustomNode
  // 其他情况全部使用 FlexNode
  const auto& yogaStyle = props.yogaStyle;

  bool isDefaultColumn = (yogaStyle.flexDirection() == FlexDirection::Column);
  bool isDefaultJustify = (yogaStyle.justifyContent() == Justify::FlexStart);
  bool isDefaultAlign = (yogaStyle.alignItems() == Align::Stretch);
  bool isNoWrap = (yogaStyle.flexWrap() == Wrap::NoWrap);

  // 所有布局属性都是默认值时，使用 CustomNode（Stack 行为足够）
  if (isDefaultColumn && isDefaultJustify && isDefaultAlign && isNoWrap) {
    return false;  // 使用 CustomNode
  }

  return true;  // 其他情况使用 FlexNode
}
```

**激进策略：全部使用 FlexNode**
```cpp
bool shouldUseFlexNode(const facebook::react::ViewProps& props) {
  return true;  // 所有 View 都使用 FlexNode
}
```

> 激进策略更简单，但需要验证 FlexNode 在所有场景下的兼容性（如子节点层叠行为）。

#### 7.3.4 使用 ColumnNode/RowNode 的考虑

**优点**：
- 原生线性布局，性能可能更好
- 代码语义更清晰

**缺点**：
- 功能有限，不支持复杂的 Flex 属性
- 需要根据 `flexDirection` 动态选择节点类型

**当前建议**：暂不使用，统一使用 CustomNode + ArkUI 原生布局

### 7.4 各节点类型的属性支持对比（基于代码审计）

| 属性 | CustomNode | FlexNode | StackNode | ColumnNode |
|-----|-----------|----------|-----------|------------|
| `flexDirection` | **✗** (`NODE_DIRECTION` 是文本方向) | ✓ | **✗** | N/A (固定Column) |
| `flexWrap` | **✗** (空操作) | ✓ | **✗** | **✗** |
| `justifyContent` | **△** (仅通过 stackAlign 近似) | ✓ | **△** | ✓ (`NODE_COLUMN_JUSTIFY_CONTENT`) |
| `alignItems` | **△** (仅通过 stackAlign 近似) | ✓ | **△** | ✓ (`NODE_COLUMN_ALIGN_ITEMS`) |
| `alignContent` | ✗ | ✓ | ✗ | ✗ |
| `stackAlign` (9宫格) | ✓ | ✗ | ✓ | ✗ |
| 子节点 `flexGrow` | **✗** (父非Flex无效) | ✓ | **✗** | ✓ |
| 子节点 `flexShrink` | **✗** (父非Flex无效) | ✓ | **✗** | ✓ |
| 子节点 `flexBasis` | **✗** (父非Flex无效) | ✓ | **✗** | ✓ |
| 子节点 `alignSelf` | **✗** (父非Flex无效) | ✓ | **✗** | ✓ |

> △ `stackAlign` 只支持将 `justifyContent` + `alignItems` 映射为 9 个对齐位置之一（topStart, center, bottomEnd 等），不支持 space-between/space-around/space-evenly
>
> **✗** 表示代码中有调用但实际对该节点类型不生效

### 7.5 实现示例：节点选择函数

```cpp
enum class NodeType {
  Custom,
  Flex,
  Stack,
  Column,
  Row
};

/**
 * @brief 根据 props 决定使用哪种节点类型
 *
 * @param props View 的属性
 * @param isRootNode 是否为根节点
 * @return NodeType 推荐使用的节点类型
 *
 * 判断依据（基于代码审计结果）：
 * - CustomNode (Stack) 只支持 NODE_STACK_ALIGN_CONTENT（9宫格对齐）
 * - setFlexDirection 实际设置的是 NODE_DIRECTION（文本方向），对 Stack 无效
 * - setJustifyContent 设置 NODE_COLUMN_JUSTIFY_CONTENT，对 Stack 无效
 * - setFlexWrap 是空操作
 * - flexGrow/flexShrink/flexBasis 需要父容器是 Flex 类型才生效
 *
 * 因此只有所有布局属性都是默认值时，CustomNode 才能正确工作
 */
NodeType determineNodeType(
    const facebook::react::ViewProps& props,
    bool isRootNode = false) {

  // 1. 根节点使用 StackNode
  if (isRootNode) {
    return NodeType::Stack;
  }

  const auto& yogaStyle = props.yogaStyle;

  // 2. 检查是否所有容器布局属性都是默认值
  bool isDefaultDirection = (yogaStyle.flexDirection() == FlexDirection::Column);
  bool isDefaultJustify = (yogaStyle.justifyContent() == Justify::FlexStart);
  bool isDefaultAlign = (yogaStyle.alignItems() == Align::Stretch);
  bool isNoWrap = (yogaStyle.flexWrap() == Wrap::NoWrap);

  // 3. 只有全部是默认值时，CustomNode 的 Stack 行为就足够了
  if (isDefaultDirection && isDefaultJustify && isDefaultAlign && isNoWrap) {
    return NodeType::Custom;
  }

  // 4. 其他情况使用 FlexNode
  return NodeType::Flex;
}
```

### 7.6 节点切换的注意事项

1. **避免运行时切换**
   - 节点类型应在首次 `onPropsChanged` 时确定
   - 运行时切换会导致子节点丢失
   - 如果确实需要切换，需要重新挂载所有子节点

2. **性能考虑**
   - 每个节点类型的实例化成本不同
   - FlexNode 支持完整的 Flex 布局，CustomNode 只支持 Stack 层叠
   - 但 FlexNode 需要验证在"子节点层叠"场景下是否兼容

3. **兼容性**
   - 确保目标 OpenHarmony SDK 版本支持所选节点类型
   - `ARKUI_NODE_FLEX` 在较新的 SDK 版本中可用

### 7.7 快速决策参考表

| 条件 | 节点类型 | 说明 |
|-----|---------|------|
| `flexWrap: 'wrap'` 或 `'wrap-reverse'` | **FlexNode** | `setFlexWrap` 在 CustomNode 上是空操作 |
| `flexDirection: 'row'` 或任何非 column | **FlexNode** | `setFlexDirection` 实际设置的是文本方向 |
| `justifyContent: 'space-between/around/evenly'` | **FlexNode** | Stack 只支持 9 宫格对齐 |
| 子节点使用 `flexGrow`/`flexShrink` | **FlexNode** | 这些属性需要父容器是 Flex 类型 |
| 根节点 | StackNode | 作为整个视图树的根容器 |
| 所有布局属性都是默认值 | CustomNode | Stack 的层叠行为足够 |

**一句话总结**：除非所有 Flex 布局属性都是默认值（`column + flexStart + stretch + nowrap`），否则应使用 FlexNode。

---

## 8. Flex 属性与节点选择的关系矩阵

### 8.1 完整参数影响分析

下表详细说明了每个 React Native Flex 属性如何影响节点选择和布局实现：

| 属性 | 可能的值 | 是否影响节点选择 | CustomNode 实际效果 | FlexNode 效果 |
|-----|---------|----------------|-------------------|---------------|
| `flexDirection` | `column`, `row`, `column-reverse`, `row-reverse` | **是** (非 column 需要 FlexNode) | **✗ 无效** (`NODE_DIRECTION` 是文本方向) | ✓ 原生支持 |
| `flexWrap` | `nowrap`, `wrap`, `wrap-reverse` | **是** (非 nowrap 需要 FlexNode) | **✗ 空操作** | ✓ 原生支持 |
| `justifyContent` | `flex-start`, `flex-end`, `center`, `space-between`, `space-around`, `space-evenly` | **是** (space-* 需要 FlexNode) | **△** stackAlign 近似简单值 | ✓ 原生支持 |
| `alignItems` | `flex-start`, `flex-end`, `center`, `stretch`, `baseline` | **否** (stackAlign 可近似) | **△** stackAlign 近似简单值 | ✓ 原生支持 |
| `alignContent` | `flex-start`, `flex-end`, `center`, `stretch`, `space-between`, `space-around` | 仅在 wrap 时相关 | ✗ | ✓ 原生支持 |
| `flex` | number | 否 | 设置百分比尺寸 | ✓ 原生支持 |
| `flexGrow` | number | **是** (需要父是 FlexNode) | **✗ 不生效** | ✓ 原生支持 |
| `flexShrink` | number | **是** (需要父是 FlexNode) | **✗ 不生效** | ✓ 原生支持 |
| `flexBasis` | number / `auto` | **是** (需要父是 FlexNode) | **✗ 不生效** | ✓ 原生支持 |
| `alignSelf` | `auto`, `flex-start`, `flex-end`, `center`, `stretch`, `baseline` | **是** (需要父是 FlexNode) | **✗ 不生效** | ✓ 原生支持 |

> △ stackAlign 的近似：将 `justifyContent` + `alignItems` 组合映射为 9 个固定位置（topStart/center/bottomEnd 等），仅支持 `flexStart/center/flexEnd` 的组合

### 8.2 属性组合场景分析

#### 场景 1：简单居中布局（单个子节点）
```tsx
<View style={{ flex: 1, justifyContent: 'center', alignItems: 'center' }}>
  <Text>Hello</Text>
</View>
```
- **节点选择**：CustomNode（可选 FlexNode）
- **原因**：只有一个子节点居中，`stackAlign = ARKUI_ALIGNMENT_CENTER` 能正确工作
- **处理方式**：`setStackAlignment(4)` → `ARKUI_ALIGNMENT_CENTER`
- **注意**：如果有多个子节点，它们会叠在同一位置！

#### 场景 2：水平排列
```tsx
<View style={{ flexDirection: 'row', justifyContent: 'space-between' }}>
  <View style={{ width: 50 }} />
  <View style={{ width: 50 }} />
  <View style={{ width: 50 }} />
</View>
```
- **节点选择**：**FlexNode**
- **原因**：`flexDirection: 'row'` + `justifyContent: 'space-between'`，CustomNode 完全无法处理
- **CustomNode 的实际效果**：3 个子节点叠在一起，不会水平排列
- **FlexNode 的效果**：3 个子节点水平排列，两端对齐

#### 场景 3：自动换行网格
```tsx
<View style={{ flexDirection: 'row', flexWrap: 'wrap' }}>
  {items.map(item => (
    <View key={item.id} style={{ width: 100, height: 100 }} />
  ))}
</View>
```
- **节点选择**：**FlexNode**
- **原因**：`flexWrap: 'wrap'` + `flexDirection: 'row'`
- **处理方式**：FlexNode 原生支持换行

#### 场景 4：子节点弹性分配
```tsx
<View style={{ flex: 1 }}>
  <View style={{ flexGrow: 1, backgroundColor: 'red' }} />
  <View style={{ flexGrow: 2, backgroundColor: 'blue' }} />
</View>
```
- **节点选择**：**FlexNode**
- **原因**：子节点的 `flexGrow` 需要父容器是 Flex 类型才生效
- **CustomNode 的实际效果**：两个子节点各自 0 高度（没有内容时），叠在一起
- **FlexNode 的效果**：红色占 1/3 高度，蓝色占 2/3 高度

#### 场景 5：简单层叠（背景 + 前景）
```tsx
<View style={{ width: 200, height: 200 }}>
  <Image source={bgImage} style={{ position: 'absolute', width: '100%', height: '100%' }} />
  <Text>前景文字</Text>
</View>
```
- **节点选择**：CustomNode
- **原因**：子节点层叠，正是 Stack 的本职行为
- **处理方式**：CustomNode 天然支持

### 8.3 节点选择伪代码（完整版）

```cpp
/**
 * @brief 完整的节点类型选择逻辑
 *
 * 决策依据（基于代码审计结果）：
 *
 * CustomNode (ARKUI_NODE_CUSTOM / Stack) 的实际能力非常有限：
 * - 唯一有效的容器布局属性是 NODE_STACK_ALIGN_CONTENT（9宫格对齐）
 * - setFlexDirection → 实际设置 NODE_DIRECTION（文本方向），对 Stack 无效
 * - setJustifyContent → 设置 NODE_COLUMN_JUSTIFY_CONTENT，对 Stack 无效
 * - setAlignItems → 设置 NODE_COLUMN_ALIGN_ITEMS，对 Stack 无效
 * - setFlexWrap → 空操作（只打日志）
 * - 子节点的 flexGrow/flexShrink/flexBasis/alignSelf 需要父容器是 Flex 类型
 *
 * 因此：只有所有布局属性都是默认值时，CustomNode 才能正确工作
 */
NodeType selectNodeType(
    const facebook::react::ViewProps& props,
    bool isRootNode = false) {

  // === 根节点 ===
  if (isRootNode) {
    LOG(INFO) << "selectNodeType: root node → StackNode";
    return NodeType::Stack;
  }

  const auto& yogaStyle = props.yogaStyle;

  // === 检查是否需要 Flex 布局能力 ===

  // 1. flexWrap: CustomNode 的 setFlexWrap 是空操作
  auto flexWrap = yogaStyle.flexWrap();
  if (flexWrap != facebook::yoga::Wrap::NoWrap) {
    LOG(INFO) << "selectNodeType: flexWrap → FlexNode";
    return NodeType::Flex;
  }

  // 2. flexDirection: CustomNode 的 setFlexDirection 实际设置的是文本方向
  auto flexDirection = yogaStyle.flexDirection();
  if (flexDirection != facebook::yoga::FlexDirection::Column) {
    LOG(INFO) << "selectNodeType: flexDirection="
              << static_cast<int>(flexDirection) << " → FlexNode";
    return NodeType::Flex;
  }

  // 3. justifyContent: space-between/around/evenly 无法通过 stackAlign 近似
  auto justifyContent = yogaStyle.justifyContent();
  if (justifyContent == facebook::yoga::Justify::SpaceBetween ||
      justifyContent == facebook::yoga::Justify::SpaceAround ||
      justifyContent == facebook::yoga::Justify::SpaceEvenly) {
    LOG(INFO) << "selectNodeType: justifyContent=space-* → FlexNode";
    return NodeType::Flex;
  }

  // 4. 非默认的 justifyContent/alignItems 组合
  //    虽然 stackAlign 可以近似 center/flexEnd，但多个子节点时
  //    Stack 会将它们叠在一起而不是排列
  //    保守起见，只要不是默认值就使用 FlexNode
  auto alignItems = yogaStyle.alignItems();
  if (justifyContent != facebook::yoga::Justify::FlexStart ||
      (alignItems != facebook::yoga::Align::Stretch &&
       alignItems != facebook::yoga::Align::Auto)) {
    LOG(INFO) << "selectNodeType: non-default justify/align → FlexNode";
    return NodeType::Flex;
  }

  // === 默认：使用 CustomNode ===
  LOG(INFO) << "selectNodeType: default layout → CustomNode";
  return NodeType::Custom;
}
```

### 8.4 ArkUI 节点属性映射表（代码审计结果）

以下表格说明 React Native Flex 属性在当前代码中实际映射到的 ArkUI 属性：

| React Native 属性 | ArkUINode 方法 | 实际设置的 ArkUI 属性 | 对 CustomNode 有效？ | 对 FlexNode 有效？ |
|------------------|---------------|---------------------|--------------------|--------------------|
| `flexDirection` | `setFlexDirection()` | `NODE_DIRECTION` (文本方向!) | **✗** | 需要改为 `NODE_FLEX_OPTION` |
| `flexWrap` | `setFlexWrap()` | **无**（空操作） | **✗** | 需要改为 `NODE_FLEX_OPTION` |
| `justifyContent` | `setJustifyContent()` | `NODE_COLUMN_JUSTIFY_CONTENT` | **✗** (仅 Column) | 需要改为 `NODE_FLEX_OPTION` |
| `alignItems` | `setAlignItems()` | `NODE_COLUMN_ALIGN_ITEMS` | **✗** (仅 Column) | 需要改为 `NODE_FLEX_OPTION` |
| `alignContent` | `setAlignContent()` | `NODE_FLEX_OPTION` (1个参数) | **✗** | △ 参数不完整 |
| (组合对齐) | `setStackAlignment()` | `NODE_STACK_ALIGN_CONTENT` | **✓** | ✗ |
| `flexGrow` | `setFlexGrow()` | `NODE_FLEX_GROW` | ✗ (需父为Flex) | ✓ |
| `flexShrink` | `setFlexShrink()` | `NODE_FLEX_SHRINK` | ✗ (需父为Flex) | ✓ |
| `flexBasis` | `setFlexBasis()` | `NODE_FLEX_BASIS` | ✗ (需父为Flex) | ✓ |
| `alignSelf` | `setAlignSelf()` | `NODE_ALIGN_SELF` | ✗ (需父为Flex) | ✓ |

> **重要发现**：`FlexNode` 要正常工作，`setFlexDirection`、`setFlexWrap`、`setJustifyContent`、`setAlignItems` 等方法需要为 FlexNode 重写实现，使用 `NODE_FLEX_OPTION` 代替当前错误的属性。当前基类 `ArkUINode` 中的实现对 FlexNode 同样是错误的。

---

## 9. 替代方案

如果 `ARKUI_NODE_FLEX` 不可用或有问题，可考虑：

### 方案 A：回退到 ShadowTree 布局
- 恢复传统 RN 架构：使用 MountingManagerCAPI 处理 Mutation
- 从 ShadowTree 获取 Yoga 计算的 LayoutMetrics
- 直接设置每个节点的绝对位置（`setLayoutRect`）
- **优点**：完全兼容所有 Flex 属性（包括 wrap）
- **缺点**：失去 Direct Binding 的性能优势

### 方案 B：使用 Row + Column 组合
- 根据 `flexDirection` 选择 `ARKUI_NODE_ROW` 或 `ARKUI_NODE_COLUMN`
- 手动处理 `flexWrap`（需要在 C++ 层预处理行/列分组）
- **优点**：更接近原生行为
- **缺点**：复杂度高，需要手动分行

### 方案 C：混合策略（当前推荐）
- 只有布局属性全部是默认值时使用 CustomNode（Stack 层叠）
- 其他情况使用 FlexNode，ArkUI 原生 Flex 布局
- 布局完全由 ArkUI 引擎完成，不依赖 Yoga
- **注意**：FlexNode 需要重写 `setFlexDirection` 等方法，使用 `NODE_FLEX_OPTION`
- **这是当前推荐方案**

---

## 10. 实现顺序

1. **创建 FlexNode.h** - 定义类接口
2. **创建 FlexNode.cpp** - 实现基本功能
3. **更新构建配置** - 确保编译通过
4. **修改 ViewComponentInstance.h** - 添加成员变量和方法声明
5. **修改 ViewComponentInstance.cpp** - 实现节点选择逻辑
6. **测试验证** - 使用测试用例验证功能
7. **优化调整** - 根据测试结果进行调整

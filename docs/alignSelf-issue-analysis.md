# alignSelf: 'center' 不生效问题分析与解决方案

## 一、问题描述

在 Direct Binding 架构中，蓝色按钮设置了 `alignSelf: 'center'`，但实际渲染时按钮靠左显示，没有居中。

### React Native 样式定义

```javascript
// App.tsx
const styles = StyleSheet.create({
  container: {
    flex: 1,
    backgroundColor: '#ffffff',
  },
  button: {
    backgroundColor: '#007AFF',
    paddingHorizontal: 20,
    paddingVertical: 10,
    borderRadius: 8,
    alignSelf: 'center',  // 期望按钮水平居中
    marginTop: 20,
  },
});
```

---

## 二、日志分析

### 关键日志信息

```
行 869: [DirectBinding Props] tag=6 component=View | bgColor=rgba(0,122,255,255) [0xff007aff]
行 880: DirectNodeLayoutHelper: alignSelf=2
行 881: DirectNodeLayoutHelper: checking alignment justifyContent=0 alignItems=4
行 882: DirectNodeLayoutHelper: set stackAlign=0
```

### 日志解读

| 日志项 | 值 | 含义 |
|--------|-----|------|
| `tag=6` | 蓝色按钮 | 颜色 `#007AFF` = `0xff007aff` |
| `alignSelf=2` | `ARKUI_ITEM_ALIGNMENT_CENTER` | alignSelf 已正确识别为 center |
| `justifyContent=0` | `FlexStart` | 父容器主轴对齐方式 |
| `alignItems=4` | `Stretch` | 父容器交叉轴对齐方式 |
| `stackAlign=0` | `TOP_START` | Stack 布局对齐方式 |

---

## 三、根本原因分析

### 3.1 当前节点类型判断逻辑

在 `ViewComponentInstance.cpp:14-63` 中，`shouldUseFlexNode` 函数决定使用 CustomNode 还是 FlexNode：

```cpp
bool ViewComponentInstance::shouldUseFlexNode(const ViewProps& props) {
  const auto& yogaStyle = props.yogaStyle;

  // 条件 1: flexWrap 不是 'nowrap'
  if (flexWrap == Wrap::Wrap || flexWrap == Wrap::WrapReverse) return true;

  // 条件 2: flexDirection 不是 'column'
  if (flexDirection != FlexDirection::Column) return true;

  // 条件 3: justifyContent 是 space-between/space-around/space-evenly
  if (justifyContent == SpaceBetween/SpaceAround/SpaceEvenly) return true;

  // 条件 4: 非默认的 justifyContent/alignItems 组合
  if (justifyContent != FlexStart ||
      (alignItems != Stretch && alignItems != Auto)) return true;

  return false;  // 其他情况使用 CustomNode
}
```

### 3.2 问题所在

**当前判断逻辑只检查容器自身的属性，没有检查子节点的 `alignSelf` 属性。**

| 检查项 | 是否检查 | 说明 |
|--------|----------|------|
| flexWrap | ✅ | 容器属性 |
| flexDirection | ✅ | 容器属性 |
| justifyContent | ✅ | 容器属性 |
| alignItems | ✅ | 容器属性 |
| **子节点的 alignSelf** | ❌ | **缺失** |

### 3.3 为什么 alignSelf 不生效

1. **父容器（container）的属性**：
   - `justifyContent: flexStart`（默认值）
   - `alignItems: stretch`（默认值）
   - 满足所有"不使用 FlexNode"的条件 → **使用 CustomNode**

2. **CustomNode 的本质是 Stack**：
   - Stack 布局通过 `NODE_STACK_ALIGN_CONTENT` 设置所有子项的统一对齐
   - **Stack 不支持单个子项的 `alignSelf` 属性**

3. **结果**：
   - 虽然 `NODE_ALIGN_SELF` 被正确调用，值为 2（CENTER）
   - 但因为父容器是 Stack，该属性被忽略
   - 按钮按照 Stack 的默认对齐（TOP_START）显示在左上角

---

## 四、CustomNode vs FlexNode 对比

| 特性 | CustomNode (Stack) | FlexNode (Flex) |
|------|-------------------|-----------------|
| ArkUI 节点类型 | `ARKUI_NODE_CUSTOM` | `ARKUI_NODE_FLEX` |
| 子节点排列 | 层叠（overlay） | 线性排列 |
| justifyContent | 部分支持（9宫格对齐） | 完全支持 |
| alignItems | 部分支持 | 完全支持 |
| **alignSelf** | ❌ **不支持** | ✅ 支持 |
| flexWrap | ❌ 不支持 | ✅ 支持 |
| space-between/around/evenly | ❌ 不支持 | ✅ 支持 |
| 性能 | 较高 | 略低 |

---

## 五、解决方案

### 方案 A：子节点创建时触发父节点升级（复杂）

**思路**：当子节点有 `alignSelf != Auto` 时，通知父容器升级为 FlexNode。

**缺点**：
- 需要在创建子节点时重新创建父节点
- 已添加的子节点需要迁移
- 实现复杂，可能引入 bug

### 方案 B：Direct Binding 层手动计算居中位置（Workaround）

**思路**：如果父容器是 CustomNode 且子节点有 `alignSelf: center`，手动计算居中位置。

```cpp
// 伪代码
if (alignSelf == Center && parentIsCustomNode) {
  float centerX = (parentWidth - selfWidth) / 2;
  arkNode.setPosition(centerX, currentY);
}
```

**缺点**：
- 只是 workaround，不是根本解决
- 需要处理各种 alignSelf 值

### 方案 C（推荐）：扩展 shouldUseFlexNode + 动态升级

**思路**：
1. 在 `onChildInserted` 时检查子节点的 `alignSelf`
2. 如果子节点有非 Auto 的 alignSelf 且当前使用 CustomNode，则升级为 FlexNode

**优点**：
- 根本解决问题
- 按需升级，不影响不需要的场景的性能

---

## 六、推荐实现方案（方案 C）

### 6.1 修改 ViewComponentInstance.h

```cpp
// 新增方法声明
private:
  /**
   * @brief 检查子节点是否需要 FlexNode 支持
   * @param child 子组件实例
   * @return 如果子节点有需要 FlexNode 的属性（如 alignSelf != Auto），返回 true
   */
  bool childNeedsFlexNode(const ComponentInstance::Shared& child);

  /**
   * @brief 将当前节点从 CustomNode 升级为 FlexNode
   *
   * 升级过程：
   * 1. 收集当前所有子节点
   * 2. 从 CustomNode 移除所有子节点
   * 3. 创建 FlexNode
   * 4. 将子节点添加到 FlexNode
   * 5. 释放 CustomNode
   */
  void upgradeToFlexNode();
```

### 6.2 修改 ViewComponentInstance.cpp

```cpp
bool ViewComponentInstance::childNeedsFlexNode(
    const ComponentInstance::Shared& child) {
  auto childProps = std::dynamic_pointer_cast<const facebook::react::ViewProps>(
      child->getProps());
  if (!childProps) {
    return false;
  }

  const auto& yogaStyle = childProps->yogaStyle;
  auto alignSelf = yogaStyle.alignSelf();

  // alignSelf != Auto 需要真正的 Flex 容器支持
  if (alignSelf != facebook::yoga::Align::Auto) {
    LOG(INFO) << "[ViewComponentInstance] childNeedsFlexNode: child tag="
              << child->getTag() << " has alignSelf="
              << static_cast<int>(alignSelf) << " -> true";
    return true;
  }

  return false;
}

void ViewComponentInstance::upgradeToFlexNode() {
  if (m_useFlexNode) {
    return;  // 已经是 FlexNode
  }

  LOG(INFO) << "[ViewComponentInstance] Upgrading to FlexNode, tag=" << getTag();

  // 1. 收集当前所有子节点的 ArkUINode 引用
  std::vector<std::pair<ArkUINode*, size_t>> childNodes;
  size_t index = 0;
  for (const auto& child : m_children) {
    childNodes.push_back({&child->getLocalRootArkUINode(), index++});
  }

  // 2. 从 CustomNode 移除所有子节点
  for (const auto& [childNode, _] : childNodes) {
    m_customNode->removeChild(*childNode);
  }

  // 3. 创建 FlexNode
  m_flexNode = std::make_unique<FlexNode>(m_arkUINodeCtx);
  m_flexNode->setFlexNodeDelegate(this);

  // 4. 将子节点添加到 FlexNode
  for (const auto& [childNode, idx] : childNodes) {
    m_flexNode->insertChild(*childNode, idx);
  }

  // 5. 释放 CustomNode，切换标志
  m_customNode.reset();
  m_useFlexNode = true;

  LOG(INFO) << "[ViewComponentInstance] Upgrade complete, tag=" << getTag()
            << ", migrated " << childNodes.size() << " children";
}

void ViewComponentInstance::onChildInserted(
    ComponentInstance::Shared const& childComponentInstance,
    std::size_t index) {

  // 🔥 新增：检查是否需要升级到 FlexNode
  if (!m_useFlexNode && childNeedsFlexNode(childComponentInstance)) {
    upgradeToFlexNode();
  }

  CppComponentInstance::onChildInserted(childComponentInstance, index);

  if (m_props->removeClippedSubviews && !m_parent.expired()) {
    return;
  }

  insertChildToCurrentNode(
      childComponentInstance->getLocalRootArkUINode(), index);
}
```

### 6.3 测试用例

```javascript
// 测试 1: alignSelf: 'center'
<View style={{ flex: 1 }}>
  <View style={{
    width: 100,
    height: 50,
    backgroundColor: 'blue',
    alignSelf: 'center'  // 应该居中
  }} />
</View>

// 测试 2: alignSelf: 'flex-end'
<View style={{ flex: 1 }}>
  <View style={{
    width: 100,
    height: 50,
    backgroundColor: 'red',
    alignSelf: 'flex-end'  // 应该靠右
  }} />
</View>

// 测试 3: 混合场景
<View style={{ flex: 1 }}>
  <View style={{ width: 100, height: 50, backgroundColor: 'gray' }} />
  <View style={{
    width: 100,
    height: 50,
    backgroundColor: 'blue',
    alignSelf: 'center'
  }} />
  <View style={{ width: 100, height: 50, backgroundColor: 'gray' }} />
</View>
```

---

## 七、实施步骤

1. **修改 `ViewComponentInstance.h`**
   - 添加 `childNeedsFlexNode()` 方法声明
   - 添加 `upgradeToFlexNode()` 方法声明

2. **修改 `ViewComponentInstance.cpp`**
   - 实现 `childNeedsFlexNode()` 检查子节点的 alignSelf
   - 实现 `upgradeToFlexNode()` 完成节点类型动态切换
   - 在 `onChildInserted()` 中调用检查逻辑

3. **编译测试**
   - 验证 `alignSelf: 'center'` 的按钮正确居中
   - 验证 `alignSelf: 'flex-end'` 正确靠右
   - 验证不使用 alignSelf 的场景仍使用 CustomNode（性能）
   - 验证已有功能不受影响

---

## 八、风险评估

| 风险项 | 影响 | 缓解措施 |
|--------|------|----------|
| 动态升级可能导致闪烁 | 低 | 升级发生在子节点首次插入时，用户不可见 |
| 子节点迁移可能丢失状态 | 低 | 只迁移 ArkUINode 引用，不重建组件 |
| 性能影响 | 低 | 只在需要时升级，大部分场景仍用 CustomNode |

---

## 九、关键问题分析：节点创建时序与动态上树

### 9.1 问题一：决定容器类型时，能否保证子节点已创建？

**答案：不能保证。**

#### Direct Binding 的节点创建流程

```
┌─────────────────────────────────────────────────────────────────┐
│                    JS 线程 (React Native)                        │
├─────────────────────────────────────────────────────────────────┤
│  1. 生成 Shadow Tree 差异                                        │
│  2. 按顺序推送操作到 DirectNodeOpQueue:                           │
│     - CREATE(父节点)                                             │
│     - CREATE(子节点1)                                            │
│     - CREATE(子节点2)                                            │
│     - APPEND_CHILD(父节点, 子节点1)                               │
│     - APPEND_CHILD(父节点, 子节点2)                               │
└─────────────────────────────────────────────────────────────────┘
                              │
                              ▼ flush()
┌─────────────────────────────────────────────────────────────────┐
│                    主线程 (ArkUI)                                 │
├─────────────────────────────────────────────────────────────────┤
│  DirectNodeManager::handleOperation() 按顺序执行:                 │
│                                                                 │
│  1. CREATE 父节点                                                │
│     └─> ViewComponentInstance 构造                               │
│     └─> shouldUseFlexNode() 检查 [此时子节点还不存在！]            │
│     └─> 创建 CustomNode 或 FlexNode                              │
│                                                                 │
│  2. CREATE 子节点1                                               │
│     └─> 子节点的 Props (包含 alignSelf) 已可用                    │
│                                                                 │
│  3. CREATE 子节点2                                               │
│                                                                 │
│  4. APPEND_CHILD(父节点, 子节点1)                                 │
│     └─> parentInstance->insertChild(childInstance)              │
│     └─> onChildInserted() 被调用 [此时可检查子节点的 alignSelf]    │
│                                                                 │
│  5. APPEND_CHILD(父节点, 子节点2)                                 │
└─────────────────────────────────────────────────────────────────┘
```

#### 关键代码证据

**DirectNodeOpQueue.cpp:104-136** - flush() 返回操作顺序：
```cpp
std::vector<DirectNodeOp> DirectNodeOpQueue::flush() {
  // 1. 先获取所有 CREATE 操作
  ops = std::move(m_createBuffers[oldIdx]);

  // 2. 再追加其他操作 (APPEND_CHILD, UPDATE_PROPS 等)
  ops.insert(ops.end(), m_operations.begin(), m_operations.end());

  return ops;  // 返回顺序：CREATE... -> APPEND_CHILD...
}
```

**DirectNodeManager.cpp:930-957** - insertChild 在 APPEND_CHILD 时执行：
```cpp
void DirectNodeManager::insertChild(const DirectNodeOp& op) {
  auto parentInstance = m_registry->findByTag(op.parentTag);
  auto childInstance = m_registry->findByTag(op.tag);
  // 此时父子节点都已创建完成
  parentInstance->insertChild(childInstance, op.index);
}
```

**ComponentInstance.cpp:26-39** - insertChild 触发 onChildInserted：
```cpp
void ComponentInstance::insertChild(Shared childComponentInstance, size_t index) {
  childComponentInstance->setParent(shared_from_this());
  onChildInserted(childComponentInstance, index);  // 🔥 这里可以检查子节点
  m_children.insert(it, std::move(childComponentInstance));
}
```

#### 结论

| 时机 | 子节点是否可用 | 说明 |
|------|--------------|------|
| `shouldUseFlexNode()` | ❌ 不可用 | 在父节点 CREATE 时调用，子节点还没创建 |
| `onChildInserted()` | ✅ 可用 | 在 APPEND_CHILD 时调用，子节点已创建且有 Props |

**因此，方案 C（在 `onChildInserted` 时检查）是正确的时机。**

---

### 9.2 问题二：子节点动态上树（容器已创建后）如何处理？

**场景**：父容器已使用 CustomNode 创建完成，后续通过状态更新动态添加带有 `alignSelf` 的子节点。

#### 动态上树的触发路径

```javascript
// React Native 代码示例
function App() {
  const [showButton, setShowButton] = useState(false);

  return (
    <View style={styles.container}>
      {showButton && (
        <View style={{ alignSelf: 'center', ... }} />  // 动态添加
      )}
      <Button onPress={() => setShowButton(true)} title="Show" />
    </View>
  );
}
```

当 `setShowButton(true)` 被调用时：

```
┌─────────────────────────────────────────────────────────────────┐
│  React Native 重新渲染，生成新的 Shadow Tree 差异:                │
│                                                                 │
│  - CREATE(新子节点)        // 带有 alignSelf: 'center'           │
│  - INSERT_CHILD(父节点, 新子节点, index)                          │
└─────────────────────────────────────────────────────────────────┘
                              │
                              ▼
┌─────────────────────────────────────────────────────────────────┐
│  DirectNodeManager 执行:                                         │
│                                                                 │
│  1. createNode(新子节点)   // 新子节点被创建                      │
│  2. insertChild()          // 触发 onChildInserted()            │
│     └─> 检查新子节点的 alignSelf                                 │
│     └─> 发现 alignSelf != Auto                                  │
│     └─> 调用 upgradeToFlexNode()                                │
└─────────────────────────────────────────────────────────────────┘
```

#### 方案 C 已覆盖此场景

**`onChildInserted()` 会在以下所有情况被调用：**

1. **初始渲染时的 APPEND_CHILD** - 批量添加子节点
2. **动态添加的 INSERT_CHILD** - 运行时插入新子节点
3. **列表更新时的节点插入** - FlatList/ScrollView 等动态渲染

```cpp
// ViewComponentInstance.cpp
void ViewComponentInstance::onChildInserted(
    ComponentInstance::Shared const& childComponentInstance,
    std::size_t index) {

  // 🔥 每次有子节点插入都会检查
  // 无论是初始渲染还是动态添加
  if (!m_useFlexNode && childNeedsFlexNode(childComponentInstance)) {
    upgradeToFlexNode();  // 动态升级
  }

  // ... 继续正常的插入逻辑
}
```

#### 动态升级的完整流程

```
状态：父容器使用 CustomNode，已有子节点 A, B

动态添加子节点 C (alignSelf: 'center'):

1. onChildInserted(C) 被调用
2. childNeedsFlexNode(C) 返回 true
3. upgradeToFlexNode() 执行:

   ┌─────────────────────────────────────────┐
   │  CustomNode                             │
   │  ├── 子节点 A                           │
   │  └── 子节点 B                           │
   └─────────────────────────────────────────┘
                     │
                     ▼ 升级
   ┌─────────────────────────────────────────┐
   │  FlexNode (新创建)                       │
   │  ├── 子节点 A (迁移)                     │
   │  └── 子节点 B (迁移)                     │
   └─────────────────────────────────────────┘

4. CustomNode 被释放
5. insertChildToCurrentNode(C) 将 C 添加到 FlexNode

最终状态：
   ┌─────────────────────────────────────────┐
   │  FlexNode                               │
   │  ├── 子节点 A                           │
   │  ├── 子节点 B                           │
   │  └── 子节点 C (alignSelf: center 生效)   │
   └─────────────────────────────────────────┘
```

---

### 9.3 边界情况与处理策略

| 边界情况 | 处理方式 |
|----------|----------|
| 子节点 Props 更新，alignSelf 从 Auto 变为 Center | 需要在 `updateProps` 时也检查，或者接受此限制 |
| 父节点已是 FlexNode，子节点有 alignSelf | 无需处理，FlexNode 原生支持 |
| 多个子节点同时插入，其中一个有 alignSelf | 第一个触发升级，后续子节点直接插入 FlexNode |
| 升级过程中发生异常 | 需要保证原子性，失败则回滚或报错 |

---

### 9.4 深层嵌套场景：哪些层级需要升级？

#### 场景描述

考虑一个 5 级嵌套的组件树，在最内层添加一个带有 `alignSelf: 'center'` 的子节点：

```
Container A (CustomNode)
└── Container B (CustomNode)
    └── Container C (CustomNode)
        └── Container D (CustomNode)
            └── Container E (CustomNode)
                └── Child X (alignSelf: 'center')  // 新添加
```

#### 答案：只有直接父容器需要升级

**只有 Container E 需要升级为 FlexNode，祖先容器 A、B、C、D 保持 CustomNode 不变。**

#### 原因

`alignSelf` 是一个 **Flex 子项属性**（Item Property），它的语义是：

> "告诉我的**直接父容器**，如何在交叉轴上放置我"

它只影响子节点与直接父容器之间的关系，不会向上传播：

```
┌─ Container A (CustomNode) ─────────────────────────┐
│  alignSelf 对 A 无影响，A 只需要能容纳 B            │
│                                                    │
│  ┌─ Container B (CustomNode) ────────────────────┐ │
│  │  alignSelf 对 B 无影响，B 只需要能容纳 C       │ │
│  │                                               │ │
│  │  ┌─ Container C (CustomNode) ───────────────┐ │ │
│  │  │  alignSelf 对 C 无影响，C 只需要能容纳 D  │ │ │
│  │  │                                          │ │ │
│  │  │  ┌─ Container D (CustomNode) ──────────┐ │ │ │
│  │  │  │  alignSelf 对 D 无影响，D 只需容纳 E │ │ │ │
│  │  │  │                                     │ │ │ │
│  │  │  │  ┌─ Container E (需要升级!) ──────┐ │ │ │ │
│  │  │  │  │  🔥 E 必须是 FlexNode          │ │ │ │ │
│  │  │  │  │  才能让 Child X 的 alignSelf   │ │ │ │ │
│  │  │  │  │  生效                          │ │ │ │ │
│  │  │  │  │                                │ │ │ │ │
│  │  │  │  │  ┌─ Child X ─────────────────┐ │ │ │ │ │
│  │  │  │  │  │ alignSelf: 'center'       │ │ │ │ │ │
│  │  │  │  │  │ 在 E 中水平居中           │ │ │ │ │ │
│  │  │  │  │  └───────────────────────────┘ │ │ │ │ │
│  │  │  │  └────────────────────────────────┘ │ │ │ │
│  │  │  └─────────────────────────────────────┘ │ │ │
│  │  └──────────────────────────────────────────┘ │ │
│  └───────────────────────────────────────────────┘ │
└────────────────────────────────────────────────────┘
```

#### 升级后的状态

```
Container A (CustomNode) ─ 不变
└── Container B (CustomNode) ─ 不变
    └── Container C (CustomNode) ─ 不变
        └── Container D (CustomNode) ─ 不变
            └── Container E (FlexNode) ← 只有这里升级
                └── Child X (alignSelf: 'center' 生效 ✅)
```

#### 代码验证

在方案 C 的实现中，`onChildInserted` 只升级 `this`（直接父容器），不会递归升级祖先：

```cpp
void ViewComponentInstance::onChildInserted(
    ComponentInstance::Shared const& childComponentInstance,
    std::size_t index) {

  // 只检查 "this"（直接父容器）是否需要升级
  // 不会递归检查或升级祖先容器
  if (!m_useFlexNode && childNeedsFlexNode(childComponentInstance)) {
    upgradeToFlexNode();  // 只升级 this
  }
  // ...
}
```

#### 边界情况：Child X 本身也是容器

如果 Child X 既有 `alignSelf`，又是其他节点的父容器：

```javascript
<View style={styles.containerE}>
  <View style={{ alignSelf: 'center', flex: 1 }}>  {/* Child X */}
    <Text>Hello</Text>  {/* Child X 的子节点 */}
  </View>
</View>
```

| 节点 | 角色 | 需要的节点类型 |
|------|------|---------------|
| Container E | Child X 的父容器 | **FlexNode**（支持 Child X 的 alignSelf） |
| Child X | Text 的父容器 | CustomNode 或 FlexNode（取决于 Text 的属性） |

**Child X 自身不会因为自己的 `alignSelf` 而升级**，因为：
- `alignSelf` 是告诉**父容器**如何放置自己
- 不是告诉自己如何放置子节点

#### 性能影响

这种设计确保了升级的**最小化**：
- 5 级嵌套中，只有 1 个节点升级
- 祖先节点保持 CustomNode，维持较高性能
- 符合 Flex 布局的语义：`alignSelf` 只影响直接父子关系

---

#### 关于 Props 更新的处理（可选增强）

如果需要支持"子节点的 alignSelf 从 Auto 动态变为 Center"的场景，需要额外在 `DirectNodeManager::updateProps` 中添加检查逻辑：

```cpp
// DirectNodeManager.cpp - updateProps 增强（可选）
void DirectNodeManager::updateProps(const DirectNodeOp& op) {
  auto componentInstance = m_registry->findByTag(op.tag);

  // 更新 Props
  componentInstance->setProps(op.props);

  // 🔥 检查是否需要通知父节点升级
  auto viewProps = std::dynamic_pointer_cast<const ViewProps>(op.props);
  if (viewProps) {
    auto alignSelf = viewProps->yogaStyle.alignSelf();
    if (alignSelf != Align::Auto) {
      auto parent = componentInstance->getParent();
      if (parent) {
        // 通知父节点检查是否需要升级
        parent->onChildAlignSelfChanged(componentInstance);
      }
    }
  }
}
```

但这种情况在实际应用中较少见，可以作为后续优化。

---

## 十、替代方案：全面使用 FlexNode

### 10.1 方案概述

考虑一种更直接的做法：**弃用 CustomNode，所有 View 容器都使用 FlexNode**。

这样可以彻底避免动态升级的复杂性，同时获得完整的 Flex 布局支持。

### 10.2 技术可行性分析

**FlexNode 是 CustomNode 的超集**，能够支持 CustomNode 的所有功能：

| 特性 | CustomNode | FlexNode |
|------|------------|----------|
| 基础容器功能 | ✅ | ✅ |
| 子节点添加/移除 | ✅ | ✅ |
| 背景色/边框/圆角 | ✅ | ✅ |
| padding/margin | ✅ | ✅ |
| flexDirection | ❌ (仅 column) | ✅ (全部) |
| flexWrap | ❌ | ✅ |
| justifyContent | 部分（9宫格） | ✅ (全部) |
| alignItems | 部分 | ✅ (全部) |
| **alignSelf** | ❌ | ✅ |
| space-between/around/evenly | ❌ | ✅ |

### 10.3 两种节点的底层差异

#### CustomNode (ARKUI_NODE_CUSTOM)

```cpp
// CustomNode.cpp 构造函数
CustomNode::CustomNode(const ArkUINode::Context::Shared& context)
    : ArkUINode(context, ArkUI_NodeType::ARKUI_NODE_CUSTOM) {
  // 需要注册 custom event receiver 处理测量/布局
  maybeThrow(NativeNodeApi::getInstance()->addNodeCustomEventReceiver(
      m_nodeHandle, receiveCustomEvent));
  // ...
}

// 对齐使用 Stack 的 NODE_STACK_ALIGN_CONTENT
CustomNode& CustomNode::setAlign(int32_t align) {
  ArkUI_NumberValue value[] = {{.i32 = align}};
  ArkUI_AttributeItem item = {.value = value, .size = 1};
  m_nodeApi->setAttribute(m_nodeHandle, NODE_STACK_ALIGN_CONTENT, &item);
  return *this;
}
```

#### FlexNode (ARKUI_NODE_FLEX)

```cpp
// FlexNode.cpp 构造函数
FlexNode::FlexNode(const ArkUINode::Context::Shared& context)
    : ArkUINode(context, ArkUI_NodeType::ARKUI_NODE_FLEX) {
  // 更简单，无需注册 custom event
  // ...
}

// 使用 NODE_FLEX_OPTION 一次性设置所有 Flex 属性
void FlexNode::applyFlexOptions() {
  ArkUI_NumberValue value[] = {
      {.i32 = m_flexDirection},
      {.i32 = m_flexWrap},
      {.i32 = m_justifyContent},
      {.i32 = m_alignItems}};
  ArkUI_AttributeItem item = {.value = value, .size = 4};
  m_nodeApi->setAttribute(m_nodeHandle, NODE_FLEX_OPTION, &item);
}
```

### 10.4 性能对比

| 维度 | CustomNode | FlexNode | 差异评估 |
|------|------------|----------|----------|
| **ArkUI 节点类型** | `ARKUI_NODE_CUSTOM` | `ARKUI_NODE_FLEX` | - |
| **布局算法** | Stack（简单层叠） | Flex（弹性布局） | Flex 稍复杂，但都是 ArkUI 原生优化 |
| **构造开销** | 需注册 event receiver | 设置 4 个 int32 | CustomNode 可能更重 |
| **内存占用** | 单个 ArkUI 节点 | 单个 ArkUI 节点 | 基本相同 |
| **布局计算** | O(n) 简单遍历 | O(n) Flex 算法 | 常数因子差异，可忽略 |

**结论：在现代设备上，两者的性能差异可以忽略不计。**

原因：
- 都是 ArkUI 原生节点，核心逻辑在系统层优化
- 典型 RN 界面的节点数（几百到几千）不会造成明显差异
- Flex 布局算法已高度优化

### 10.5 全面使用 FlexNode 的优势

#### 1. 代码大幅简化

```cpp
// 简化前：ViewComponentInstance.cpp (约 300 行)
class ViewComponentInstance {
  std::unique_ptr<CustomNode> m_customNode;
  std::unique_ptr<FlexNode> m_flexNode;
  bool m_useFlexNode;

  bool shouldUseFlexNode(const ViewProps& props);
  void initializeNode(const ViewProps* props);
  void upgradeToFlexNode();
  bool childNeedsFlexNode(const ComponentInstance::Shared& child);
  ArkUINode& getCurrentNode();
  void insertChildToCurrentNode(ArkUINode& child, std::size_t index);
  void removeChildFromCurrentNode(ArkUINode& child);
  // ...
};

// 简化后：ViewComponentInstance.cpp (约 150 行)
class ViewComponentInstance {
  std::unique_ptr<FlexNode> m_flexNode;  // 只有一个节点

  // 删除所有判断和升级逻辑
  ArkUINode& getLocalRootArkUINode() { return *m_flexNode; }
  // ...
};
```

#### 2. 删除的代码

- `shouldUseFlexNode()` - 判断逻辑
- `initializeNode()` - 初始化分支
- `upgradeToFlexNode()` - 动态升级
- `childNeedsFlexNode()` - 子节点检查
- `getCurrentNode()` - 节点选择
- `insertChildToCurrentNode()` / `removeChildFromCurrentNode()` - 间接操作
- `m_customNode` 成员变量
- `m_useFlexNode` 标志
- `m_nodeInitialized` 标志

#### 3. 功能完整性

所有 Flex 属性开箱即用，无需担心边界情况：
- ✅ alignSelf 直接生效
- ✅ flexDirection row/row-reverse 直接生效
- ✅ flexWrap 直接生效
- ✅ space-between/around/evenly 直接生效

#### 4. 减少 Bug 风险

- 无需处理 CustomNode → FlexNode 的升级边界
- 无需处理子节点迁移
- 无需处理 Props 更新时的升级检查
- 逻辑更直接，更易于维护

### 10.6 全面使用 FlexNode 的风险

| 风险项 | 影响评估 | 缓解措施 |
|--------|----------|----------|
| **性能回退** | **中等**（Flex 布局算法比 Stack 复杂） | 需要 benchmark 验证 |
| 未知兼容性 | 低（FlexNode 是超集） | 全面回归测试 |
| 行为差异 | 低 | 对比测试关键场景 |

> ⚠️ **性能考量**：虽然理论分析认为差异可忽略，但 Flex 布局算法确实比 Stack 的简单层叠更复杂。在节点数量较多或布局频繁更新的场景下，可能存在性能差异。在没有实际 benchmark 数据支撑之前，需要谨慎评估。

### 10.7 实施方案

#### 修改 ViewComponentInstance.h

```cpp
class ViewComponentInstance : public CppComponentInstance<ViewShadowNode>,
                              public FlexNodeDelegate {
 protected:
  // 只保留 FlexNode
  std::unique_ptr<FlexNode> m_flexNode;

 public:
  ViewComponentInstance(Context context);

  // 简化的接口
  ArkUINode& getLocalRootArkUINode() override { return *m_flexNode; }

  // FlexNodeDelegate 实现
  void onClick() override;
  void onHoverIn() override;
  void onHoverOut() override;

  // ... 其他必要方法
};
```

#### 修改 ViewComponentInstance.cpp

```cpp
ViewComponentInstance::ViewComponentInstance(Context context)
    : CppComponentInstance(std::move(context)) {
  // 直接创建 FlexNode，不再使用 CustomNode
  m_flexNode = std::make_unique<FlexNode>(m_arkUINodeCtx);
  m_flexNode->setFlexNodeDelegate(this);

  LOG(INFO) << "[ViewComponentInstance] Constructor, tag=" << getTag()
            << ", using FlexNode"
            << ", handle=" << reinterpret_cast<uintptr_t>(
                   m_flexNode->getArkUINodeHandle());
}

void ViewComponentInstance::onChildInserted(
    ComponentInstance::Shared const& childComponentInstance,
    std::size_t index) {
  CppComponentInstance::onChildInserted(childComponentInstance, index);

  if (m_props->removeClippedSubviews && !m_parent.expired()) {
    return;
  }

  // 直接插入到 FlexNode，无需判断
  m_flexNode->insertChild(
      childComponentInstance->getLocalRootArkUINode(), index);
}

void ViewComponentInstance::onChildRemoved(
    ComponentInstance::Shared const& childComponentInstance) {
  CppComponentInstance::onChildRemoved(childComponentInstance);
  m_childrenClippedState.erase(childComponentInstance->getTag());

  // 直接从 FlexNode 移除
  m_flexNode->removeChild(childComponentInstance->getLocalRootArkUINode());
}

// 删除以下方法：
// - shouldUseFlexNode()
// - initializeNode()
// - upgradeToFlexNode()
// - childNeedsFlexNode()
// - getCurrentNode()
// - insertChildToCurrentNode()
// - removeChildFromCurrentNode()
```

### 10.8 方案对比总结

| 维度 | 方案 C（动态升级） | 方案 D（全面 FlexNode） |
|------|-------------------|------------------------|
| **实现复杂度** | 高（需要升级逻辑） | 低（直接使用） |
| **代码量** | 多（~300 行） | 少（~150 行） |
| **维护成本** | 高（边界情况多） | 低（逻辑简单） |
| **性能** | 较好（大部分场景用 CustomNode） | **待验证**（Flex 算法更复杂） |
| **功能完整性** | 需要升级才完整 | 开箱即用 |
| **Bug 风险** | 较高（升级逻辑复杂） | 较低（逻辑简单） |

### 10.9 当前决策

**暂不采用方案 D（全面使用 FlexNode）**

理由：
1. **性能风险未验证**：FlexNode 使用 Flex 布局算法，比 CustomNode 的 Stack 算法更复杂，在没有实际 benchmark 数据之前，无法确认性能影响
2. **保守策略**：在性能敏感的移动端场景，应优先保证性能，功能完整性可以通过其他方案（如动态升级）来补充
3. **渐进式改进**：先实现方案 C（动态升级），后续如有性能数据支持，再考虑全面切换

**当前推荐：方案 C（动态升级）**

虽然实现复杂度较高，但能在保证性能的前提下解决 `alignSelf` 等 Flex 子项属性的问题。

---

## 十一、最终总结

蓝色按钮不居中的根本原因是：**父容器使用了 CustomNode（Stack 布局），而 Stack 不支持子项的 `alignSelf` 属性**。

### 关键发现

1. **节点创建时序**：父节点 CREATE 时子节点尚未创建，无法在 `shouldUseFlexNode()` 中检查子节点属性
2. **正确的检查时机**：`onChildInserted()` 被调用时，子节点已创建且 Props 可用
3. **动态上树已覆盖**：`onChildInserted()` 在所有子节点插入场景（初始渲染、动态添加）都会被调用
4. **深层嵌套**：只需升级直接父容器，祖先容器不受影响

### 两种解决方案

| 方案 | 描述 | 复杂度 | 推荐度 |
|------|------|--------|--------|
| **方案 C** | 在 `onChildInserted` 时动态升级 CustomNode → FlexNode | 高 | ⭐⭐⭐⭐⭐ |
| **方案 D** | 全面使用 FlexNode，弃用 CustomNode | 低 | ⭐⭐⭐（性能待验证） |

### 最终推荐：方案 C（动态升级）

理由：
- ✅ 保守的性能策略：大部分场景仍使用 CustomNode，性能有保障
- ✅ 按需升级：只在需要时（子节点有 alignSelf 等属性）才升级为 FlexNode
- ✅ 功能完整：通过动态升级支持所有 Flex 子项属性
- ✅ 在正确的时机检查（`onChildInserted` 时子节点 Props 已可用）
- ✅ 覆盖初始渲染和动态添加场景

### 后续优化方向

1. **性能 Benchmark**：对比 CustomNode 和 FlexNode 在不同场景下的性能差异
2. **如果性能差异可接受**：可考虑切换到方案 D，简化代码
3. **Props 更新支持**：可选增强，支持子节点 alignSelf 从 Auto 动态变为 Center 的场景

---

## 十二、方案 C 实现伪代码

### 12.1 代码修改概览

```
需要修改的文件：
├── ViewComponentInstance.h    // 新增方法声明
└── ViewComponentInstance.cpp  // 实现动态升级逻辑
```

### 12.2 ViewComponentInstance.h 修改

```cpp
// ViewComponentInstance.h

class ViewComponentInstance : public CppComponentInstance<ViewShadowNode>,
                              public CustomNodeDelegate,
                              public FlexNodeDelegate {  // 同时实现两个 Delegate
 protected:
  // 现有成员（保持不变）
  std::unique_ptr<CustomNode> m_customNode;
  std::unique_ptr<FlexNode> m_flexNode;
  bool m_useFlexNode = false;
  bool m_nodeInitialized = false;

 public:
  // 现有方法（保持不变）
  ViewComponentInstance(Context context);
  void onChildInserted(ComponentInstance::Shared const& child, std::size_t index) override;
  void onChildRemoved(ComponentInstance::Shared const& child) override;
  ArkUINode& getLocalRootArkUINode() override;
  // ...

 private:
  // 现有私有方法
  static bool shouldUseFlexNode(const facebook::react::ViewProps& props);
  void initializeNode(const facebook::react::ViewProps* props);
  ArkUINode& getCurrentNode();
  void insertChildToCurrentNode(ArkUINode& child, std::size_t index);
  void removeChildFromCurrentNode(ArkUINode& child);

  // ========== 新增方法 ==========

  /**
   * @brief 检查子节点是否需要 FlexNode 支持
   *
   * 检查子节点的 Flex 子项属性（如 alignSelf），判断父容器是否需要升级为 FlexNode
   *
   * @param child 子组件实例
   * @return 如果子节点有需要 FlexNode 支持的属性，返回 true
   */
  bool childNeedsFlexNode(const ComponentInstance::Shared& child);

  /**
   * @brief 将当前节点从 CustomNode 动态升级为 FlexNode
   *
   * 升级过程：
   * 1. 收集当前 CustomNode 的所有子节点
   * 2. 从 CustomNode 移除所有子节点
   * 3. 创建新的 FlexNode
   * 4. 将子节点迁移到 FlexNode
   * 5. 释放 CustomNode
   * 6. 更新状态标志
   *
   * 注意：此方法应在 onChildInserted 中、实际插入子节点之前调用
   */
  void upgradeToFlexNode();
};
```

### 12.3 ViewComponentInstance.cpp 修改

```cpp
// ViewComponentInstance.cpp

// ========== 新增方法实现 ==========

bool ViewComponentInstance::childNeedsFlexNode(
    const ComponentInstance::Shared& child) {

  // 1. 获取子节点的 Props
  auto childProps = std::dynamic_pointer_cast<const facebook::react::ViewProps>(
      child->getProps());

  if (!childProps) {
    return false;  // 非 View 组件，无需检查
  }

  const auto& yogaStyle = childProps->yogaStyle;

  // 2. 检查 alignSelf
  // alignSelf != Auto 需要真正的 Flex 容器支持
  auto alignSelf = yogaStyle.alignSelf();
  if (alignSelf != facebook::yoga::Align::Auto) {
    LOG(INFO) << "[ViewComponentInstance] childNeedsFlexNode: child tag="
              << child->getTag()
              << " has alignSelf=" << static_cast<int>(alignSelf)
              << " -> need FlexNode";
    return true;
  }

  // 3. 可选：检查其他需要 Flex 容器的子项属性
  // 例如：flexGrow, flexShrink, flexBasis 在某些场景下也可能需要
  // 当前先只检查 alignSelf，后续可扩展

  return false;
}

void ViewComponentInstance::upgradeToFlexNode() {
  // 0. 前置检查
  if (m_useFlexNode) {
    LOG(INFO) << "[ViewComponentInstance] upgradeToFlexNode: already using FlexNode, tag="
              << getTag();
    return;
  }

  if (!m_customNode) {
    LOG(ERROR) << "[ViewComponentInstance] upgradeToFlexNode: m_customNode is null, tag="
               << getTag();
    return;
  }

  LOG(INFO) << "[ViewComponentInstance] upgradeToFlexNode: starting upgrade, tag="
            << getTag()
            << ", children count=" << m_children.size();

  // 1. 收集当前所有子节点的 ArkUINode 引用
  std::vector<ArkUINode*> childNodes;
  childNodes.reserve(m_children.size());

  for (const auto& child : m_children) {
    childNodes.push_back(&child->getLocalRootArkUINode());
  }

  // 2. 从 CustomNode 移除所有子节点
  for (auto* childNode : childNodes) {
    m_customNode->removeChild(*childNode);
  }

  // 3. 创建新的 FlexNode
  m_flexNode = std::make_unique<FlexNode>(m_arkUINodeCtx);
  m_flexNode->setFlexNodeDelegate(this);

  LOG(INFO) << "[ViewComponentInstance] upgradeToFlexNode: FlexNode created, handle="
            << reinterpret_cast<uintptr_t>(m_flexNode->getArkUINodeHandle());

  // 4. 将子节点迁移到 FlexNode（保持原有顺序）
  for (size_t i = 0; i < childNodes.size(); i++) {
    m_flexNode->insertChild(*childNodes[i], i);
  }

  // 5. 释放 CustomNode
  m_customNode.reset();

  // 6. 更新状态标志
  m_useFlexNode = true;

  LOG(INFO) << "[ViewComponentInstance] upgradeToFlexNode: completed, tag="
            << getTag()
            << ", migrated " << childNodes.size() << " children";
}

// ========== 修改现有方法 ==========

void ViewComponentInstance::onChildInserted(
    ComponentInstance::Shared const& childComponentInstance,
    std::size_t index) {

  // ===== 新增：动态升级检查 =====
  // 在插入子节点之前，检查是否需要升级为 FlexNode
  if (!m_useFlexNode && childNeedsFlexNode(childComponentInstance)) {
    upgradeToFlexNode();
  }
  // ===== 新增结束 =====

  // 原有逻辑保持不变
  CppComponentInstance::onChildInserted(childComponentInstance, index);

  if (m_props->removeClippedSubviews && !m_parent.expired()) {
    return;
  }

  insertChildToCurrentNode(
      childComponentInstance->getLocalRootArkUINode(), index);
}

// getCurrentNode, insertChildToCurrentNode, removeChildFromCurrentNode 保持不变
// 它们已经能够根据 m_useFlexNode 选择正确的节点
```

### 12.4 执行流程图

```
┌────────────────────────────────────────────────────────────────┐
│                    onChildInserted(child, index)               │
└────────────────────────────────────────────────────────────────┘
                              │
                              ▼
                    ┌─────────────────┐
                    │ m_useFlexNode?  │
                    └─────────────────┘
                              │
              ┌───────────────┴───────────────┐
              │ false                         │ true
              ▼                               ▼
    ┌──────────────────────┐        ┌──────────────────┐
    │ childNeedsFlexNode() │        │ 直接插入子节点    │
    └──────────────────────┘        │ (FlexNode 支持   │
              │                     │  alignSelf)      │
      ┌───────┴───────┐             └──────────────────┘
      │ true          │ false
      ▼               ▼
┌───────────────┐  ┌──────────────────┐
│ upgradeToFlex │  │ 直接插入子节点    │
│ Node()        │  │ (CustomNode)     │
└───────────────┘  └──────────────────┘
      │
      ▼
┌─────────────────────────────────────┐
│ 1. 收集现有子节点                    │
│ 2. 从 CustomNode 移除子节点          │
│ 3. 创建 FlexNode                    │
│ 4. 迁移子节点到 FlexNode            │
│ 5. 释放 CustomNode                  │
│ 6. m_useFlexNode = true             │
└─────────────────────────────────────┘
      │
      ▼
┌──────────────────┐
│ 插入新子节点      │
│ (到 FlexNode)    │
└──────────────────┘
```

### 12.5 关键点说明

| 关键点 | 说明 |
|--------|------|
| **检查时机** | 在 `onChildInserted` 开头，实际插入子节点之前 |
| **检查条件** | `!m_useFlexNode && childNeedsFlexNode(child)` |
| **升级原子性** | 升级过程中先移除所有子节点，再迁移，保证不丢失 |
| **顺序保持** | 迁移时按原有顺序插入，保证渲染顺序不变 |
| **单向升级** | 只支持 CustomNode → FlexNode，不支持降级 |
| **一次性升级** | 第一个需要 FlexNode 的子节点触发升级，后续子节点直接插入 |

### 12.6 测试场景

```javascript
// 测试场景 1：初始渲染时有 alignSelf
function Test1() {
  return (
    <View style={styles.container}>
      <View style={{ alignSelf: 'center', width: 100, height: 50 }} />
    </View>
  );
}
// 预期：container 在第一个子节点插入时升级为 FlexNode

// 测试场景 2：动态添加有 alignSelf 的子节点
function Test2() {
  const [show, setShow] = useState(false);
  return (
    <View style={styles.container}>
      <Button onPress={() => setShow(true)} title="Add" />
      {show && <View style={{ alignSelf: 'center', width: 100, height: 50 }} />}
    </View>
  );
}
// 预期：点击按钮后，container 升级为 FlexNode，Button 被迁移

// 测试场景 3：深层嵌套
function Test3() {
  return (
    <View style={styles.a}>
      <View style={styles.b}>
        <View style={styles.c}>
          <View style={{ alignSelf: 'center', width: 100, height: 50 }} />
        </View>
      </View>
    </View>
  );
}
// 预期：只有 styles.c 对应的 View 升级为 FlexNode，a 和 b 保持 CustomNode

// 测试场景 4：多个子节点，部分有 alignSelf
function Test4() {
  return (
    <View style={styles.container}>
      <View style={{ width: 100, height: 50, backgroundColor: 'red' }} />
      <View style={{ alignSelf: 'center', width: 100, height: 50 }} />
      <View style={{ width: 100, height: 50, backgroundColor: 'blue' }} />
    </View>
  );
}
// 预期：第二个子节点插入时触发升级，第一个子节点被迁移，第三个直接插入 FlexNode
```

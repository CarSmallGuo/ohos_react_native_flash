---
title: ComponentInstance 基础开发模板
impact: CRITICAL
tags: component, template, arkui, development
---

# ComponentInstance 基础开发模板

## Quick Pattern

### ✅ 正确的 ComponentInstance 实现

```cpp
// MyComponentInstance.h
#pragma once
#include "RNOH/CppComponentInstance.h"
#include "RNOH/arkui/StackNode.h"

namespace rnoh {

class MyComponentInstance 
    : public CppComponentInstance<facebook::react::MyComponentShadowNode> {
 public:
  MyComponentInstance(Context context);
  
  // 必须实现：返回根 ArkUI 节点
  ArkUINode& getLocalRootArkUINode() override {
    return m_stackNode;
  }
  
  // Props 更新处理
  void onPropsChanged(SharedConcreteProps const& props) override;
  
  // 子节点插入处理
  void onChildInserted(
      ComponentInstance::Shared const& childComponentInstance,
      std::size_t index) override;
  
  // 子节点移除处理
  void onChildRemoved(
      ComponentInstance::Shared const& childComponentInstance) override;
  
 private:
  StackNode m_stackNode;
};

} // namespace rnoh
```

```cpp
// MyComponentInstance.cpp
#include "MyComponentInstance.h"

namespace rnoh {

MyComponentInstance::MyComponentInstance(Context context)
    : CppComponentInstance(std::move(context)),
      m_stackNode(m_arkUINodeCtx) {
  // 设置默认属性
  m_stackNode.setBackgroundColor(facebook::react::clearColor());
  
  // 设置代理（用于事件处理）
  m_stackNode.setStackNodeDelegate(this);
}

void MyComponentInstance::onPropsChanged(SharedConcreteProps const& props) {
  CppComponentInstance::onPropsChanged(props);
  
  // 应用 props 到 ArkUI 节点
  if (props->backgroundColor) {
    m_stackNode.setBackgroundColor(*props->backgroundColor);
  }
  
  // 应用通用样式（边框、圆角等）
  m_stackNode.setBorderWidth(props->borderWidth);
  m_stackNode.setBorderRadius(props->borderRadius);
}

void MyComponentInstance::onChildInserted(
    ComponentInstance::Shared const& childComponentInstance,
    std::size_t index) {
  CppComponentInstance::onChildInserted(childComponentInstance, index);
  
  // 插入子节点到 ArkUI
  m_stackNode.insertChild(
      childComponentInstance->getLocalRootArkUINode(), index);
}

void MyComponentInstance::onChildRemoved(
    ComponentInstance::Shared const& childComponentInstance) {
  CppComponentInstance::onChildRemoved(childComponentInstance);
  
  // 从 ArkUI 移除子节点
  m_stackNode.removeChild(childComponentInstance->getLocalRootArkUINode());
}

} // namespace rnoh
```

### ❌ 常见错误

```cpp
// ❌ 错误 1: 没有实现 getLocalRootArkUINode()
class MyComponentInstance : public CppComponentInstance<...> {
  // 编译错误：纯虚函数未实现
};

// ❌ 错误 2: ArkUINode 使用错误的构造方式
MyComponentInstance::MyComponentInstance(Context context)
    : CppComponentInstance(std::move(context)),
      m_stackNode() {  // ❌ 没有传递 m_arkUINodeCtx
}

// ❌ 错误 3: 忘记调用父类方法
void MyComponentInstance::onPropsChanged(SharedConcreteProps const& props) {
  // ❌ 没有调用 CppComponentInstance::onPropsChanged(props);
  m_stackNode.setBackgroundColor(*props->backgroundColor);
}

// ❌ 错误 4: 没有在 insertChild 中插入 ArkUI 节点
void MyComponentInstance::onChildInserted(...) {
  CppComponentInstance::onChildInserted(childComponentInstance, index);
  // ❌ 忘记调用 m_stackNode.insertChild()
}
```

## When to Use

- 开发新的原生组件支持 Direct Binding
- 将现有组件迁移到 Direct Binding
- 理解 ComponentInstance 的生命周期和方法

## Prerequisites

- 了解 C++ 基础和面向对象编程
- 了解 React Native 的 Props、State、EventEmitter 概念
- 熟悉 ArkUI C-API 或参考 [component-arkui-node.md](./component-arkui-node.md)

## Step-by-Step

### 1. 创建头文件

```cpp
// MyComponentInstance.h
#pragma once
#include "RNOH/CppComponentInstance.h"
#include "RNOH/arkui/StackNode.h"  // 或其他 ArkUI 节点类型

namespace rnoh {

class MyComponentInstance 
    : public CppComponentInstance<facebook::react::MyComponentShadowNode> {
 public:
  MyComponentInstance(Context context);
  
  ArkUINode& getLocalRootArkUINode() override;
  
  void onPropsChanged(SharedConcreteProps const& props) override;
  
  void onChildInserted(
      ComponentInstance::Shared const& childComponentInstance,
      std::size_t index) override;
  
  void onChildRemoved(
      ComponentInstance::Shared const& childComponentInstance) override;
  
 private:
  StackNode m_stackNode;  // 选择合适的 ArkUI 节点类型
};

} // namespace rnoh
```

**要点**:
- 继承 `CppComponentInstance<YourShadowNode>`
- 选择合适的 ArkUI 节点类型（StackNode, ImageNode, TextNode 等）
- 声明为私有成员变量

### 2. 实现构造函数

```cpp
MyComponentInstance::MyComponentInstance(Context context)
    : CppComponentInstance(std::move(context)),
      m_stackNode(m_arkUINodeCtx) {  // ⚠️ 必须传递 m_arkUINodeCtx
  
  // 设置默认属性
  m_stackNode.setBackgroundColor(facebook::react::clearColor());
  
  // 设置事件代理（如果需要）
  m_stackNode.setStackNodeDelegate(this);
  
  // 其他初始化
  LOG(INFO) << "MyComponentInstance created, tag=" << getTag();
}
```

**要点**:
- 调用父类构造函数，传递 `std::move(context)`
- ArkUI 节点构造时必须传递 `m_arkUINodeCtx`
- 设置默认属性和代理

### 3. 实现 getLocalRootArkUINode()

```cpp
ArkUINode& MyComponentInstance::getLocalRootArkUINode() override {
  return m_stackNode;
}
```

**简单直接**: 返回你的根 ArkUI 节点引用。

### 4. 实现 Props 更新

```cpp
void MyComponentInstance::onPropsChanged(SharedConcreteProps const& props) {
  // ⚠️ 必须先调用父类方法
  CppComponentInstance::onPropsChanged(props);
  
  // 应用自定义 props
  if (props->backgroundColor) {
    m_stackNode.setBackgroundColor(*props->backgroundColor);
  }
  
  // 应用通用样式（ViewProps）
  m_stackNode.setBorderWidth(props->borderWidth);
  m_stackNode.setBorderRadius(props->borderRadius);
  m_stackNode.setOpacity(props->opacity);
  
  // 应用布局相关属性（如果需要）
  // 注意：Direct Binding 模式下布局由 ArkUI 自动计算
  
  LOG(INFO) << "Props updated for tag=" << getTag();
}
```

**要点**:
- **必须**先调用 `CppComponentInstance::onPropsChanged(props)`
- 处理可选属性时检查是否有值
- 布局属性通常不需要手动应用（ArkUI 自动处理）

### 5. 实现子节点管理

```cpp
void MyComponentInstance::onChildInserted(
    ComponentInstance::Shared const& childComponentInstance,
    std::size_t index) {
  // ⚠️ 必须先调用父类方法
  CppComponentInstance::onChildInserted(childComponentInstance, index);
  
  // 插入到 ArkUI 节点
  m_stackNode.insertChild(
      childComponentInstance->getLocalRootArkUINode(), index);
  
  LOG(INFO) << "Child inserted: parent=" << getTag()
            << " child=" << childComponentInstance->getTag()
            << " index=" << index;
}

void MyComponentInstance::onChildRemoved(
    ComponentInstance::Shared const& childComponentInstance) {
  // ⚠️ 必须先调用父类方法
  CppComponentInstance::onChildRemoved(childComponentInstance);
  
  // 从 ArkUI 节点移除
  m_stackNode.removeChild(childComponentInstance->getLocalRootArkUINode());
  
  LOG(INFO) << "Child removed: parent=" << getTag()
            << " child=" << childComponentInstance->getTag();
}
```

**要点**:
- **必须**先调用父类方法（维护 m_children 数组）
- 然后操作 ArkUI 节点
- 添加日志便于调试

### 6. 注册组件

```cpp
// YourPackage.cpp
std::unique_ptr<facebook::react::ComponentDescriptorProviderRegistry>
YourPackage::createComponentDescriptorProviderRegistry() {
  return facebook::react::ComponentDescriptorProviderRegistry{
      {"MyComponent", 
       facebook::react::concreteComponentDescriptorProvider<
           facebook::react::MyComponentDescriptor>()}
  };
}

std::vector<facebook::react::ComponentDescriptorRegistry::Shared>
YourPackage::createComponentDescriptorRegistries() {
  return {
      std::make_shared<facebook::react::ComponentDescriptorRegistry>(
          createComponentDescriptorProviderRegistry())
  };
}

// ComponentInstanceFactoryDelegate 实现
class YourComponentInstanceFactoryDelegate 
    : public ComponentInstanceFactoryDelegate {
 public:
  ComponentInstance::Shared create(
      ComponentInstance::Context ctx) override {
    if (ctx.componentName == "MyComponent") {
      return std::make_shared<MyComponentInstance>(std::move(ctx));
    }
    return nullptr;
  }
};
```

## Common Pitfalls

### ❌ Pitfall 1: 忘记传递 m_arkUINodeCtx
```cpp
// ❌ 错误
m_stackNode()  // 使用默认构造

// ✅ 正确
m_stackNode(m_arkUINodeCtx)
```

### ❌ Pitfall 2: 不调用父类方法
```cpp
// ❌ 错误
void onPropsChanged(SharedConcreteProps const& props) override {
  m_stackNode.setBackgroundColor(*props->backgroundColor);
  // 忘记调用父类方法
}

// ✅ 正确
void onPropsChanged(SharedConcreteProps const& props) override {
  CppComponentInstance::onPropsChanged(props);  // 先调用父类
  m_stackNode.setBackgroundColor(*props->backgroundColor);
}
```

### ❌ Pitfall 3: 忘记插入 ArkUI 子节点
```cpp
// ❌ 错误：只更新了 m_children，但 ArkUI 树未更新
void onChildInserted(...) override {
  CppComponentInstance::onChildInserted(childComponentInstance, index);
  // 忘记调用 m_stackNode.insertChild()
}

// ✅ 正确
void onChildInserted(...) override {
  CppComponentInstance::onChildInserted(childComponentInstance, index);
  m_stackNode.insertChild(
      childComponentInstance->getLocalRootArkUINode(), index);
}
```

### ❌ Pitfall 4: 在 Direct Binding 模式下手动计算布局
```cpp
// ❌ 错误：Direct Binding 模式下不需要手动设置 layout
void onPropsChanged(SharedConcreteProps const& props) override {
  CppComponentInstance::onPropsChanged(props);
  // ❌ 不要手动设置位置和尺寸
  m_stackNode.setPosition(x, y);
  m_stackNode.setSize(width, height);
}

// ✅ 正确：让 ArkUI 自动布局
void onPropsChanged(SharedConcreteProps const& props) override {
  CppComponentInstance::onPropsChanged(props);
  // 只设置样式属性，布局由 ArkUI 计算
  m_stackNode.setBackgroundColor(*props->backgroundColor);
}
```

## Related Skills

- [component-arkui-node.md](./component-arkui-node.md) - ArkUI 节点使用指南
- [component-props-handling.md](./component-props-handling.md) - Props 处理详解
- [component-event-handling.md](./component-event-handling.md) - 事件处理
- [arch-overview.md](./arch-overview.md) - 架构理解

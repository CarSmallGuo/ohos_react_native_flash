# React Native for OpenHarmony SDK 版本兼容性说明

## 概述

本项目支持多 targetSdkVersion，不同 SDK 版本下部分 RN 特性能力有所不同。本文档梳理了各主要特性在不同 SDK 版本下的支持情况及降级方案，供开发者参考。

**当前配置**：
- compatibleSdkVersion（最低兼容版本）：`5.0.0(12)`
- targetSdkVersion（目标版本）：`6.0.0(20)`
## 主要特性支持矩阵

| 特性分类 | 功能名称 | SDK 5.0.0(12) ~ 5.0.2(14) | SDK 5.0.3(15) ~ 5.1.1(19) | SDK 6.0.0(20+) | 说明 |
|----------|----------|------------------|------------------|----------------|------|
| 弹窗 | 键盘避让距离 | ❌ | ✅ | ✅ | SDK 5.0.3(15+) 支持 setKeyboardAvoidDistance |
| 触摸事件 | 精细拦截模式 | ❌ | ❌ | ✅ | SDK 6.0.0(20+) 支持 HTM_BLOCK_DESCENDANTS |
| 动画 | 高精度帧同步 | ❌ | ❌ | ✅ | SDK 6.0.0(20+) 使用 OH_DisplaySoloist |
| 动画 | 智能帧率优化 | ❌ | ❌ | ✅ | SDK 6.0.0(20+) 支持动态帧率计算 |
| 渲染 | UIContext 作用域任务 | ❌ | ❌ | ✅ | SDK 6.0.0(20+) 支持 OH_ArkUI_RunTaskInScope |
| 基础功能 | 组件渲染 | ✅ | ✅ | ✅ | 全版本支持 |
| 基础功能 | 事件处理 | ✅ | ✅ | ✅ | 全版本支持 |

## 详细说明

### 1. 弹窗键盘避让（SDK 5.0.3(15+)）

**功能**：Dialog/Modal 弹窗自动避让软键盘

- **SDK 5.0.3(15) 及以上**：支持 `setKeyboardAvoidDistance`，弹窗可设置与键盘的避让距离。
- **SDK 5.0.3(15) 以下**：不支持该能力，键盘可能遮挡弹窗内容。

**相关代码**：[ArkUIDialogHandler.cpp](../../packages/tester/harmony/react_native_openharmony/src/main/cpp/RNOH/arkui/ArkUIDialogHandler.cpp)

### 2. 触摸事件精细拦截（SDK 6.0.0(20+)）

**功能**：精细控制触摸事件在组件树中的传递

- **SDK 6.0.0(20) 及以上**：支持 `HTM_BLOCK_DESCENDANTS` 模式，可阻止子组件接收触摸事件。
- **SDK 6.0.0(20) 以下**：降级为 `HTM_NONE`，触摸事件会穿透到子组件。

**影响场景**：嵌套可点击组件时的事件处理

**相关代码**：[CppComponentInstance.h](../../packages/tester/harmony/react_native_openharmony/src/main/cpp/RNOH/CppComponentInstance.h)

### 3. 动画能力（SDK 6.0.0(20+)）

**功能**：高精度帧同步和智能帧率优化

- **SDK 6.0.0(20) 及以上**：
  - 使用 `OH_DisplaySoloist` 实现高精度帧同步
  - 通过 `getMinAcceptableFrameRate` 进行智能帧率计算，根据动画节点需求动态优化
  - 支持 `setExpectedFrameRateRange` 精确控制帧率范围（0-120fps）
  - 动画流畅度和性能达到最佳
- **SDK 6.0.0(20) 以下**：
  - 降级为 `requestAnimationFrame` 机制
  - 无动态帧率优化能力，流畅度受限

**影响场景**：Animated API 动画、手势动画

**相关代码**：
- [NativeAnimatedTurboModule.cpp](../../packages/tester/harmony/react_native_openharmony/src/main/cpp/RNOHCorePackage/TurboModules/Animated/NativeAnimatedTurboModule.cpp)
- [AnimatedNodesManager.cpp](../../packages/tester/harmony/react_native_openharmony/src/main/cpp/RNOHCorePackage/TurboModules/Animated/AnimatedNodesManager.cpp)

### 4. UIContext 作用域任务（SDK 6.0.0(20+)）

**功能**：在指定 UIContext 作用域内执行 ArkUI 操作

- **SDK 6.0.0(20) 及以上**：支持 `OH_ArkUI_RunTaskInScope`，可在正确的 UI 上下文中执行节点操作。
- **SDK 6.0.0(20) 以下**：直接调用 NativeNodeApi，无上下文隔离。

**影响场景**：多窗口/多 Surface 场景下的组件创建和属性设置

**相关代码**：
- [NodeApi.cpp](../../packages/tester/harmony/react_native_openharmony/src/main/cpp/RNOH/arkui/NodeApi.cpp)
- [DynamicArkUILoader.cpp](../../packages/tester/harmony/react_native_openharmony/src/main/cpp/RNOH/arkui/DynamicArkUILoader.cpp)

## 降级方案说明

所有涉及新 SDK 版本的特性，均通过版本检测（`IsAtLeastApiXX()`）自动降级：

| 特性 | SDK 6.0.0(20+) 实现 | 低版本降级方案 |
|------|---------------------|---------------|
| 动画帧同步与优化 | OH_DisplaySoloist + 智能帧率计算 | requestAnimationFrame（无帧率优化） |
| 触摸拦截 | HTM_BLOCK_DESCENDANTS | HTM_NONE（透传） |
| UIContext 任务 | OH_ArkUI_RunTaskInScope | 直接调用 NativeNodeApi |
| 键盘避让 | setKeyboardAvoidDistance | 无（功能不可用） |

## 版本配置建议

### 新项目
```json5
{
  "compatibleSdkVersion": "5.0.0(12)",
  "targetSdkVersion": "6.0.0(20)"
}
```
- 建议 targetSdkVersion >= 6.0.0(20)，以获得最佳体验

### 需要兼容老设备的项目
```json5
{ 
  "compatibleSdkVersion": "5.0.0(12)",
  "targetSdkVersion": "5.0.3(15)"
}
```
- 可兼容 SDK 5.0.0(12+)，但部分高级特性会自动降级



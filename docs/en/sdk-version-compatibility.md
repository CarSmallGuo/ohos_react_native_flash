# React Native for OpenHarmony SDK Version Compatibility

## Overview

This project supports multiple targetSdkVersion configurations. Different SDK versions may have varying support for certain RN features. This document outlines the support status of major features across different SDK versions and their fallback solutions for developers' reference.

**Current Configuration**:
- compatibleSdkVersion (minimum compatible version): `5.0.0(12)`
- targetSdkVersion (target version): `6.0.0(20)`

## Feature Support Matrix

| Category | Feature | SDK 5.0.0(12) ~ 5.0.2(14) | SDK 5.0.3(15) ~ 5.1.1(19) | SDK 6.0.0(20+) | Notes |
|----------|---------|------------------|------------------|----------------|-------|
| Dialog | Keyboard Avoidance Distance | ❌ | ✅ | ✅ | SDK 5.0.3(15+) supports setKeyboardAvoidDistance |
| Touch Events | Fine-grained Interception Mode | ❌ | ❌ | ✅ | SDK 6.0.0(20+) supports HTM_BLOCK_DESCENDANTS |
| Animation | High-precision Frame Sync | ❌ | ❌ | ✅ | SDK 6.0.0(20+) uses OH_DisplaySoloist |
| Animation | Smart Frame Rate Optimization | ❌ | ❌ | ✅ | SDK 6.0.0(20+) supports dynamic frame rate calculation |
| Rendering | UIContext Scoped Tasks | ❌ | ❌ | ✅ | SDK 6.0.0(20+) supports OH_ArkUI_RunTaskInScope |
| Core | Component Rendering | ✅ | ✅ | ✅ | Supported in all versions |
| Core | Event Handling | ✅ | ✅ | ✅ | Supported in all versions |

## Detailed Description

### 1. Dialog Keyboard Avoidance (SDK 5.0.3(15+))

**Feature**: Automatic keyboard avoidance for Dialog/Modal popups

- **SDK 5.0.3(15) and above**: Supports `setKeyboardAvoidDistance`, allowing dialogs to set the avoidance distance from the keyboard.
- **Below SDK 5.0.3(15)**: This capability is not supported, and the keyboard may cover dialog content.

**Related Code**: [ArkUIDialogHandler.cpp](../../packages/tester/harmony/react_native_openharmony/src/main/cpp/RNOH/arkui/ArkUIDialogHandler.cpp)

### 2. Fine-grained Touch Event Interception (SDK 6.0.0(20+))

**Feature**: Fine-grained control over touch event propagation in the component tree

- **SDK 6.0.0(20) and above**: Supports `HTM_BLOCK_DESCENDANTS` mode, which can prevent child components from receiving touch events.
- **Below SDK 6.0.0(20)**: Falls back to `HTM_NONE`, allowing touch events to pass through to child components.

**Affected Scenarios**: Event handling with nested clickable components

**Related Code**: [CppComponentInstance.h](../../packages/tester/harmony/react_native_openharmony/src/main/cpp/RNOH/CppComponentInstance.h)

### 3. Animation Capabilities (SDK 6.0.0(20+))

**Feature**: High-precision frame synchronization and smart frame rate optimization

- **SDK 6.0.0(20) and above**:
  - Uses `OH_DisplaySoloist` for high-precision frame synchronization
  - Performs smart frame rate calculation via `getMinAcceptableFrameRate`, dynamically optimizing based on animation node requirements
  - Supports `setExpectedFrameRateRange` for precise frame rate control (0-120fps)
  - Achieves optimal animation smoothness and performance
- **Below SDK 6.0.0(20)**:
  - Falls back to `requestAnimationFrame` mechanism
  - No dynamic frame rate optimization capability, limited smoothness

**Affected Scenarios**: Animated API animations, gesture animations

**Related Code**:
- [NativeAnimatedTurboModule.cpp](../../packages/tester/harmony/react_native_openharmony/src/main/cpp/RNOHCorePackage/TurboModules/Animated/NativeAnimatedTurboModule.cpp)
- [AnimatedNodesManager.cpp](../../packages/tester/harmony/react_native_openharmony/src/main/cpp/RNOHCorePackage/TurboModules/Animated/AnimatedNodesManager.cpp)

### 4. UIContext Scoped Tasks (SDK 6.0.0(20+))

**Feature**: Execute ArkUI operations within a specified UIContext scope

- **SDK 6.0.0(20) and above**: Supports `OH_ArkUI_RunTaskInScope`, allowing node operations to be executed in the correct UI context.
- **Below SDK 6.0.0(20)**: Directly calls NativeNodeApi without context isolation.

**Affected Scenarios**: Component creation and property setting in multi-window/multi-Surface scenarios

**Related Code**:
- [NodeApi.cpp](../../packages/tester/harmony/react_native_openharmony/src/main/cpp/RNOH/arkui/NodeApi.cpp)
- [DynamicArkUILoader.cpp](../../packages/tester/harmony/react_native_openharmony/src/main/cpp/RNOH/arkui/DynamicArkUILoader.cpp)

## Fallback Solutions

All features involving new SDK versions are automatically downgraded through version detection (`IsAtLeastApiXX()`):

| Feature | SDK 6.0.0(20+) Implementation | Fallback for Lower Versions |
|---------|-------------------------------|----------------------------|
| Animation Frame Sync & Optimization | OH_DisplaySoloist + Smart frame rate calculation | requestAnimationFrame (no frame rate optimization) |
| Touch Interception | HTM_BLOCK_DESCENDANTS | HTM_NONE (pass-through) |
| UIContext Tasks | OH_ArkUI_RunTaskInScope | Direct NativeNodeApi calls |
| Keyboard Avoidance | setKeyboardAvoidDistance | None (feature unavailable) |

## Version Configuration Recommendations

### New Projects
```json5
{
  "compatibleSdkVersion": "5.0.0(12)",
  "targetSdkVersion": "6.0.0(20)"
}
```
- It is recommended to set targetSdkVersion >= 6.0.0(20) for the best experience

### Projects Requiring Legacy Device Compatibility
```json5
{ 
  "compatibleSdkVersion": "5.0.0(12)",
  "targetSdkVersion": "5.0.3(15)"
}
```
- Compatible with SDK 5.0.0(12+), but some advanced features will be automatically downgraded

# React Native 0.76 Box Shadow 和 Filter Style Props 实现分析

## 1. 概述

本文档基于 [React Native 0.76 发布博客](https://reactnative.dev/blog/2024/10/23/release-0.76-new-architecture) 中的 **Box Shadow and Filter style props** 章节，以及官方文档 [Shadow Props](https://reactnative.dev/docs/0.77/shadow-props) 和 [View Style Props](https://reactnative.dev/docs/0.76/view-style-props)，详细分析 React Native Android 和 iOS 分支如何实现这些新架构专属的样式属性。

### 1.1 React Native 中的 3 种 Shadow API

根据官方文档，React Native 提供了 **3 种阴影 API**：

| API | 类型 | 平台支持 | 说明 |
|-----|------|---------|------|
| `boxShadow` | View style prop | iOS + Android | 符合 Web 规范的阴影实现，功能最完整 |
| `dropShadow` | filter 函数 | **仅 Android** | 作为 filter 的一部分，基于 alpha mask |
| 传统 shadow props | 原生映射 | 部分跨平台 | shadowColor/shadowOffset/shadowOpacity/shadowRadius |

### 1.2 boxShadow vs dropShadow 区别

| 特性 | boxShadow | dropShadow |
|------|-----------|------------|
| 存在形式 | 独立 style prop | filter 函数的一部分 |
| 平台支持 | **iOS + Android** | **仅 Android** |
| 阴影投射方式 | 围绕 border box 投射（无论内容如何） | Alpha mask（仅非零 alpha 像素投射阴影） |
| inset 支持 | ✅ 支持 | ❌ 不支持 |
| spreadDistance | ✅ 支持 | ❌ 不支持 |

### 1.3 平台限制

| 平台 | boxShadow 限制 | filter 限制 |
|------|---------------|-------------|
| **Android** | 外阴影 API 28+，内阴影 API 29+ | blur/dropShadow 需 **API 31+ (Android 12)** |
| **iOS** | 基础支持 iOS 13+ | **仅支持 brightness 和 opacity** |

> **官方说明**：iOS 的 filter 由于性能和规范合规性问题，目前仅支持 brightness 和 opacity。官方正在探索使用 **SwiftUI 替代 UIKit** 来实现更完整的滤镜支持。

---

## 2. 架构总览

### 2.1 数据流向

```
JavaScript (style props)
       ↓
  C++ 共享层 (Props 解析)
       ↓
  ┌────────┴────────┐
  ↓                 ↓
Android          iOS
(Kotlin/Java)    (Objective-C)
  ↓                 ↓
Canvas           Core Graphics
渲染              渲染
```

### 2.2 关键架构特点

- **仅支持 Fabric 新架构**：两个属性均为新架构专属，旧架构 (Paper) 不支持
- **跨平台共享层**：C++ 定义数据结构和 Props 解析逻辑
- **平台独立渲染**：Android 使用 Canvas API，iOS 使用 Core Graphics

---

## 3. Android 实现分析

### 3.1 boxShadow 实现

#### 3.1.1 核心文件

| 文件 | 行数 | 功能 |
|------|------|------|
| `OutsetBoxShadowDrawable.kt` | 164 | 外阴影绘制 |
| `InsetBoxShadowDrawable.kt` | 188 | 内阴影绘制 |
| `BoxShadow.kt` | 62 | 数据类和解析 |
| `BoxShadowBorderRadius.kt` | 30 | 圆角调整算法 |
| `BackgroundStyleApplicator.kt` (部分) | ~70 | 阴影应用逻辑 |

#### 3.1.2 技术实现

**外阴影 (OutsetBoxShadowDrawable)**：
```kotlin
// 使用 BlurMaskFilter 实现高斯模糊
shadowPaint.maskFilter = BlurMaskFilter(
    FilterHelper.sigmaToRadius(blurRadius * BLUR_RADIUS_SIGMA_SCALE),
    BlurMaskFilter.Blur.NORMAL
)

// 使用 clipOutPath 裁剪视图内部，避免阴影覆盖内容
canvas.clipOutPath(viewPath)
canvas.drawRoundRect(shadowRect, adjustedRadii, shadowPaint)
```

**内阴影 (InsetBoxShadowDrawable)**：
```kotlin
// 使用 drawDoubleRoundRect 绘制"甜甜圈"形状 (需要 API 29+)
canvas.drawDoubleRoundRect(outerRect, ZERO_RADII, innerRect, innerRadii, shadowPaint)
```

#### 3.1.3 SDK 版本要求

| 功能 | 最低 SDK | Android 版本 |
|------|---------|--------------|
| 外阴影 | API 28 | Android 9.0 Pie |
| 内阴影 | API 29 | Android 10.0 Q |

### 3.2 filter 实现

#### 3.2.1 核心文件

| 文件 | 行数 | 功能 |
|------|------|------|
| `FilterHelper.kt` | 402 | 完整的滤镜效果实现 |
| `BaseViewManager.java` (部分) | ~10 | Props 设置入口 |

#### 3.2.2 支持的滤镜类型

| 滤镜 | 实现方式 | 最低 SDK |
|------|---------|---------|
| brightness | ColorMatrix | 所有 |
| contrast | ColorMatrix | 所有 |
| grayscale | ColorMatrix | 所有 |
| sepia | ColorMatrix | 所有 |
| saturate | ColorMatrix | 所有 |
| hueRotate | ColorMatrix | 所有 |
| invert | ColorMatrix | 所有 |
| opacity | ColorMatrix | 所有 |
| blur | RenderEffect | API 31+ |
| dropShadow | RenderEffect | API 31+ |

#### 3.2.3 技术实现

**颜色矩阵滤镜** (API 21+)：
```kotlin
// 亮度滤镜示例
private fun createBrightnessColorMatrix(amount: Float): ColorMatrix {
    val matrix = ColorMatrix()
    matrix.setScale(amount, amount, amount, 1f)
    return matrix
}
```

**RenderEffect 滤镜** (API 31+)：
```kotlin
// 模糊滤镜
RenderEffect.createBlurEffect(radius, radius, Shader.TileMode.DECAL)

// DropShadow 滤镜 - 组合多个效果
val offsetEffect = RenderEffect.createOffsetEffect(offsetX, offsetY)
val colorEffect = RenderEffect.createColorFilterEffect(BlendModeColorFilter(color, BlendMode.SRC_IN), offsetEffect)
val blurEffect = RenderEffect.createBlurEffect(radius, radius, colorEffect, Shader.TileMode.DECAL)
RenderEffect.createBlendModeEffect(blurEffect, identity, BlendMode.SRC_OVER)
```

---

## 4. iOS 实现分析

### 4.1 boxShadow 实现

#### 4.1.1 核心文件

| 文件 | 行数 | 功能 |
|------|------|------|
| `RCTBoxShadow.mm` | 302 | 阴影渲染核心实现 |
| `RCTBoxShadow.h` | 22 | 头文件声明 |
| `RCTViewComponentView.mm` (部分) | ~30 | 视图更新和 Layer 管理 |

#### 4.1.2 技术实现

**渲染流程**：
1. 检测 Props 变化 → 触发 `invalidateLayer`
2. 计算边界框 (`RCTGetBoundingRect`)
3. 生成 UIImage (`RCTGetBoxShadowImage`)
4. 设置为 CALayer.contents

**外阴影渲染**：
```objc
// 使用 CGContextSetShadowWithColor 设置阴影
CGContextSetShadowWithColor(context, CGSizeMake(offsetX, offsetY), blurRadius, color);

// 在屏幕外绘制 shadowRect 来投射阴影
CGContextAddPath(context, shadowRectPath);
CGContextFillPath(context);

// 使用 kCGBlendModeClear 清除视图内部区域
CGContextSetBlendMode(context, kCGBlendModeClear);
CGContextFillPath(context);
```

**内阴影渲染**：
```objc
// 使用 Even-Odd 裁剪创建"甜甜圈"区域
CGContextAddRect(context, outerRect);
CGContextAddRect(context, outerRect);
CGContextAddPath(context, innerPath);
CGContextEOClip(context);  // Even-Odd 裁剪
```

#### 4.1.3 性能优化

- **图像缓存**：阴影渲染为 UIImage 并缓存到 `CALayer.contents`
- **条件渲染**：仅当 `!boxShadow.empty()` 时创建 layer
- **离屏绘制**：shadowRect 在屏幕外绘制，避免闪烁

### 4.2 filter 实现

#### 4.2.1 核心代码位置

| 文件 | 行数 | 功能 |
|------|------|------|
| `RCTViewComponentView.mm` (部分) | ~55 | filter 处理逻辑 |

#### 4.2.2 技术实现

**重要限制**：iOS 的 filter 实现非常有限，仅支持 `brightness` 和 `opacity`。

```objc
// filter 实现 - 仅支持 brightness 和 opacity
if (!_props->filter.empty()) {
    float multiplicativeBrightness = 1;
    for (const auto &primitive : _props->filter) {
        if (std::holds_alternative<Float>(primitive.parameters)) {
            if (primitive.type == FilterType::Brightness) {
                multiplicativeBrightness *= std::get<Float>(primitive.parameters);
            } else if (primitive.type == FilterType::Opacity) {
                self.layer.opacity *= std::get<Float>(primitive.parameters);
            }
        }
    }
    
    // 使用 multiplyBlendMode 实现亮度效果
    _filterLayer.compositingFilter = @"multiplyBlendMode";
    _filterLayer.backgroundColor = [UIColor colorWithRed:multiplicativeBrightness
                                                   green:multiplicativeBrightness
                                                    blue:multiplicativeBrightness
                                                   alpha:self.layer.opacity].CGColor;
}
```

---

## 5. C++ 共享层实现

### 5.1 核心文件

| 文件 | 行数 | 功能 |
|------|------|------|
| `BoxShadow.h` | 26 | BoxShadow 数据结构 |
| `Filter.h` | 76 | Filter 数据结构和类型枚举 |
| `conversions.h` (部分) | ~192 | Props 解析 (fromRawValue) |
| `BaseViewProps.cpp/h` (部分) | ~30 | Props 定义和初始化 |

### 5.2 数据结构定义

**BoxShadow**：
```cpp
struct BoxShadow {
    Float offsetX{};          // 水平偏移
    Float offsetY{};          // 垂直偏移
    Float blurRadius{};       // 模糊半径
    Float spreadDistance{};   // 扩散距离
    SharedColor color{};      // 颜色
    bool inset{};             // 是否内阴影
};
```

**FilterFunction**：
```cpp
enum class FilterType {
    Blur, Brightness, Contrast, Grayscale, HueRotate,
    Invert, Opacity, Saturate, Sepia, DropShadow
};

struct FilterFunction {
    FilterType type{};
    std::variant<Float, DropShadowParams> parameters{};
};
```

---

## 6. 代码量统计

### 6.1 Android 分支

| 类别 | 文件 | 行数 |
|------|------|------|
| **boxShadow** | OutsetBoxShadowDrawable.kt | 164 |
| | InsetBoxShadowDrawable.kt | 188 |
| | BoxShadow.kt | 62 |
| | BoxShadowBorderRadius.kt | 30 |
| | BackgroundStyleApplicator.kt (相关部分) | ~70 |
| | BaseViewManager.java (相关部分) | ~5 |
| **boxShadow 小计** | | **~519** |
| **filter** | FilterHelper.kt | 402 |
| | BaseViewManager.java (相关部分) | ~10 |
| **filter 小计** | | **~412** |
| **Android 总计** | | **~931** |

### 6.2 iOS 分支

| 类别 | 文件 | 行数 |
|------|------|------|
| **boxShadow** | RCTBoxShadow.mm | 302 |
| | RCTBoxShadow.h | 22 |
| | RCTViewComponentView.mm (boxShadow 部分) | ~30 |
| **boxShadow 小计** | | **~354** |
| **filter** | RCTViewComponentView.mm (filter 部分) | ~55 |
| **filter 小计** | | **~55** |
| **iOS 总计** | | **~409** |

### 6.3 C++ 共享层

| 类别 | 文件 | 行数 |
|------|------|------|
| 数据结构 | BoxShadow.h | 26 |
| | Filter.h | 76 |
| Props 解析 | conversions.h (相关部分) | ~192 |
| Props 定义 | BaseViewProps.cpp/h (相关部分) | ~30 |
| **C++ 共享层总计** | | **~324** |

### 6.4 总体代码量汇总

| 平台/层 | boxShadow | filter | 总计 |
|---------|-----------|--------|------|
| **Android** | ~519 行 | ~412 行 | **~931 行** |
| **iOS** | ~354 行 | ~55 行 | **~409 行** |
| **C++ 共享层** | ~152 行 | ~172 行 | **~324 行** |
| **总计** | **~1025 行** | **~639 行** | **~1664 行** |

---

## 7. 平台实现对比

### 7.1 boxShadow 对比

| 方面 | Android | iOS |
|------|---------|-----|
| **渲染 API** | Canvas + BlurMaskFilter | Core Graphics + CGContext |
| **图像缓存** | ❌ 每次重绘 | ✅ UIImage 缓存 |
| **模糊实现** | BlurMaskFilter | CGContextSetShadowWithColor |
| **内阴影技术** | drawDoubleRoundRect | Even-Odd 裁剪 |
| **最低版本** | API 28/29 | iOS 13+ |
| **代码量** | ~519 行 | ~354 行 |

### 7.2 filter 对比

| 方面 | Android | iOS |
|------|---------|-----|
| **支持滤镜数** | 10 种 | 2 种 (brightness, opacity) |
| **颜色滤镜** | ✅ 全部支持 | ❌ 仅 brightness |
| **blur 支持** | ✅ API 31+ (Android 12) | ❌ 不支持 |
| **dropShadow** | ✅ API 31+ (Android 12) | ❌ 不支持 |
| **实现复杂度** | 高 (ColorMatrix + RenderEffect) | 低 (简单叠加层) |
| **代码量** | ~412 行 | ~55 行 |

> **注意**：dropShadow 与 boxShadow 的关键区别在于 dropShadow 是基于 **alpha mask** 的，只有非零 alpha 值的像素才会投射阴影；而 boxShadow 会围绕元素的 border box 投射阴影，无论内容如何。

### 7.3 性能对比

| 方面 | Android | iOS |
|------|---------|-----|
| **初始渲染** | 较快 | 较慢 (生成 UIImage) |
| **重绘性能** | 中等 (每次重绘) | 快 (使用缓存) |
| **内存占用** | 较低 | 较高 (图像缓存) |
| **动画性能** | 中等 | 高 (GPU 合成) |

---

## 8. 使用示例

### 8.1 boxShadow

```typescript
// 基础外阴影
<View style={{
    boxShadow: [{
        offsetX: 2,
        offsetY: 2,
        blurRadius: 8,
        spreadDistance: 1,
        color: 'rgba(0,0,0,0.3)'
    }]
}} />

// 内阴影 (Android 10+)
<View style={{
    boxShadow: [{
        offsetX: 2,
        offsetY: 2,
        blurRadius: 5,
        inset: true,
        color: 'rgba(0,0,0,0.5)'
    }]
}} />
```

### 8.2 filter

```typescript
// 亮度滤镜 (全平台)
<View style={{
    filter: [{ brightness: 1.2 }]
}} />

// 模糊滤镜 (仅 Android 12+)
<View style={{
    filter: [{ blur: 5 }]
}} />

// 组合滤镜
<View style={{
    filter: [
        { saturate: 1.5 },
        { brightness: 1.1 },
        { contrast: 1.2 }
    ]
}} />
```

---

## 9. 结论

### 9.1 Android 实现特点
- **功能完整**：boxShadow 和 filter 均有完整实现
- **版本碎片化**：不同功能需要不同 SDK 版本
- **代码量大**：约 931 行，特别是 filter 实现复杂

### 9.2 iOS 实现特点
- **boxShadow 完整**：使用 Core Graphics 实现，支持图像缓存
- **filter 有限**：仅支持 brightness 和 opacity（官方正在探索 SwiftUI 方案）
- **代码量小**：约 409 行，实现相对简洁

### 9.3 跨平台一致性
- **boxShadow**：两平台功能基本一致，视觉效果接近
- **filter**：**严重不一致**，iOS 缺少大部分滤镜支持
- **dropShadow**：**仅 Android 支持**，iOS 需使用 boxShadow 替代

### 9.4 传统 Shadow Props 说明

除了新的 boxShadow 和 filter，React Native 还保留了传统的 shadow props：

| 属性 | Android | iOS | 说明 |
|------|---------|-----|------|
| `shadowColor` | ✅ API 28+ | ✅ | 阴影颜色 |
| `shadowOffset` | ❌ | ✅ | 阴影偏移 |
| `shadowOpacity` | ❌ | ✅ | 阴影透明度 |
| `shadowRadius` | ❌ | ✅ | 阴影模糊半径 |
| `elevation` | ✅ | ❌ | Android 原生高度阴影 |

> **推荐**：如果只需要简单的阴影效果，传统 shadow props 直接映射到原生 API，性能更好。对于复杂阴影需求（多阴影、内阴影、spread），使用 boxShadow。

---

## 10. 鸿蒙 (HarmonyOS) 平台支持分析

### 10.1 ArkUI Shadow API 能力

根据 ArkUI C-API 和项目代码分析，鸿蒙使用 `NODE_CUSTOM_SHADOW` 属性实现阴影效果。

**ArkUI shadow 方法签名**（ArkTS）：
```typescript
.shadow({
  offsetX: number,    // 水平偏移
  offsetY: number,    // 垂直偏移  
  radius: number,     // 模糊半径
  color: Color,       // 阴影颜色
  type?: ShadowType   // 阴影类型 (可选)
})
```

**当前 RNOH 实现**（[ArkUINode.cpp](file:///d:/C/RN771101/packages/tester/harmony/react_native_openharmony/src/main/cpp/RNOH/arkui/ArkUINode.cpp#L422-L455)）：
```cpp
ArkUI_NumberValue shadowValue[] = {
    {.f32 = shadowRadiusInPx},    // 模糊半径
    {.i32 = 0},                    // 类型
    {.f32 = offsetXInPx},          // X偏移
    {.f32 = offsetYInPx},          // Y偏移
    {.i32 = 0},                    // 填充
    {.u32 = shadowColorValue},     // 颜色
    {.u32 = 0}};                   // 填充
```

#### 10.1.1 Shadow Props 支持情况

| 属性 | ArkUI 支持 | RNOH 实现 | 说明 |
|------|-----------|----------|------|
| `shadowColor` | ✅ | ✅ | 阴影颜色 |
| `shadowOffset` | ✅ | ✅ | 偏移 (width/height → offsetX/offsetY) |
| `shadowOpacity` | ✅ | ✅ | 通过 alpha 通道计算 |
| `shadowRadius` | ✅ | ✅ | 模糊半径 |
| `elevation` | ❌ | ❌ | Android 专属，ArkUI 无对应 |

#### 10.1.2 boxShadow 支持情况

| 属性 | ArkUI 支持 | RNOH 实现 | 说明 |
|------|-----------|----------|------|
| `offsetX` | ✅ | ❌ | ArkUI 支持，boxShadow 未实现 |
| `offsetY` | ✅ | ❌ | ArkUI 支持，boxShadow 未实现 |
| `blurRadius` | ✅ | ❌ | ArkUI 支持，boxShadow 未实现 |
| `spreadDistance` | **❌** | ❌ | **ArkUI 不支持** spread 扩散 |
| `color` | ✅ | ❌ | ArkUI 支持，boxShadow 未实现 |
| `inset` | **❌** | ❌ | **ArkUI 不支持**内阴影 |

> **结论**：鸿蒙 ArkUI 的 shadow API **不支持 `spreadDistance` 和 `inset`**，因此即使实现 boxShadow，也无法达到 Android/iOS 的完整功能。

### 10.2 ArkUI Filter/图像效果 API 能力

ArkUI 提供了丰富的图像效果通用属性：

**ArkUI 图像效果 API**（ArkTS）：
```typescript
// 模糊效果
.blur(value: number)              // 前景模糊
.backdropBlur(value: number)      // 背景模糊

// 颜色效果
.grayscale(value: number)         // 灰度 (0-1)
.brightness(value: number)        // 亮度
.contrast(value: number)          // 对比度
.saturate(value: number)          // 饱和度
.invert(value: number)            // 反色 (0-1)
.sepia(value: number)             // 褐色 (0-1)
.hueRotate(value: number|string)  // 色相旋转 (deg)

// 其他效果
.colorBlend(value: Color)         // 颜色叠加
.shadow(options: ShadowOptions)   // 阴影
```

#### 10.2.1 Filter 参数支持情况

| Filter 类型 | ArkUI API | RNOH 实现 | 说明 |
|-------------|-----------|----------|------|
| `blur` | ✅ `blur()` | ⚠️ 仅 Image | [ImageNode.cpp](file:///d:/C/RN771101/packages/tester/harmony/react_native_openharmony/src/main/cpp/RNOH/arkui/ImageNode.cpp#L129-L134) 中用于 `blurRadius` |
| `brightness` | ✅ `brightness()` | ❌ 未实现 | ArkUI 支持 |
| `contrast` | ✅ `contrast()` | ❌ 未实现 | ArkUI 支持 |
| `grayscale` | ✅ `grayscale()` | ❌ 未实现 | ArkUI 支持 |
| `saturate` | ✅ `saturate()` | ❌ 未实现 | ArkUI 支持 |
| `hueRotate` | ✅ `hueRotate()` | ❌ 未实现 | ArkUI 支持 |
| `invert` | ✅ `invert()` | ❌ 未实现 | ArkUI 支持 |
| `sepia` | ✅ `sepia()` | ❌ 未实现 | ArkUI 支持 |
| `opacity` | ✅ `opacity()` | ✅ | 通过 NODE_OPACITY 实现 |
| `dropShadow` | ⚠️ 需组合 | ❌ 未实现 | 需使用 shadow + blur 组合实现 |

### 10.3 鸿蒙平台实现建议

#### 10.3.1 可完整实现的功能

基于 ArkUI 能力，以下功能可以实现：

| 功能 | 实现方式 | 优先级 |
|------|---------|--------|
| 传统 shadow props | ✅ 已实现 | - |
| filter: brightness | 使用 `brightness()` | 高 |
| filter: contrast | 使用 `contrast()` | 高 |
| filter: grayscale | 使用 `grayscale()` | 高 |
| filter: saturate | 使用 `saturate()` | 高 |
| filter: hueRotate | 使用 `hueRotate()` | 中 |
| filter: invert | 使用 `invert()` | 中 |
| filter: sepia | 使用 `sepia()` | 中 |
| filter: blur | 使用 `blur()` | 高 |
| filter: opacity | 使用 `opacity()` | 高 |

#### 10.3.2 无法完整实现的功能

| 功能 | 原因 | 替代方案 |
|------|------|---------|
| boxShadow.spreadDistance | ArkUI 不支持 spread | 无，需忽略该参数 |
| boxShadow.inset | ArkUI 不支持内阴影 | 无，需忽略 inset 阴影 |
| filter: dropShadow | 需组合实现，效果有限 | 使用 boxShadow 替代 |

### 10.4 三平台对比总结

| 功能 | Android | iOS | HarmonyOS |
|------|---------|-----|-----------|
| **传统 shadow props** |
| shadowColor | ✅ API 28+ | ✅ | ✅ |
| shadowOffset | ❌ | ✅ | ✅ |
| shadowOpacity | ❌ | ✅ | ✅ (通过 alpha) |
| shadowRadius | ❌ | ✅ | ✅ |
| elevation | ✅ | ❌ | ❌ |
| **boxShadow** |
| offsetX/offsetY | ✅ | ✅ | ⚠️ 可实现 |
| blurRadius | ✅ | ✅ | ⚠️ 可实现 |
| spreadDistance | ✅ | ✅ | **❌ 不支持** |
| color | ✅ | ✅ | ⚠️ 可实现 |
| inset | ✅ API 29+ | ✅ | **❌ 不支持** |
| **filter** |
| brightness | ✅ | ✅ | ⚠️ 可实现 |
| opacity | ✅ | ✅ | ✅ 已实现 |
| contrast | ✅ | ❌ | ⚠️ 可实现 |
| grayscale | ✅ | ❌ | ⚠️ 可实现 |
| saturate | ✅ | ❌ | ⚠️ 可实现 |
| hueRotate | ✅ | ❌ | ⚠️ 可实现 |
| invert | ✅ | ❌ | ⚠️ 可实现 |
| sepia | ✅ | ❌ | ⚠️ 可实现 |
| blur | ✅ API 31+ | ❌ | ⚠️ 可实现 |
| dropShadow | ✅ API 31+ | ❌ | ⚠️ 有限支持 |

> **说明**：⚠️ 表示 ArkUI 原生支持但 RNOH 尚未实现

---

## 11. 鸿蒙平台实现方案

基于 ArkUI C-API 能力分析，本章提供 boxShadow 和 filter 在鸿蒙平台的具体实现方案。

### 11.1 Filter 实现方案

#### 11.1.1 ArkUI C-API 可用属性

根据 OpenHarmony 文档，以下 C-API 属性可用于实现 filter 效果：

| Filter 类型 | ArkUI C-API 属性 | 值类型 | 值范围 | 说明 |
|-------------|-----------------|--------|--------|------|
| `blur` | `NODE_BLUR` | float | >= 0 | 模糊半径 (vp) |
| `brightness` | `NODE_BRIGHTNESS` | float | >= 0 | 1.0 为原始亮度 |
| `contrast` | `NODE_CONTRAST` | float | >= 0 | 1.0 为原始对比度 |
| `grayscale` | `NODE_GRAYSCALE` | float | 0-1 | 0 无效果，1 完全灰度 |
| `saturate` | `NODE_SATURATE` | float | >= 0 | 1.0 为原始饱和度 |
| `invert` | `NODE_INVERT` | float | 0-1 | 0 无效果，1 完全反色 |
| `sepia` | `NODE_SEPIA` | float | 0-1 | 0 无效果，1 完全褐色 |
| `hueRotate` | `NODE_HUE_ROTATE` | float | 任意 | 色相旋转角度 (deg) |
| `opacity` | `NODE_OPACITY` | float | 0-1 | 透明度 |

#### 11.1.2 ArkUINode 新增方法

在 [ArkUINode.h](file:///d:/C/RN771101/packages/tester/harmony/react_native_openharmony/src/main/cpp/RNOH/arkui/ArkUINode.h) 中新增以下方法声明：

```cpp
// ===== Filter Effect Methods =====
/**
 * @brief Sets blur effect on the node
 * @param blurRadius Blur radius in vp (>= 0)
 * @return Reference to this node for method chaining
 */
ArkUINode& setBlur(facebook::react::Float blurRadius);

/**
 * @brief Sets brightness effect on the node
 * @param brightness Brightness multiplier (1.0 = original)
 * @return Reference to this node for method chaining
 */
ArkUINode& setBrightness(facebook::react::Float brightness);

/**
 * @brief Sets contrast effect on the node
 * @param contrast Contrast multiplier (1.0 = original)
 * @return Reference to this node for method chaining
 */
ArkUINode& setContrast(facebook::react::Float contrast);

/**
 * @brief Sets grayscale effect on the node
 * @param grayscale Grayscale level (0-1)
 * @return Reference to this node for method chaining
 */
ArkUINode& setGrayscale(facebook::react::Float grayscale);

/**
 * @brief Sets saturation effect on the node
 * @param saturate Saturation multiplier (1.0 = original)
 * @return Reference to this node for method chaining
 */
ArkUINode& setSaturate(facebook::react::Float saturate);

/**
 * @brief Sets invert effect on the node
 * @param invert Invert level (0-1)
 * @return Reference to this node for method chaining
 */
ArkUINode& setInvert(facebook::react::Float invert);

/**
 * @brief Sets sepia effect on the node
 * @param sepia Sepia level (0-1)
 * @return Reference to this node for method chaining
 */
ArkUINode& setSepia(facebook::react::Float sepia);

/**
 * @brief Sets hue rotate effect on the node
 * @param hueRotate Rotation angle in degrees
 * @return Reference to this node for method chaining
 */
ArkUINode& setHueRotate(facebook::react::Float hueRotate);

/**
 * @brief Resets all filter effects to default
 * @return Reference to this node for method chaining
 */
ArkUINode& resetFilters();
```

#### 11.1.3 ArkUINode 方法实现

在 [ArkUINode.cpp](file:///d:/C/RN771101/packages/tester/harmony/react_native_openharmony/src/main/cpp/RNOH/arkui/ArkUINode.cpp) 中新增实现：

```cpp
ArkUINode& ArkUINode::setBlur(facebook::react::Float blurRadius) {
  ArkUI_NumberValue value[] = {{.f32 = static_cast<float>(blurRadius)}};
  ArkUI_AttributeItem item = {value, sizeof(value) / sizeof(ArkUI_NumberValue)};
  m_nodeApi->setAttribute(m_nodeHandle, NODE_BLUR, &item);
  return *this;
}

ArkUINode& ArkUINode::setBrightness(facebook::react::Float brightness) {
  ArkUI_NumberValue value[] = {{.f32 = static_cast<float>(brightness)}};
  ArkUI_AttributeItem item = {value, sizeof(value) / sizeof(ArkUI_NumberValue)};
  m_nodeApi->setAttribute(m_nodeHandle, NODE_BRIGHTNESS, &item);
  return *this;
}

ArkUINode& ArkUINode::setContrast(facebook::react::Float contrast) {
  ArkUI_NumberValue value[] = {{.f32 = static_cast<float>(contrast)}};
  ArkUI_AttributeItem item = {value, sizeof(value) / sizeof(ArkUI_NumberValue)};
  m_nodeApi->setAttribute(m_nodeHandle, NODE_CONTRAST, &item);
  return *this;
}

ArkUINode& ArkUINode::setGrayscale(facebook::react::Float grayscale) {
  ArkUI_NumberValue value[] = {{.f32 = static_cast<float>(grayscale)}};
  ArkUI_AttributeItem item = {value, sizeof(value) / sizeof(ArkUI_NumberValue)};
  m_nodeApi->setAttribute(m_nodeHandle, NODE_GRAYSCALE, &item);
  return *this;
}

ArkUINode& ArkUINode::setSaturate(facebook::react::Float saturate) {
  ArkUI_NumberValue value[] = {{.f32 = static_cast<float>(saturate)}};
  ArkUI_AttributeItem item = {value, sizeof(value) / sizeof(ArkUI_NumberValue)};
  m_nodeApi->setAttribute(m_nodeHandle, NODE_SATURATE, &item);
  return *this;
}

ArkUINode& ArkUINode::setInvert(facebook::react::Float invert) {
  ArkUI_NumberValue value[] = {{.f32 = static_cast<float>(invert)}};
  ArkUI_AttributeItem item = {value, sizeof(value) / sizeof(ArkUI_NumberValue)};
  m_nodeApi->setAttribute(m_nodeHandle, NODE_INVERT, &item);
  return *this;
}

ArkUINode& ArkUINode::setSepia(facebook::react::Float sepia) {
  ArkUI_NumberValue value[] = {{.f32 = static_cast<float>(sepia)}};
  ArkUI_AttributeItem item = {value, sizeof(value) / sizeof(ArkUI_NumberValue)};
  m_nodeApi->setAttribute(m_nodeHandle, NODE_SEPIA, &item);
  return *this;
}

ArkUINode& ArkUINode::setHueRotate(facebook::react::Float hueRotate) {
  ArkUI_NumberValue value[] = {{.f32 = static_cast<float>(hueRotate)}};
  ArkUI_AttributeItem item = {value, sizeof(value) / sizeof(ArkUI_NumberValue)};
  m_nodeApi->setAttribute(m_nodeHandle, NODE_HUE_ROTATE, &item);
  return *this;
}

ArkUINode& ArkUINode::resetFilters() {
  m_nodeApi->resetAttribute(m_nodeHandle, NODE_BLUR);
  m_nodeApi->resetAttribute(m_nodeHandle, NODE_BRIGHTNESS);
  m_nodeApi->resetAttribute(m_nodeHandle, NODE_CONTRAST);
  m_nodeApi->resetAttribute(m_nodeHandle, NODE_GRAYSCALE);
  m_nodeApi->resetAttribute(m_nodeHandle, NODE_SATURATE);
  m_nodeApi->resetAttribute(m_nodeHandle, NODE_INVERT);
  m_nodeApi->resetAttribute(m_nodeHandle, NODE_SEPIA);
  m_nodeApi->resetAttribute(m_nodeHandle, NODE_HUE_ROTATE);
  return *this;
}
```

#### 11.1.4 CppComponentInstance 集成

在 [CppComponentInstance.h](file:///d:/C/RN771101/packages/tester/harmony/react_native_openharmony/src/main/cpp/RNOH/CppComponentInstance.h) 的 `onPropsChanged` 方法中添加 filter 处理逻辑：

```cpp
// Filter handling in onPropsChanged
if (props->filter != old->filter) {
  applyFilters(localRoot, props->filter);
}

// Add helper method
void applyFilters(ArkUINode& node, const std::vector<FilterFunction>& filters) {
  // Reset all filters first
  node.resetFilters();
  
  if (filters.empty()) {
    return;
  }
  
  for (const auto& filterFunc : filters) {
    switch (filterFunc.type) {
      case FilterType::Blur:
        if (std::holds_alternative<Float>(filterFunc.parameters)) {
          node.setBlur(std::get<Float>(filterFunc.parameters));
        }
        break;
      case FilterType::Brightness:
        if (std::holds_alternative<Float>(filterFunc.parameters)) {
          node.setBrightness(std::get<Float>(filterFunc.parameters));
        }
        break;
      case FilterType::Contrast:
        if (std::holds_alternative<Float>(filterFunc.parameters)) {
          node.setContrast(std::get<Float>(filterFunc.parameters));
        }
        break;
      case FilterType::Grayscale:
        if (std::holds_alternative<Float>(filterFunc.parameters)) {
          node.setGrayscale(std::get<Float>(filterFunc.parameters));
        }
        break;
      case FilterType::Saturate:
        if (std::holds_alternative<Float>(filterFunc.parameters)) {
          node.setSaturate(std::get<Float>(filterFunc.parameters));
        }
        break;
      case FilterType::Invert:
        if (std::holds_alternative<Float>(filterFunc.parameters)) {
          node.setInvert(std::get<Float>(filterFunc.parameters));
        }
        break;
      case FilterType::Sepia:
        if (std::holds_alternative<Float>(filterFunc.parameters)) {
          node.setSepia(std::get<Float>(filterFunc.parameters));
        }
        break;
      case FilterType::HueRotate:
        if (std::holds_alternative<Float>(filterFunc.parameters)) {
          node.setHueRotate(std::get<Float>(filterFunc.parameters));
        }
        break;
      case FilterType::Opacity:
        if (std::holds_alternative<Float>(filterFunc.parameters)) {
          node.setOpacity(std::get<Float>(filterFunc.parameters));
        }
        break;
      case FilterType::DropShadow:
        // DropShadow 需特殊处理，见 11.1.5 节
        LOG(WARNING) << "DropShadow filter is not fully supported on HarmonyOS";
        break;
      default:
        LOG(WARNING) << "Unknown filter type: " << static_cast<int>(filterFunc.type);
        break;
    }
  }
}
```

#### 11.1.5 DropShadow 完整功能分析

**dropShadow 参数定义**（[Filter.h](file:///d:/C/RN771101/packages/react-native/packages/react-native/ReactCommon/react/renderer/graphics/Filter.h#L33-L40)）：
```cpp
struct DropShadowParams {
  Float offsetX{};           // X 偏移量
  Float offsetY{};           // Y 偏移量
  Float standardDeviation{}; // 标准差（模糊程度）
  SharedColor color{};       // 阴影颜色
};
```

**dropShadow 与 boxShadow 核心区别**：

| 特性 | boxShadow | dropShadow |
|------|-----------|------------|
| **阴影投射基准** | 组件的 border box（矩形边界） | Alpha mask（非零透明度像素） |
| **透明区域处理** | 透明区域也会有阴影 | 透明区域不投射阴影 |
| **典型应用** | 卡片、按钮的矩形阴影 | 不规则图形、文字、图标的轮廓阴影 |
| **inset 支持** | ✅ 支持 | ❌ 不支持 |
| **spreadDistance** | ✅ 支持 | ❌ 不支持 |

**dropShadow 渲染原理**（Android 实现参考）：
```kotlin
// Android FilterHelper.kt - dropShadow 需要组合多个 RenderEffect
// 1. 创建偏移效果
val offsetEffect = RenderEffect.createOffsetEffect(offsetX, offsetY)
// 2. 创建颜色滤镜（将原图变成阴影颜色）
val colorEffect = RenderEffect.createColorFilterEffect(
    BlendModeColorFilter(color, BlendMode.SRC_IN), offsetEffect)
// 3. 创建模糊效果
val blurEffect = RenderEffect.createBlurEffect(
    radius, radius, colorEffect, Shader.TileMode.DECAL)
// 4. 将阴影与原图混合
RenderEffect.createBlendModeEffect(blurEffect, identity, BlendMode.SRC_OVER)
```

**鸿蒙无法实现 dropShadow 的原因**：

1. **无 Alpha Mask 渲染 API**：ArkUI 的 `NODE_CUSTOM_SHADOW` 是围绕组件边界框投射，无法基于像素透明度
2. **无 RenderEffect 等效 API**：ArkUI C-API 没有类似 Android RenderEffect 的组合式图像处理能力
3. **无法获取组件渲染内容**：无法在 C++ 层获取组件的渲染位图进行后处理

**可行的降级方案**：

| 方案 | 效果 | 推荐度 |
|------|------|--------|
| 忽略 dropShadow | 无阴影效果 | ⭐⭐ |
| 降级为 boxShadow | 矩形阴影（视觉差异大） | ⭐ |
| 记录警告 + 忽略 | 开发者知晓限制 | ⭐⭐⭐ (推荐) |

**推荐实现**：
```cpp
case FilterType::DropShadow:
  // dropShadow 需要基于 alpha mask 渲染，ArkUI 不支持
  // 降级处理：记录警告，不应用效果
  if (std::holds_alternative<DropShadowParams>(filterFunc.parameters)) {
    auto& params = std::get<DropShadowParams>(filterFunc.parameters);
    LOG(WARNING) << "filter: dropShadow is not supported on HarmonyOS. "
                 << "DropShadow requires alpha-mask rendering which ArkUI does not provide. "
                 << "Consider using boxShadow as an alternative (with visual differences).";
  }
  break;
```

### 11.2 BoxShadow 实现方案

#### 11.2.1 ArkUI C-API 能力限制

| 属性 | ArkUI 支持 | 说明 |
|------|-----------|------|
| `offsetX` | ✅ | 通过 `NODE_CUSTOM_SHADOW` 第 3 个参数 |
| `offsetY` | ✅ | 通过 `NODE_CUSTOM_SHADOW` 第 4 个参数 |
| `blurRadius` | ✅ | 通过 `NODE_CUSTOM_SHADOW` 第 1 个参数 |
| `color` | ✅ | 通过 `NODE_CUSTOM_SHADOW` 第 6 个参数 |
| `spreadDistance` | **❌ 不支持** | ArkUI 无对应参数 |
| `inset` | **❌ 不支持** | ArkUI 无内阴影 API |

#### 11.2.2 尺寸单位转换说明

**问题**：`offsetX`, `offsetY`, `blurRadius` 涉及尺寸计算，需要从逻辑像素 (dp/vp) 转换为物理像素 (px)。

**现有实现参考**（[ArkUINode.cpp#L439-441](file:///d:/C/RN771101/packages/tester/harmony/react_native_openharmony/src/main/cpp/RNOH/arkui/ArkUINode.cpp#L439-L441)）：
```cpp
// 传统 shadow props 已正确处理 pointScaleFactor
float offsetXInPx = shadowOffset.width * pointScaleFactor;
float offsetYInPx = shadowOffset.height * pointScaleFactor;
float shadowRadiusInPx = shadowRadius * pointScaleFactor;
```

**boxShadow 实现需同样处理**：
- `pointScaleFactor` 从 `layoutMetrics.pointScaleFactor` 获取
- 所有尺寸属性 (`offsetX`, `offsetY`, `blurRadius`, `spreadDistance`) 都需乘以 `pointScaleFactor`
- 注意：`spreadDistance` 虽然需要转换，但由于 ArkUI 不支持，最终会被忽略

#### 11.2.3 改进的 Shadow 设置方法

现有 `setShadow` 方法已支持传统 shadow props，需新增 `setBoxShadow` 方法：

```cpp
// ArkUINode.h 新增声明
/**
 * @brief Sets boxShadow style (partial support)
 * @param boxShadow BoxShadow struct from props
 * @param pointScaleFactor Scale factor for converting to pixels
 * @return Reference to this node for method chaining
 * @note spreadDistance and inset are NOT supported by ArkUI
 */
ArkUINode& setBoxShadow(
    const facebook::react::BoxShadow& boxShadow,
    facebook::react::Float pointScaleFactor);

/**
 * @brief Sets multiple boxShadows (only first is applied)
 * @param boxShadows Vector of BoxShadow from props
 * @param pointScaleFactor Scale factor for converting to pixels
 * @return Reference to this node for method chaining
 * @note ArkUI only supports single shadow, first non-inset shadow is used
 */
ArkUINode& setBoxShadows(
    const std::vector<facebook::react::BoxShadow>& boxShadows,
    facebook::react::Float pointScaleFactor);
```

```cpp
// ArkUINode.cpp 实现
ArkUINode& ArkUINode::setBoxShadow(
    const facebook::react::BoxShadow& boxShadow,
    facebook::react::Float pointScaleFactor) {
  // Skip inset shadows - not supported by ArkUI
  if (boxShadow.inset) {
    LOG(WARNING) << "Inset boxShadow is not supported on HarmonyOS, skipping";
    return *this;
  }
  
  // Warn about spreadDistance
  if (boxShadow.spreadDistance != 0) {
    LOG(WARNING) << "BoxShadow spreadDistance is not supported on HarmonyOS, ignored";
  }
  
  // Calculate pixel values
  float offsetXInPx = boxShadow.offsetX * pointScaleFactor;
  float offsetYInPx = boxShadow.offsetY * pointScaleFactor;
  float blurRadiusInPx = boxShadow.blurRadius * pointScaleFactor;
  
  // Get color value
  uint32_t shadowColorValue = 0xff000000; // default black
  if (boxShadow.color) {
    shadowColorValue = *boxShadow.color;
  }
  
  // Set shadow using NODE_CUSTOM_SHADOW
  ArkUI_NumberValue shadowValue[] = {
      {.f32 = blurRadiusInPx},     // 模糊半径
      {.i32 = 0},                   // 类型 (0 = COLOR)
      {.f32 = offsetXInPx},         // X偏移
      {.f32 = offsetYInPx},         // Y偏移
      {.i32 = 0},                   // 填充
      {.u32 = shadowColorValue},    // 颜色 (ARGB)
      {.u32 = 0}};                  // 填充
  ArkUI_AttributeItem shadowItem = {
      .value = shadowValue,
      .size = sizeof(shadowValue) / sizeof(ArkUI_NumberValue)};
  m_nodeApi->setAttribute(m_nodeHandle, NODE_CUSTOM_SHADOW, &shadowItem);
  
  return *this;
}

ArkUINode& ArkUINode::setBoxShadows(
    const std::vector<facebook::react::BoxShadow>& boxShadows,
    facebook::react::Float pointScaleFactor) {
  if (boxShadows.empty()) {
    // Reset shadow
    m_nodeApi->resetAttribute(m_nodeHandle, NODE_CUSTOM_SHADOW);
    return *this;
  }
  
  // ArkUI only supports single shadow
  // Find first non-inset shadow
  for (const auto& shadow : boxShadows) {
    if (!shadow.inset) {
      return setBoxShadow(shadow, pointScaleFactor);
    }
  }
  
  // All shadows are inset, log warning
  LOG(WARNING) << "All boxShadows are inset type, which is not supported on HarmonyOS";
  return *this;
}
```

#### 11.2.4 多阴影叠加规范说明

**CSS box-shadow 规范要求**（[CSS Backgrounds Level 3](https://drafts.csswg.org/css-backgrounds/#box-shadow)）：

1. **语法支持多阴影**：`box-shadow: <shadow>#`，`#` 表示可逗号分隔多个值
2. **绘制顺序**：第一个阴影在最上层（最接近用户），后续阴影依次在下层
3. **叠加效果**：多阴影可组合实现复杂效果（如发光、多层立体感）

**React Native 数据结构**（[BaseViewProps.h](file:///d:/C/RN771101/packages/react-native/packages/react-native/ReactCommon/react/renderer/components/view/BaseViewProps.h#L69)）：
```cpp
std::vector<BoxShadow> boxShadow{};  // 数组，支持多个阴影
```

**典型使用场景**：
```typescript
// 多阴影叠加示例 - 新拟态设计
<View style={{
  boxShadow: [
    // 第一个阴影（最上层）：亮色高光
    { offsetX: -5, offsetY: -5, blurRadius: 10, color: 'rgba(255,255,255,0.8)' },
    // 第二个阴影（下层）：暗色阴影
    { offsetX: 5, offsetY: 5, blurRadius: 10, color: 'rgba(0,0,0,0.3)' }
  ]
}} />
```

**ArkUI 限制**：
- `NODE_CUSTOM_SHADOW` 是**单值属性**，仅能设置一个阴影
- **无 C-API 支持多阴影叠加**

**鸿蒙实现策略**：
- 仅应用第一个非 inset 阴影
- 忽略的阴影数量应记录警告日志

### 11.3 无法实现的功能

以下功能由于 ArkUI C-API 限制，**无法在鸿蒙平台实现**：

| 功能 | 原因 | C-API 缺失说明 |
|------|------|---------------|
| `boxShadow.spreadDistance` | ArkUI `NODE_CUSTOM_SHADOW` 无 spread 参数 | 仅支持 6 个参数：radius, type, offsetX, offsetY, fill, color |
| `boxShadow.inset` | ArkUI 无内阴影 API | `NODE_CUSTOM_SHADOW` 仅支持外阴影 |
| `filter: dropShadow` | 需要 alpha mask 渲染，ArkUI 不支持 | 无基于透明度蒙版的阴影 API |
| 多阴影叠加 | ArkUI 仅支持单阴影 | `NODE_CUSTOM_SHADOW` 是单值属性 |

### 11.4 实现优先级建议

| 优先级 | 功能 | 工作量 | 说明 |
|--------|------|--------|------|
| **P0** | filter: brightness | 低 | 单行 C-API 调用 |
| **P0** | filter: opacity | 已实现 | - |
| **P0** | filter: blur | 低 | 单行 C-API 调用 |
| **P1** | filter: contrast | 低 | 单行 C-API 调用 |
| **P1** | filter: grayscale | 低 | 单行 C-API 调用 |
| **P1** | filter: saturate | 低 | 单行 C-API 调用 |
| **P2** | filter: hueRotate | 低 | 单行 C-API 调用 |
| **P2** | filter: invert | 低 | 单行 C-API 调用 |
| **P2** | filter: sepia | 低 | 单行 C-API 调用 |
| **P1** | boxShadow (部分) | 中 | 复用现有 shadow 逻辑，忽略不支持参数 |

### 11.5 预估代码量

| 模块 | 新增行数 | 修改行数 |
|------|---------|---------|
| ArkUINode.h (方法声明) | ~50 | 0 |
| ArkUINode.cpp (方法实现) | ~100 | 0 |
| CppComponentInstance.h (filter 处理) | ~80 | ~10 |
| 总计 | **~230** | **~10** |

---

## 12. 参考资料

- [React Native 0.76 发布博客](https://reactnative.dev/blog/2024/10/23/release-0.76-new-architecture)
- [React Native Shadow Props 官方文档](https://reactnative.dev/docs/0.77/shadow-props)
- [React Native View Style Props 官方文档](https://reactnative.dev/docs/0.76/view-style-props)
- [CSS box-shadow 规范](https://drafts.csswg.org/css-backgrounds/#box-shadow)
- [CSS filter 规范](https://www.w3.org/TR/filter-effects-1/)
- [Android BlurMaskFilter](https://developer.android.com/reference/android/graphics/BlurMaskFilter)
- [Android RenderEffect](https://developer.android.com/reference/android/graphics/RenderEffect)
- [Core Graphics Reference](https://developer.apple.com/documentation/coregraphics)
- [HarmonyOS ArkUI 图像效果属性](https://developer.huawei.com/consumer/cn/doc/harmonyos-references/ts-universal-attributes-image-effect)
- [OpenHarmony ArkUI 通用属性](https://gitee.com/openharmony/docs/blob/master/zh-cn/application-dev/reference/apis-arkui/arkui-ts/ts-universal-attributes-image-effect.md)
- [OpenHarmony ArkUI C-API native_node.h](https://gitee.com/openharmony/arkui_ace_engine/blob/master/interfaces/native/native_node.h)

# React Native Android boxShadow 属性实现详解

## 📋 概述

本文档详细分析 React Native Android 中 `boxShadow` 属性从 JavaScript 到原生端的完整实现流程。

---

## 🔄 完整数据流向

```
JavaScript (boxShadow 样式)
  ↓
ViewProps.BOX_SHADOW (常量定义)
  ↓
BaseViewManager.setBoxShadow() (@ReactProp 注解)
  ↓
BackgroundStyleApplicator.setBoxShadow()
  ↓
BoxShadow.parse() (解析为 BoxShadow 数据类)
  ↓
OutsetBoxShadowDrawable / InsetBoxShadowDrawable (绘制实现)
  ↓
Canvas.draw() (最终渲染)
```

---

## 1️⃣ Props 定义层

### ViewProps 常量定义

**文件**: `ViewProps.kt`

```kotlin
public const val BOX_SHADOW: String = "boxShadow"
public const val ELEVATION: String = "elevation"
public const val SHADOW_COLOR: String = "shadowColor"
```

**位置**: 第 139、148、149 行

---

## 2️⃣ 数据结构层

### BoxShadow 数据类

**文件**: `BoxShadow.kt`

```kotlin
public data class BoxShadow(
    val offsetX: Float,              // 必需：水平偏移量 (dp)
    val offsetY: Float,              // 必需：垂直偏移量 (dp)
    @ColorInt val color: Int? = null,           // 可选：阴影颜色，默认黑色
    val blurRadius: Float? = null,              // 可选：模糊半径，默认 0
    val spreadDistance: Float? = null,          // 可选：扩散距离，默认 0
    val inset: Boolean? = null,                 // 可选：是否内阴影，默认 false
)
```

### 解析方法

**文件**: `BoxShadow.kt` (第 28-59 行)

```kotlin
public fun parse(boxShadow: ReadableMap?, context: Context): BoxShadow? {
    if (boxShadow == null ||
        !(boxShadow.hasKey("offsetX") && boxShadow.hasKey("offsetY"))) {
        return null  // offsetX 和 offsetY 是必需的
    }

    val offsetX = boxShadow.getDouble("offsetX").toFloat()
    val offsetY = boxShadow.getDouble("offsetY").toFloat()

    // 1. 颜色解析（支持数字和对象两种格式）
    val color = if (boxShadow.hasKey("color")) {
        when (val type = boxShadow.getType("color")) {
            ReadableType.Number -> boxShadow.getInt("color")
            ReadableType.Map -> ColorPropConverter.getColor(
                boxShadow.getMap("color"), context)
            else -> throw JSApplicationCausedNativeException(
                "Unsupported color type ${type}")
        }
    } else null

    // 2. 可选属性解析
    val blurRadius = if (boxShadow.hasKey("blurRadius"))
        boxShadow.getDouble("blurRadius").toFloat() else null
    val spreadDistance = if (boxShadow.hasKey("spreadDistance"))
        boxShadow.getDouble("spreadDistance").toFloat() else null
    val inset = if (boxShadow.hasKey("inset"))
        boxShadow.getBoolean("inset") else null

    return BoxShadow(offsetX, offsetY, color, blurRadius, spreadDistance, inset)
}
```

**关键点**:
- ✅ `offsetX` 和 `offsetY` 是**必需参数**
- ✅ 颜色支持**数字格式**（如 `0xFF000000`）和**对象格式**（如 `{r: 0, g: 0, b: 0, a: 1}`）
- ✅ 其他参数均为可选，有默认值

---

## 3️⃣ Props 设置层

### BaseViewManager 中的 @ReactProp

**文件**: `BaseViewManager.java`

```java
@ReactProp(name = ViewProps.BOX_SHADOW, customType = "BoxShadow")
public void setBoxShadow(T view, @Nullable ReadableArray shadows) {
    BackgroundStyleApplicator.setBoxShadow(view, shadows);
}
```

**关键点**:
- `@ReactProp` 注解自动处理 JavaScript → Native 的桥接
- `customType = "BoxShadow"` 表示自定义类型
- 接收 `ReadableArray` 类型（支持多个阴影）

### BaseViewManagerDelegate 路由

**文件**: `BaseViewManagerDelegate.kt`

```kotlin
ViewProps.BOX_SHADOW ->
    mViewManager.setBoxShadow(view, value as ReadableArray?)
```

---

## 4️⃣ 应用层

### BackgroundStyleApplicator - 核心应用器

**文件**: `BackgroundStyleApplicator.kt`

#### 方法1: 处理 ReadableArray 输入

**位置**: 第 344-355 行

```kotlin
@JvmStatic
public fun setBoxShadow(view: View, shadows: ReadableArray?): Unit {
    if (shadows == null) {
        BackgroundStyleApplicator.setBoxShadow(view, emptyList())
        return
    }

    // 将 ReadableArray 转换为 List<BoxShadow>
    val shadowStyles = mutableListOf<BoxShadow>()
    for (i in 0..<shadows.size()) {
        shadowStyles.add(
            checkNotNull(BoxShadow.parse(shadows.getMap(i), view.context))
        )
    }
    BackgroundStyleApplicator.setBoxShadow(view, shadowStyles)
}
```

#### 方法2: 核心实现逻辑

**位置**: 第 289-341 行

```kotlin
@JvmStatic
public fun setBoxShadow(view: View, shadows: List<BoxShadow>): Unit {
    // ⚠️ 仅支持 Fabric UI 管理器
    if (ViewUtil.getUIManagerType(view) != UIManagerType.FABRIC) {
        return
    }

    var innerShadows: LayerDrawable? = null  // 内阴影图层
    var outerShadows: LayerDrawable? = null  // 外阴影图层

    val compositeBackgroundDrawable = ensureCompositeBackgroundDrawable(view)
    val borderInsets = compositeBackgroundDrawable.borderInsets
    val borderRadius = compositeBackgroundDrawable.borderRadius

    // 遍历阴影列表（反向遍历以保证正确的层级顺序）
    for (boxShadow in shadows.asReversed()) {
        val offsetX = boxShadow.offsetX
        val offsetY = boxShadow.offsetY
        val color = boxShadow.color ?: Color.BLACK  // 默认黑色
        val blurRadius = boxShadow.blurRadius ?: 0f
        val spreadDistance = boxShadow.spreadDistance ?: 0f
        val inset = boxShadow.inset ?: false

        // 1. 内阴影 (SDK 29+)
        if (inset && Build.VERSION.SDK_INT >= MIN_INSET_BOX_SHADOW_SDK_VERSION) {
            if (innerShadows == null) {
                innerShadows = LayerDrawable(emptyArray())
            }
            innerShadows.addLayer(
                InsetBoxShadowDrawable(
                    context = view.context,
                    borderRadius = borderRadius,
                    borderInsets = borderInsets,  // 需要边框内缩信息
                    shadowColor = color,
                    offsetX = offsetX,
                    offsetY = offsetY,
                    blurRadius = blurRadius,
                    spread = spreadDistance
                )
            )
        }
        // 2. 外阴影 (SDK 28+)
        else if (!inset && Build.VERSION.SDK_INT >= MIN_OUTSET_BOX_SHADOW_SDK_VERSION) {
            if (outerShadows == null) {
                outerShadows = LayerDrawable(emptyArray())
            }
            outerShadows.addLayer(
                OutsetBoxShadowDrawable(
                    context = view.context,
                    borderRadius = borderRadius,
                    shadowColor = color,
                    offsetX = offsetX,
                    offsetY = offsetY,
                    blurRadius = blurRadius,
                    spread = spreadDistance
                )
            )
        }
    }

    // 3. 应用阴影图层到视图背景
    view.background =
        ensureCompositeBackgroundDrawable(view).withNewOuterShadow(outerShadows)
    view.background =
        ensureCompositeBackgroundDrawable(view).withNewInnerShadow(innerShadows)
}
```

**关键点**:
- ⚠️ **仅支持 Fabric 架构**（旧架构不支持）
- ⚠️ **SDK 版本要求**:
  - 外阴影: API 28+ (Android 9.0 Pie)
  - 内阴影: API 29+ (Android 10.0 Q)
- ✅ 支持**多个阴影**叠加
- ✅ 使用 `LayerDrawable` 管理阴影层级

---

## 5️⃣ 渲染层

### OutsetBoxShadowDrawable - 外部阴影

**文件**: `OutsetBoxShadowDrawable.kt`

#### 关键常量

```kotlin
// 模糊半径的标准差系数
private const val BLUR_RADIUS_SIGMA_SCALE = 0.5f

// 标准差 = blur_radius × 0.5（符合高斯模糊的数学定义）
```

#### 核心绘制逻辑

**位置**: 第 82-162 行

```kotlin
override fun draw(canvas: Canvas) {
    // 1. 解析边框半径
    val computedBorderRadii = borderRadius?.resolve(
        layoutDirection,
        context,
        resolutionWidth,
        resolutionHeight
    )

    // 2. 计算阴影矩形
    val spreadExtent = spread.dpToPx()  // 扩散距离转像素
    val shadowRect = RectF(bounds).apply {
        inset(-spreadExtent, -spreadExtent)      // 根据扩散距离扩大
        offset(offsetX.dpToPx(), offsetY.dpToPx()) // 应用偏移
    }

    // 3. 根据是否有圆角分别绘制
    if (computedBorderRadii?.hasRoundedBorders() == true) {
        drawShadowRoundRect(canvas, shadowRect, spreadExtent, computedBorderRadii)
    } else {
        drawShadowRect(canvas, shadowRect)
    }
}
```

#### 圆角阴影绘制

```kotlin
private fun drawShadowRoundRect(
    canvas: Canvas,
    shadowRect: RectF,
    spreadExtent: Float,
    computedBorderRadii: ComputedBorderRadius
) {
    // 1. 裁剪视图内部（避免绘制到视图内部）
    canvas.save()
    val viewBounds = RectF(bounds)
    val viewRadii = computedBorderRadii.toRadiiArray()
    val viewPath = Path().apply {
        addRoundRect(viewBounds, viewRadii, Path.Direction.CW)
    }
    canvas.clipOutPath(viewPath)  // 裁剪掉视图内部

    // 2. 调整圆角半径（根据 spread 距离）
    val adjustedRadii = computedBorderRadii.adjustForSpread(spreadExtent)

    // 3. 绘制圆角矩形阴影
    canvas.drawRoundRect(shadowRect, adjustedRadii, shadowPaint)

    canvas.restore()
}
```

#### 模糊滤镜设置

```kotlin
private val shadowPaint = Paint().apply {
    color = shadowColor
    if (blurRadius > 0) {
        // 使用高斯模糊
        val sigma = blurRadius.dpToPx() * BLUR_RADIUS_SIGMA_SCALE
        maskFilter = BlurMaskFilter(sigma, BlurMaskFilter.Blur.NORMAL)
    }
}
```

---

### InsetBoxShadowDrawable - 内部阴影

**文件**: `InsetBoxShadowDrawable.kt`

**SDK 要求**: Android 10 (API 29+)，因为需要 `Canvas.drawDoubleRoundRect()` API

#### 核心绘制逻辑

**位置**: 第 86-146 行

```kotlin
override fun draw(canvas: Canvas) {
    val computedBorderRadii = computeBorderRadii()
    val computedBorderInsets = computeBorderInsets()

    // 1. 计算 padding box 矩形（内容区域）
    val paddingBoxRect = RectF(
        bounds.left + (computedBorderInsets?.left ?: 0f),
        bounds.top + (computedBorderInsets?.top ?: 0f),
        bounds.right - (computedBorderInsets?.right ?: 0f),
        bounds.bottom - (computedBorderInsets?.bottom ?: 0f)
    )

    // 2. 计算内部阴影矩形
    val spreadExtent = spread.dpToPx()
    val innerRect = RectF(paddingBoxRect).apply {
        inset(spreadExtent, spreadExtent)  // 内缩
        offset(x, y)  // 应用偏移
    }

    // 3. 计算外部模糊矩形
    val blurExtent = blurRadius.dpToPx() * BLUR_RADIUS_SIGMA_SCALE
    val outerRect = RectF(innerRect).apply {
        inset(-blurExtent, -blurExtent)  // 扩大以容纳模糊
        if (spreadExtent < 0) {
            inset(spreadExtent, spreadExtent)
        }
        union(RectF(this).apply { offset(-x, -y) })
    }

    // 4. 裁剪到 padding box
    canvas.save()
    val paddingBoxPath = Path().apply {
        addRoundRect(paddingBoxRect, paddingBoxRadii, Path.Direction.CW)
    }
    canvas.clipPath(paddingBoxPath)

    // 5. 使用 drawDoubleRoundRect 绘制内阴影
    // 原理: 绘制外圆角矩形减去内圆角矩形，形成环形阴影
    canvas.drawDoubleRoundRect(
        outerRect, ZERO_RADII,  // 外矩形（无圆角）
        innerRect, innerRadii,   // 内矩形（有圆角）
        shadowPaint
    )

    canvas.restore()
}
```

**核心技巧**:
- 使用 `drawDoubleRoundRect` 绘制"甜甜圈"形状的环形阴影
- 外矩形半径为 0，内矩形有圆角 → 形成内阴影效果

---

### BoxShadowBorderRadius - 圆角调整算法

**文件**: `BoxShadowBorderRadius.kt` (第 18-29 行)

```kotlin
internal fun adjustRadiusForSpread(radius: Float, spread: Float): Float {
    // 实现 CSS 规范中的半径调整算法
    // 参考: https://drafts.csswg.org/css-backgrounds/#shadow-shape

    val spreadMultiplier = if (radius < abs(spread)) {
        // 当半径小于扩散距离时，使用立方插值平滑过渡
        1 + (radius / abs(spread) - 1).pow(3)
    } else {
        1f  // 正常情况
    }

    // 调整后的半径 = 原半径 + spread × 系数
    return (radius + spread * spreadMultiplier).coerceAtLeast(0f)
}
```

**算法说明**:
- 当 `spread > 0` 时，圆角半径会相应增大
- 当 `spread < 0` 时，圆角半径会相应减小
- 使用立方插值 (`pow(3)`) 实现平滑过渡
- 确保半径不会小于 0

---

## 6️⃣ Elevation 属性（传统阴影）

### Elevation 设置

**文件**: `BaseViewManager.java` (第 245-248 行)

```java
@ReactProp(name = ViewProps.ELEVATION)
public void setElevation(@NonNull T view, float elevation) {
    // 使用 Android 原生的 elevation API
    ViewCompat.setElevation(view, PixelUtil.toPixelFromDIP(elevation));
}
```

### Shadow Color 设置

**文件**: `BaseViewManager.java`

```java
@ReactProp(name = ViewProps.SHADOW_COLOR, defaultInt = Color.BLACK, customType = "Color")
public void setShadowColor(@NonNull T view, int shadowColor) {
    // 仅在 Android 9+ 支持设置阴影颜色
    if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.P) {
        view.setOutlineAmbientShadowColor(shadowColor);  // 环境阴影颜色
        view.setOutlineSpotShadowColor(shadowColor);     // 聚光阴影颜色
    }
}
```

**Elevation vs BoxShadow 对比**:

| 特性 | Elevation | BoxShadow |
|------|-----------|-----------|
| SDK 版本 | 所有版本 | 28+ (外阴影), 29+ (内阴影) |
| 架构要求 | 无限制 | 仅 Fabric |
| 自定义能力 | 较弱（固定算法） | 强（完全自定义） |
| 性能 | 高（硬件加速） | 中等（Canvas 绘制） |
| 多阴影 | ❌ | ✅ |
| 内阴影 | ❌ | ✅ |
| spread 属性 | ❌ | ✅ |

---

## 7️⃣ JavaScript 使用示例

### 基础外阴影

```typescript
import { View } from 'react-native';

<View style={{
  width: 100,
  height: 100,
  backgroundColor: 'white',
  boxShadow: [
    {
      offsetX: 2,
      offsetY: 2,
      blurRadius: 8,
      spreadDistance: 1,
      color: '#000000'
    }
  ]
}} />
```

### 多个阴影叠加

```typescript
<View style={{
  boxShadow: [
    // 外层大阴影
    {
      offsetX: 0,
      offsetY: 4,
      blurRadius: 10,
      color: 'rgba(0,0,0,0.3)'
    },
    // 内层小阴影
    {
      offsetX: 0,
      offsetY: 2,
      blurRadius: 4,
      color: 'rgba(0,0,0,0.2)'
    }
  ]
}} />
```

### 内部阴影（需要 SDK 29+）

```typescript
<View style={{
  width: 100,
  height: 100,
  backgroundColor: 'white',
  boxShadow: [
    {
      offsetX: 2,
      offsetY: 2,
      blurRadius: 5,
      inset: true,  // ⭐ 内阴影标志
      color: 'rgba(0,0,0,0.5)'
    }
  ]
}} />
```

### 负 spread 创建收缩阴影

```typescript
<View style={{
  boxShadow: [
    {
      offsetX: 0,
      offsetY: 0,
      blurRadius: 20,
      spreadDistance: -5,  // ⭐ 负值收缩
      color: '#FF0000'
    }
  ]
}} />
```

### 使用传统 Elevation（兼容旧设备）

```typescript
<View style={{
  elevation: 8,           // 阴影高度
  shadowColor: '#000000'  // 阴影颜色（仅 SDK 28+）
}} />
```

---

## 8️⃣ 技术要点总结

### SDK 版本依赖

| 功能 | 最低 SDK | Android 版本 |
|-----|---------|-------------|
| 外阴影 (Outset) | API 28 | Android 9.0 Pie |
| 内阴影 (Inset) | API 29 | Android 10.0 Q |
| Elevation | API 21 | Android 5.0 Lollipop |
| Shadow Color | API 28 | Android 9.0 Pie |

### 架构依赖

```
✅ Fabric (新架构): 支持 boxShadow
❌ Paper (旧架构): 不支持 boxShadow，仅支持 elevation
```

### 性能优化技术

1. **LayerDrawable 管理多阴影**: 高效复用 Drawable 对象
2. **BlurMaskFilter 硬件加速**: 利用 GPU 加速模糊计算
3. **Canvas 裁剪优化**: 使用 `clipOutPath` 避免重复绘制
4. **边框半径缓存**: 预计算并缓存调整后的半径

### 高斯模糊算法

```
标准差 (σ) = blurRadius × 0.5
```

这符合 Web 标准的高斯模糊定义。

### CSS 规范遵循

- ✅ 完全实现 [CSS Backgrounds Level 3](https://drafts.csswg.org/css-backgrounds/#box-shadow) 规范
- ✅ 支持多阴影叠加
- ✅ 支持 spread 距离调整
- ✅ 支持内外阴影
- ✅ 圆角半径调整算法符合规范

---

## 9️⃣ 文件清单

### Props 定义

```
ReactAndroid/src/main/java/com/facebook/react/uimanager/
├── ViewProps.kt                     # Props 常量定义
└── style/
    └── BoxShadow.kt                 # BoxShadow 数据类和解析
```

### 应用层

```
ReactAndroid/src/main/java/com/facebook/react/uimanager/
├── BaseViewManager.java             # @ReactProp 注解入口
├── BaseViewManagerDelegate.kt       # Props 路由
└── BackgroundStyleApplicator.kt     # 核心应用逻辑
```

### 渲染层

```
ReactAndroid/src/main/java/com/facebook/react/uimanager/drawable/
├── OutsetBoxShadowDrawable.kt       # 外阴影渲染
├── InsetBoxShadowDrawable.kt        # 内阴影渲染
└── BoxShadowBorderRadius.kt         # 圆角调整算法
```

---

## 🔍 调试技巧

### 1. 查看阴影是否生效

```kotlin
// 在 BackgroundStyleApplicator.setBoxShadow() 中添加日志
Log.d("BoxShadow", "Applying ${shadows.size} shadows to view ${view.id}")
```

### 2. 检查 SDK 版本

```typescript
import { Platform } from 'react-native';

if (Platform.Version >= 28) {
  console.log('支持 boxShadow');
} else {
  console.log('不支持 boxShadow，使用 elevation');
}
```

### 3. 验证 Fabric 架构

```kotlin
if (ViewUtil.getUIManagerType(view) == UIManagerType.FABRIC) {
    Log.d("BoxShadow", "Fabric 架构已启用")
} else {
    Log.w("BoxShadow", "Paper 架构不支持 boxShadow")
}
```

---

## 📝 更新日志

- **2026-01-16**: 初始版本，完整的 boxShadow 实现分析

---

## 参考资源

- [CSS Backgrounds and Borders Module Level 3](https://drafts.csswg.org/css-backgrounds/#box-shadow)
- [Android Canvas API](https://developer.android.com/reference/android/graphics/Canvas)
- [React Native Fabric Architecture](https://reactnative.dev/architecture/fabric-renderer)

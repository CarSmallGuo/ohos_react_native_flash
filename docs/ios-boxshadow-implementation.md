# React Native iOS boxShadow 属性实现详解

## 📋 概述

本文档详细分析 React Native iOS 中 `boxShadow` 属性从 JavaScript 到原生端的完整实现流程，以及与 Android 实现的对比。

---

## 🔄 完整数据流向

```
JavaScript (boxShadow 样式)
  ↓
C++ BoxShadow 结构体
  ↓
BaseViewProps.boxShadow (std::vector<BoxShadow>)
  ↓
fromRawValue() (Props 解析)
  ↓
RCTViewComponentView.updateProps (检测变化)
  ↓
RCTGetBoxShadowImage() (生成 UIImage)
  ↓
CALayer.contents (设置为 CGImage)
  ↓
Core Graphics 渲染
```

---

## 1️⃣ 数据结构层

### BoxShadow 结构体定义

**文件**: `ReactCommon/react/renderer/graphics/BoxShadow.h`

```cpp
struct BoxShadow {
  // 默认相等比较运算符
  bool operator==(const BoxShadow& other) const = default;

  Float offsetX{};              // 水平偏移量 (默认 0)
  Float offsetY{};              // 垂直偏移量 (默认 0)
  Float blurRadius{};           // 模糊半径 (默认 0)
  Float spreadDistance{};       // 扩散距离 (默认 0)
  SharedColor color{};          // 阴影颜色 (默认 nullptr)
  bool inset{};                 // 是否内阴影 (默认 false)
};
```

**特点**:
- ✅ 使用 C++ 结构体，所有字段有默认值
- ✅ `SharedColor` 是智能指针类型（可为空）
- ✅ 使用 `Float` 类型（跨平台精度一致）

---

## 2️⃣ Props 定义层

### BaseViewProps 中的 boxShadow

**文件**: `ReactCommon/react/renderer/components/view/BaseViewProps.h`

```cpp
class BaseViewProps : public YogaStylableProps, public AccessibilityProps {
 public:
  BaseViewProps() = default;
  BaseViewProps(
      const PropsParserContext& context,
      const BaseViewProps& sourceProps,
      const RawProps& rawProps);

  // ... 其他属性

  // Box shadow
  std::vector<BoxShadow> boxShadow{};  // ⭐ boxShadow 数组

  // ... 其他属性
};
```

**关键点**:
- `std::vector<BoxShadow>` 支持**多个阴影**
- 默认为空数组 `{}`

---

### Props 初始化

**文件**: `ReactCommon/react/renderer/components/view/BaseViewProps.cpp` (第 198-206 行)

```cpp
BaseViewProps::BaseViewProps(
    const PropsParserContext& context,
    const BaseViewProps& sourceProps,
    const RawProps& rawProps)
    : YogaStylableProps(context, sourceProps, rawProps),
      AccessibilityProps(context, sourceProps, rawProps),
      // ... 其他属性初始化
      boxShadow(
          ReactNativeFeatureFlags::enableCppPropsIteratorSetter()
              ? sourceProps.boxShadow  // 使用源 Props（性能优化）
              : convertRawProp(        // 从 RawProps 转换
                    context,
                    rawProps,
                    "boxShadow",       // ⭐ JavaScript 属性名
                    sourceProps.boxShadow,
                    {})),              // 默认值：空数组
      // ... 其他属性初始化
```

---

## 3️⃣ Props 解析层

### fromRawValue 转换函数

**文件**: `ReactCommon/react/renderer/components/view/conversions.h` (第 1001-1096 行)

```cpp
inline void fromRawValue(
    const PropsParserContext& context,
    const RawValue& value,
    std::vector<BoxShadow>& result) {

  // 1. 验证值是数组类型
  react_native_expect(value.hasType<std::vector<RawValue>>());
  if (!value.hasType<std::vector<RawValue>>()) {
    result = {};  // 类型错误，返回空数组
    return;
  }

  std::vector<BoxShadow> boxShadows{};
  auto rawBoxShadows = static_cast<std::vector<RawValue>>(value);

  // 2. 遍历每个 shadow 对象
  for (const auto& rawBoxShadow : rawBoxShadows) {
    // 2.1 验证每个 shadow 是 Map 类型
    bool isMap = rawBoxShadow.hasType<std::unordered_map<std::string, RawValue>>();
    react_native_expect(isMap);
    if (!isMap) {
      result = {};  // 任何一个格式错误，整个数组失效
      return;
    }

    auto rawBoxShadowMap =
        static_cast<std::unordered_map<std::string, RawValue>>(rawBoxShadow);
    BoxShadow boxShadow{};

    // 2.2 解析必需字段：offsetX
    auto offsetX = rawBoxShadowMap.find("offsetX");
    react_native_expect(offsetX != rawBoxShadowMap.end());
    if (offsetX == rawBoxShadowMap.end()) {
      result = {};  // offsetX 缺失，整个数组失效
      return;
    }
    boxShadow.offsetX = (Float)offsetX->second;

    // 2.3 解析必需字段：offsetY
    auto offsetY = rawBoxShadowMap.find("offsetY");
    react_native_expect(offsetY != rawBoxShadowMap.end());
    if (offsetY == rawBoxShadowMap.end()) {
      result = {};  // offsetY 缺失，整个数组失效
      return;
    }
    boxShadow.offsetY = (Float)offsetY->second;

    // 2.4 解析可选字段：blurRadius
    auto blurRadius = rawBoxShadowMap.find("blurRadius");
    if (blurRadius != rawBoxShadowMap.end()) {
      boxShadow.blurRadius = (Float)blurRadius->second;
    }

    // 2.5 解析可选字段：spreadDistance
    auto spreadDistance = rawBoxShadowMap.find("spreadDistance");
    if (spreadDistance != rawBoxShadowMap.end()) {
      boxShadow.spreadDistance = (Float)spreadDistance->second;
    }

    // 2.6 解析可选字段：inset
    auto inset = rawBoxShadowMap.find("inset");
    if (inset != rawBoxShadowMap.end()) {
      boxShadow.inset = (bool)inset->second;
    }

    // 2.7 解析可选字段：color
    auto color = rawBoxShadowMap.find("color");
    if (color != rawBoxShadowMap.end()) {
      fromRawValue(
          context.contextContainer,
          context.surfaceId,
          color->second,
          boxShadow.color);  // ⭐ 递归调用颜色转换
    }

    boxShadows.push_back(boxShadow);
  }

  result = boxShadows;
}
```

**关键验证规则**:
- ✅ `offsetX` 和 `offsetY` 是**必需字段**
- ✅ 任何一个 shadow 对象格式错误，**整个数组失效**
- ✅ 缺失必需字段时，返回**空数组** `{}`
- ✅ 可选字段缺失时，使用**默认值**（结构体初始化值）

---

## 4️⃣ 视图更新层

### RCTViewComponentView Props 更新检测

**文件**: `React/Fabric/Mounting/ComponentViews/View/RCTViewComponentView.mm` (第 505-508 行)

```objc
- (void)updateProps:(const Props::Shared &)props oldProps:(const Props::Shared &)oldProps
{
  // ... 其他属性更新检测

  // `boxShadow`
  if (oldViewProps.boxShadow != newViewProps.boxShadow) {
    needsInvalidateLayer = YES;  // ⭐ 标记需要重新渲染 Layer
  }

  // ... 其他属性更新检测

  if (needsInvalidateLayer) {
    [self invalidateLayer];  // 触发 Layer 重绘
  }
}
```

**关键点**:
- 使用 C++ 的 `operator==` 比较 `std::vector<BoxShadow>`
- 任何 shadow 属性变化都会触发 `invalidateLayer`

---

### Layer 渲染逻辑

**文件**: `React/Fabric/Mounting/ComponentViews/View/RCTViewComponentView.mm` (第 1038-1054 行)

```objc
- (void)invalidateLayer
{
  // ... 其他 layer 处理

  // box shadow
  [_boxShadowLayer removeFromSuperlayer];  // 移除旧的 shadow layer
  _boxShadowLayer = nil;

  if (!_props->boxShadow.empty()) {  // ⭐ 仅当有 shadow 时创建
    // 1. 创建新的 CALayer
    _boxShadowLayer = [CALayer layer];
    [self.layer addSublayer:_boxShadowLayer];
    _boxShadowLayer.zPosition = _borderLayer.zPosition;  // 与 border 相同层级

    // 2. 计算 shadow 的边界框
    _boxShadowLayer.frame = RCTGetBoundingRect(
        _props->boxShadow,
        self.layer.frame.size);

    // 3. 生成 shadow 图像
    UIImage *boxShadowImage = RCTGetBoxShadowImage(
        _props->boxShadow,
        RCTCornerRadiiFromBorderRadii(borderMetrics.borderRadii),
        RCTUIEdgeInsetsFromEdgeInsets(borderMetrics.borderWidths),
        layer);

    // 4. 将图像设置为 layer 内容
    _boxShadowLayer.contents = (id)boxShadowImage.CGImage;
  }
}
```

**渲染流程**:
1. 移除旧的 `_boxShadowLayer`
2. 创建新的 `CALayer`
3. 计算边界框（包含所有阴影范围）
4. 生成 `UIImage`（包含所有阴影效果）
5. 设置为 `layer.contents`

---

## 5️⃣ 阴影渲染层

### RCTGetBoundingRect - 边界计算

**文件**: `React/Fabric/Utils/RCTBoxShadow.mm` (第 48-68 行)

```objc
CGRect RCTGetBoundingRect(
    const std::vector<BoxShadow> &boxShadows,
    CGSize layerSize)
{
  CGFloat smallestX = 0;
  CGFloat smallestY = 0;
  CGFloat largestX = layerSize.width;
  CGFloat largestY = layerSize.height;

  // 遍历所有外阴影，计算最大扩展范围
  for (const auto &boxShadow : boxShadows) {
    if (!boxShadow.inset) {  // ⭐ 仅外阴影影响边界
      // 负向扩展 = offset - spread - blur
      CGFloat negativeXExtent =
          boxShadow.offsetX - boxShadow.spreadDistance - boxShadow.blurRadius;
      smallestX = MIN(smallestX, negativeXExtent);

      CGFloat negativeYExtent =
          boxShadow.offsetY - boxShadow.spreadDistance - boxShadow.blurRadius;
      smallestY = MIN(smallestY, negativeYExtent);

      // 正向扩展 = offset + spread + blur + layerSize
      CGFloat positiveXExtent =
          boxShadow.offsetX + boxShadow.spreadDistance +
          boxShadow.blurRadius + layerSize.width;
      largestX = MAX(largestX, positiveXExtent);

      CGFloat positiveYExtent =
          boxShadow.offsetY + boxShadow.spreadDistance +
          boxShadow.blurRadius + layerSize.height;
      largestY = MAX(largestY, positiveYExtent);
    }
  }

  return CGRectMake(
      smallestX,
      smallestY,
      largestX - smallestX,  // width
      largestY - smallestY); // height
}
```

**计算公式**:
```
负向扩展 = offsetX/Y - spreadDistance - blurRadius
正向扩展 = offsetX/Y + spreadDistance + blurRadius + layerSize
```

---

### RCTGetBoxShadowImage - 图像生成

**文件**: `React/Fabric/Utils/RCTBoxShadow.mm` (第 278-301 行)

```objc
UIImage *RCTGetBoxShadowImage(
    const std::vector<BoxShadow> &shadows,
    RCTCornerRadii cornerRadii,
    UIEdgeInsets edgeInsets,
    CALayer *layer)
{
  // 1. 计算边界框
  CGRect boundingRect = RCTGetBoundingRect(shadows, layer.bounds.size);

  // 2. 创建图像渲染器
  UIGraphicsImageRendererFormat *const rendererFormat =
      [UIGraphicsImageRendererFormat defaultFormat];
  UIGraphicsImageRenderer *const renderer =
      [[UIGraphicsImageRenderer alloc]
          initWithSize:boundingRect.size
          format:rendererFormat];

  // 3. 渲染图像
  UIImage *const boxShadowImage =
      [renderer imageWithActions:^(UIGraphicsImageRendererContext *_Nonnull rendererContext) {
        // 3.1 分离内外阴影
        auto [outsetShadows, insetShadows] = splitBoxShadowsByInset(shadows);
        const CGContextRef context = rendererContext.CGContext;

        // 3.2 先渲染外阴影（因为需要清除视图内部）
        renderOutsetShadows(
            outsetShadows, cornerRadii, layer, boundingRect, context);

        // 3.3 再渲染内阴影
        renderInsetShadows(
            insetShadows, cornerRadii, edgeInsets, layer, boundingRect, context);
      }];

  return boxShadowImage;
}
```

**渲染顺序**:
1. Outset shadows（外阴影）先渲染
2. Inset shadows（内阴影）后渲染

---

### renderOutsetShadows - 外阴影渲染

**文件**: `React/Fabric/Utils/RCTBoxShadow.mm` (第 104-177 行)

```objc
static void renderOutsetShadows(
    std::vector<BoxShadow> &outsetShadows,
    RCTCornerRadii cornerRadii,
    CALayer *layer,
    CGRect boundingRect,
    CGContextRef context)
{
  if (outsetShadows.empty()) {
    return;
  }

  CGContextSaveGState(context);

  // 反向迭代（后到前堆叠，确保正确的层级顺序）
  for (auto it = outsetShadows.rbegin(); it != outsetShadows.rend(); ++it) {
    CGContextSaveGState(context);

    CGFloat offsetX = it->offsetX;
    CGFloat offsetY = it->offsetY;
    CGFloat blurRadius = it->blurRadius;
    CGFloat spreadDistance = it->spreadDistance;
    CGColorRef color = colorRefFromSharedColor(it->color);

    // 1. 计算 shadow rect（考虑 spread distance）
    const RCTCornerInsets shadowRectCornerInsets =
        RCTGetCornerInsets(
            cornerRadiiForBoxShadow(cornerRadii, spreadDistance),  // ⭐ 圆角调整
            UIEdgeInsetsZero);

    CGSize shadowRectSize = CGSizeMake(
        fmax(layer.bounds.size.width + 2 * spreadDistance, 0),
        fmax(layer.bounds.size.height + 2 * spreadDistance, 0));

    // 在屏幕外绘制（shadowRect.origin.x 为负值）
    CGRect shadowRect = CGRectMake(
        -shadowRectSize.width,  // ⭐ 离屏绘制
        0,
        shadowRectSize.width,
        shadowRectSize.height);

    CGPathRef shadowRectPath =
        RCTPathCreateWithRoundedRect(shadowRect, shadowRectCornerInsets, nil);

    // 2. 设置 Core Graphics shadow
    CGContextSetShadowWithColor(
        context,
        CGSizeMake(
            offsetX - boundingRect.origin.x - spreadDistance - shadowRect.origin.x,
            offsetY - boundingRect.origin.y - spreadDistance),
        blurRadius,  // ⭐ 模糊半径
        color);

    // 3. 填充 shadow rect 以投射阴影
    CGContextAddPath(context, shadowRectPath);
    CGContextSetFillColorWithColor(context, [UIColor blackColor].CGColor);
    CGContextFillPath(context);

    CGPathRelease(shadowRectPath);
    CGContextRestoreGState(context);
  }

  // 4. 清除视图内部区域（避免阴影覆盖内容）
  const RCTCornerInsets layerCornerInsets =
      RCTGetCornerInsets(cornerRadii, UIEdgeInsetsZero);
  CGPathRef shadowPathAlignedWithLayer = RCTPathCreateWithRoundedRect(
      CGRectMake(
          -boundingRect.origin.x,
          -boundingRect.origin.y,
          layer.bounds.size.width,
          layer.bounds.size.height),
      layerCornerInsets,
      nil);

  CGContextAddPath(context, shadowPathAlignedWithLayer);
  CGContextSetBlendMode(context, kCGBlendModeClear);  // ⭐ 清除模式
  CGContextFillPath(context);

  CGPathRelease(shadowPathAlignedWithLayer);
  CGContextRestoreGState(context);
}
```

**渲染技巧**:
1. **离屏绘制**: `shadowRect` 在屏幕外（`x` 为负值）
2. **投射阴影**: 使用 `CGContextSetShadowWithColor` 设置阴影
3. **清除内部**: 使用 `kCGBlendModeClear` 清除视图内部，避免阴影覆盖内容

---

### renderInsetShadows - 内阴影渲染

**文件**: `React/Fabric/Utils/RCTBoxShadow.mm` (第 186-276 行)

```objc
static void renderInsetShadows(
    std::vector<BoxShadow> &insetShadows,
    RCTCornerRadii cornerRadii,
    UIEdgeInsets edgeInsets,
    CALayer *layer,
    CGRect boundingRect,
    CGContextRef context)
{
  if (insetShadows.empty()) {
    return;
  }

  CGContextSaveGState(context);

  // 1. 计算 shadow frame（减去边框宽度）
  CGRect layerFrameRelativeToBoundingRect =
      CGRectMake(
          -boundingRect.origin.x,
          -boundingRect.origin.y,
          layer.bounds.size.width,
          layer.bounds.size.height);

  CGRect shadowFrame = insetRect(
      layerFrameRelativeToBoundingRect,
      edgeInsets.left,
      edgeInsets.top,
      edgeInsets.right,
      edgeInsets.bottom);

  // 2. 创建裁剪区域（Even-Odd 填充模式）
  CGRect outerClippingRect = CGRectMake(
      0, 0, boundingRect.size.width, boundingRect.size.height);

  // 添加两个相同的外部 rect
  CGContextAddRect(context, outerClippingRect);
  CGContextAddRect(context, outerClippingRect);

  // 添加视图的 path（会被减去）
  const RCTCornerInsets cornerInsetsForLayer =
      RCTGetCornerInsets(cornerRadii, edgeInsets);
  CGPathRef layerPath =
      RCTPathCreateWithRoundedRect(shadowFrame, cornerInsetsForLayer, nil);
  CGContextAddPath(context, layerPath);
  CGContextEOClip(context);  // ⭐ Even-Odd 剪切
  CGPathRelease(layerPath);

  // 3. 反向迭代内阴影
  for (auto it = insetShadows.rbegin(); it != insetShadows.rend(); ++it) {
    CGContextSaveGState(context);

    CGFloat offsetX = it->offsetX;
    CGFloat offsetY = it->offsetY;
    CGFloat blurRadius = it->blurRadius;
    CGFloat spreadDistance = it->spreadDistance;
    CGColorRef color = colorRefFromSharedColor(it->color);

    // 3.1 计算调整后的圆角
    const RCTCornerInsets cornerInsetsForShadowCastingRect =
        RCTGetCornerInsets(
            cornerRadiiForBoxShadow(cornerRadii, -spreadDistance),  // ⭐ 负 spread
            edgeInsets);

    // 3.2 计算 shadow casting rect（在屏幕外）
    CGSize shadowCastingRectSize = CGSizeMake(
        fmax(shadowFrame.size.width - 2 * spreadDistance, 0),
        fmax(shadowFrame.size.height - 2 * spreadDistance, 0));
    CGRect shadowCastingRect = CGRectMake(
        -shadowCastingRectSize.width,  // ⭐ 离屏绘制
        0,
        shadowCastingRectSize.width,
        shadowCastingRectSize.height);
    CGPathRef shadowCastingRectPath = RCTPathCreateWithRoundedRect(
        shadowCastingRect, cornerInsetsForShadowCastingRect, nil);

    // 3.3 设置 shadow
    CGContextSetShadowWithColor(
        context,
        CGSizeMake(
            shadowFrame.origin.x + offsetX - shadowCastingRect.origin.x - spreadDistance,
            shadowFrame.origin.y + offsetY - spreadDistance),
        blurRadius,
        color);

    // 3.4 绘制 shadow casting rect
    CGContextAddPath(context, shadowCastingRectPath);
    CGContextSetFillColorWithColor(context, [UIColor blackColor].CGColor);
    CGContextFillPath(context);

    // 3.5 清除 clear region（根据 spread 决定）
    const RCTCornerInsets cornerInsetsForClearRegion =
        RCTGetCornerInsets(cornerRadii, edgeInsets);
    CGPathRef clearRegionPath = RCTPathCreateWithRoundedRect(
        CGRectMake(
            -boundingRect.origin.x,
            -boundingRect.origin.y,
            layer.bounds.size.width,
            layer.bounds.size.height),
        cornerInsetsForClearRegion,
        nil);
    CGContextAddPath(context, clearRegionPath);
    CGContextSetBlendMode(context, kCGBlendModeClear);
    CGContextFillPath(context);
    CGPathRelease(clearRegionPath);

    CGPathRelease(shadowCastingRectPath);
    CGContextRestoreGState(context);
  }

  CGContextRestoreGState(context);
}
```

**内阴影技巧**:
1. **Even-Odd 裁剪**: 使用 `CGContextEOClip` 创建"甜甜圈"形状的裁剪区域
2. **负 spread**: `cornerRadiiForBoxShadow(cornerRadii, -spreadDistance)` 处理负扩散
3. **离屏绘制**: shadow casting rect 在屏幕外
4. **清除区域**: 使用 `kCGBlendModeClear` 清除不需要的阴影部分

---

### cornerRadiiForBoxShadow - 圆角调整

**文件**: `React/Fabric/Utils/RCTBoxShadow.mm` (第 35-46 行)

```objc
static RCTCornerRadii cornerRadiiForBoxShadow(
    RCTCornerRadii cornerRadii,
    CGFloat spreadDistance)
{
  return RCTCornerRadii{
      .topLeft = fmax(cornerRadii.topLeft + spreadDistance, 0),
      .topRight = fmax(cornerRadii.topRight + spreadDistance, 0),
      .bottomLeft = fmax(cornerRadii.bottomLeft + spreadDistance, 0),
      .bottomRight = fmax(cornerRadii.bottomRight + spreadDistance, 0)};
}
```

**算法**:
- `adjustedRadius = max(radius + spread, 0)`
- 确保半径不会为负值

---

## 6️⃣ 与 Android 实现的对比

### 数据结构对比

| 平台 | 语言 | 类型 | 必需字段 | 默认值 |
|------|------|------|---------|--------|
| **iOS** | C++ | `struct BoxShadow` | offsetX, offsetY | 结构体初始化器 `{}` |
| **Android** | Kotlin | `data class BoxShadow` | offsetX, offsetY | 参数默认值 `null` |

**iOS 结构体**:
```cpp
struct BoxShadow {
  Float offsetX{};              // 默认 0
  Float offsetY{};              // 默认 0
  Float blurRadius{};           // 默认 0
  Float spreadDistance{};       // 默认 0
  SharedColor color{};          // 默认 nullptr
  bool inset{};                 // 默认 false
};
```

**Android 数据类**:
```kotlin
data class BoxShadow(
    val offsetX: Float,
    val offsetY: Float,
    @ColorInt val color: Int? = null,
    val blurRadius: Float? = null,
    val spreadDistance: Float? = null,
    val inset: Boolean? = null,
)
```

---

### 渲染技术对比

| 方面 | iOS | Android |
|------|-----|---------|
| **渲染 API** | Core Graphics (`CGContext`) | Canvas + Paint |
| **图像生成** | `UIGraphicsImageRenderer` | 无（实时绘制） |
| **图像缓存** | ✅ 缓存到 `CALayer.contents` | ❌ 每次重绘 |
| **模糊实现** | `CGContextSetShadowWithColor` | `BlurMaskFilter` |
| **Spread 处理** | 调整 `shadowRect` 大小和圆角 | 调整 `RectF` 边界 |
| **内阴影技术** | Even-Odd 裁剪 + 离屏绘制 | `drawDoubleRoundRect` (SDK 29+) |
| **圆角支持** | `RCTCornerRadii` | `ComputedBorderRadius` |
| **Layer 管理** | `CALayer` sublayer | `LayerDrawable` / `CompositeBackgroundDrawable` |
| **最低版本** | iOS 13+ (UIGraphicsImageRenderer) | API 28+ (Outset), API 29+ (Inset) |

---

### 渲染流程对比

#### iOS 渲染流程

```
Props 更新
  ↓
invalidateLayer 触发
  ↓
RCTGetBoundingRect 计算边界
  ↓
RCTGetBoxShadowImage 生成 UIImage
  ├─ renderOutsetShadows (外阴影)
  │   ├─ CGContextSetShadowWithColor
  │   ├─ 填充 shadowRect
  │   └─ kCGBlendModeClear 清除内部
  └─ renderInsetShadows (内阴影)
      ├─ CGContextEOClip (Even-Odd 裁剪)
      ├─ CGContextSetShadowWithColor
      └─ kCGBlendModeClear 清除外部
  ↓
CALayer.contents = UIImage.CGImage
  ↓
硬件加速合成
```

#### Android 渲染流程

```
Props 更新
  ↓
BackgroundStyleApplicator.setBoxShadow
  ↓
创建 OutsetBoxShadowDrawable / InsetBoxShadowDrawable
  ↓
view.background = Drawable
  ↓
Drawable.draw(canvas) 被调用
  ├─ OutsetBoxShadowDrawable
  │   ├─ shadowPaint.setMaskFilter(BlurMaskFilter)
  │   ├─ canvas.clipOutPath (裁剪内部)
  │   └─ canvas.drawRoundRect
  └─ InsetBoxShadowDrawable
      ├─ canvas.clipPath (裁剪到边界)
      └─ canvas.drawDoubleRoundRect
  ↓
硬件加速渲染
```

---

### 性能对比

| 方面 | iOS | Android |
|------|-----|---------|
| **初始渲染** | 较慢（生成 UIImage） | 较快（直接绘制） |
| **重绘** | 极快（从缓存读取） | 中等（每次重绘） |
| **内存占用** | 较高（UIImage 缓存） | 较低（无缓存） |
| **动画性能** | 高（GPU 合成缓存图像） | 中等（CPU 重绘） |
| **复杂阴影** | 影响初始渲染，后续无影响 | 每次都影响性能 |

**建议**:
- iOS: 适合静态阴影，利用图像缓存优势
- Android: 适合动态阴影，但需注意性能

---

### Blur Radius 计算差异

| 平台 | 计算方式 | 公式 |
|------|---------|------|
| **iOS** | 直接使用 | `blurRadius` |
| **Android** | 标准差转换 | `blurRadius × 0.5` |

**Android 代码**:
```kotlin
private const val BLUR_RADIUS_SIGMA_SCALE = 0.5f
val sigma = blurRadius.dpToPx() * BLUR_RADIUS_SIGMA_SCALE
maskFilter = BlurMaskFilter(sigma, BlurMaskFilter.Blur.NORMAL)
```

**iOS 代码**:
```objc
CGContextSetShadowWithColor(
    context,
    CGSizeMake(offsetX, offsetY),
    blurRadius,  // ⭐ 直接使用
    color);
```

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
    // 外层大阴影（底层）
    {
      offsetX: 0,
      offsetY: 4,
      blurRadius: 10,
      color: 'rgba(0,0,0,0.3)'
    },
    // 内层小阴影（顶层）
    {
      offsetX: 0,
      offsetY: 2,
      blurRadius: 4,
      color: 'rgba(0,0,0,0.2)'
    }
  ]
}} />
```

### 内部阴影

```typescript
<View style={{
  width: 100,
  height: 100,
  backgroundColor: 'white',
  borderRadius: 8,
  boxShadow: [
    {
      offsetX: 2,
      offsetY: 2,
      blurRadius: 5,
      inset: true,  // ⭐ 内阴影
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

### 圆角 + 阴影

```typescript
<View style={{
  width: 100,
  height: 100,
  backgroundColor: 'white',
  borderRadius: 16,  // ⭐ 阴影会自动跟随圆角
  boxShadow: [
    {
      offsetX: 0,
      offsetY: 4,
      blurRadius: 12,
      spreadDistance: 2,
      color: 'rgba(0,0,0,0.15)'
    }
  ]
}} />
```

---

## 8️⃣ 技术要点总结

### iOS 版本依赖

| 功能 | 最低版本 | API |
|------|---------|-----|
| boxShadow 基础支持 | iOS 13.0+ | `UIGraphicsImageRenderer` |
| Core Graphics Shadow | iOS 2.0+ | `CGContextSetShadowWithColor` |
| Even-Odd Clipping | iOS 2.0+ | `CGContextEOClip` |

### 性能优化技术

1. **UIImage 缓存**: 将阴影渲染为图像，缓存到 `CALayer.contents`
2. **离屏绘制**: shadow rect 在屏幕外绘制，避免闪烁
3. **图层复用**: 使用单个 `_boxShadowLayer` 管理所有阴影
4. **条件渲染**: 仅当 `!boxShadow.empty()` 时创建 layer
5. **状态保存/恢复**: `CGContextSaveGState` / `CGContextRestoreGState` 避免状态污染

### Core Graphics 技术

#### 阴影设置
```objc
CGContextSetShadowWithColor(
    context,
    CGSizeMake(offsetX, offsetY),  // 偏移量
    blurRadius,                     // 模糊半径
    color);                         // 颜色
```

#### 混合模式
```objc
// 清除模式（用于移除视图内部的阴影）
CGContextSetBlendMode(context, kCGBlendModeClear);
```

#### Even-Odd 裁剪
```objc
// 添加外部 rect（两次）
CGContextAddRect(context, outerRect);
CGContextAddRect(context, outerRect);
// 添加内部 path（会被减去）
CGContextAddPath(context, innerPath);
// 应用 Even-Odd 裁剪
CGContextEOClip(context);  // ⭐ 形成"甜甜圈"区域
```

### CSS 规范遵循

- ✅ 完全实现 [CSS Backgrounds Level 3](https://drafts.csswg.org/css-backgrounds/#box-shadow) 规范
- ✅ 支持多阴影叠加
- ✅ 支持 spread 距离
- ✅ 支持内外阴影
- ✅ 圆角自动适配

---

## 9️⃣ 关键文件清单

### C++ 共享层

```
ReactCommon/react/renderer/
├── graphics/
│   └── BoxShadow.h                    # 数据结构定义
└── components/view/
    ├── BaseViewProps.h                # Props 声明
    ├── BaseViewProps.cpp              # Props 初始化
    └── conversions.h                  # Props 解析（fromRawValue）
```

### iOS 原生层

```
React/Fabric/
├── Mounting/ComponentViews/View/
│   └── RCTViewComponentView.mm        # 视图挂载和 layer 管理
└── Utils/
    ├── RCTBoxShadow.h                 # 头文件声明
    └── RCTBoxShadow.mm                # 渲染实现
        ├── RCTGetBoundingRect()       # 边界计算
        ├── RCTGetBoxShadowImage()     # 图像生成
        ├── renderOutsetShadows()      # 外阴影渲染
        ├── renderInsetShadows()       # 内阴影渲染
        └── cornerRadiiForBoxShadow()  # 圆角调整
```

### Android 对比层

```
ReactAndroid/src/main/java/com/facebook/react/uimanager/
├── style/
│   └── BoxShadow.kt                   # 数据类定义
├── drawable/
│   ├── OutsetBoxShadowDrawable.kt     # 外阴影 Drawable
│   └── InsetBoxShadowDrawable.kt      # 内阴影 Drawable
└── BackgroundStyleApplicator.kt       # 样式应用器
```

---

## 🔍 调试技巧

### 1. 查看阴影边界

```objc
// 在 RCTViewComponentView.mm 中添加边框
_boxShadowLayer.borderWidth = 1;
_boxShadowLayer.borderColor = [UIColor redColor].CGColor;
```

### 2. 打印 BoxShadow 信息

```cpp
// 在 conversions.h 的 fromRawValue 中添加日志
for (const auto& boxShadow : boxShadows) {
  NSLog(@"BoxShadow: offset=(%f,%f) blur=%f spread=%f inset=%d",
        boxShadow.offsetX, boxShadow.offsetY,
        boxShadow.blurRadius, boxShadow.spreadDistance,
        boxShadow.inset);
}
```

### 3. 验证图像生成

```objc
// 保存生成的图像到文件
UIImage *boxShadowImage = RCTGetBoxShadowImage(...);
NSData *imageData = UIImagePNGRepresentation(boxShadowImage);
[imageData writeToFile:@"/tmp/boxshadow.png" atomically:YES];
```

### 4. 检查 Props 更新

```objc
// 在 updateProps 中添加日志
if (oldViewProps.boxShadow != newViewProps.boxShadow) {
  NSLog(@"boxShadow changed: %zu shadows", newViewProps.boxShadow.size());
}
```

---

## 📝 更新日志

- **2026-01-16**: 初始版本，完整的 iOS boxShadow 实现分析

---

## 参考资源

- [CSS Backgrounds and Borders Module Level 3](https://drafts.csswg.org/css-backgrounds/#box-shadow)
- [Core Graphics Documentation](https://developer.apple.com/documentation/coregraphics)
- [CALayer Class Reference](https://developer.apple.com/documentation/quartzcore/calayer)
- [React Native Fabric Architecture](https://reactnative.dev/architecture/fabric-renderer)
- [UIGraphicsImageRenderer](https://developer.apple.com/documentation/uikit/uigraphicsimagerenderer)

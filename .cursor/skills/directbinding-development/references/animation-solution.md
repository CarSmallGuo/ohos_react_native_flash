# DirectBinding 模式下 JS 动画对接 ArkUI 原生动画方案文档

## 目录

- [1. 概述](#1-概述)
  - [1.1 测试场景](#11-测试场景)
- [2. 日志关键发现](#2-日志关键发现)
  - [2.1 DirectBinding 初始化链路](#21-directbinding-初始化链路正常工作)
  - [2.2 当前动画瓶颈](#22-当前动画瓶颈)
- [3. RN JS 动画参数体系全景](#3-rn-js-动画参数体系全景)
  - [3.1 Timing 动画](#31-timing-动画)
  - [3.2 Spring 动画](#32-spring-动画)
  - [3.3 Decay 动画](#33-decay-动画)
  - [3.4 动画节点图](#34-动画节点图animated-node-graph)
- [4. ArkUI C-API 原生动画接口](#4-arkui-c-api-原生动画接口)
  - [4.1 属性动画 API（animateTo）](#41-属性动画-apianimateto)
  - [4.2 曲线 API](#42-曲线-api)
  - [4.3 关键帧动画 API](#43-关键帧动画-api)
  - [4.4 Animator API](#44-animator-api更精细控制)
- [5. JS 动画参数到 ArkUI C-API 的完整映射方案](#5-js-动画参数到-arkui-c-api-的完整映射方案)
  - [5.1 Timing 动画映射](#51-timing-动画映射)
  - [5.2 Spring 动画映射](#52-spring-动画映射)
  - [5.3 Decay 动画映射](#53-decay-动画映射)
  - [5.4 复合动画映射](#54-复合动画映射)
- [6. 可动画属性映射](#6-可动画属性映射)
  - [6.1 RN Animated 支持的属性 → ArkUI C-API](#61-rn-animated-支持的属性--arkui-c-api)
  - [6.2 TransformAnimatedNode 处理](#62-transformanimatednode-处理)
- [7. 架构设计：拦截层](#7-架构设计拦截层)
  - [7.1 整体架构](#71-整体架构)
  - [7.2 Fallback 策略](#72-fallback-策略)
  - [7.3 生命周期管理](#73-生命周期管理)
- [8. 逐帧直写：DirectBinding 直接动画通道](#8-逐帧直写directbinding-直接动画通道)
  - [8.1 方案定位](#81-方案定位)
  - [8.2 当前动画数据流完整追踪](#82-当前动画数据流完整追踪)
  - [8.3 逐环节开销分析](#83-逐环节开销分析)
  - [8.4 逐帧直写 方案设计：直接属性通道](#84-逐帧直写-方案设计直接属性通道)
  - [8.5 逐帧直写-B 绑定建立过程](#85-逐帧直写-b-绑定建立过程)
  - [8.6 App.tsx 场景下 逐帧直写-B 的完整帧流程](#86-apptsx-场景下-逐帧直写-b-的完整帧流程)
  - [8.7 逐帧直写 需要注意的边界问题](#87-逐帧直写-需要注意的边界问题)
  - [8.8 逐帧直写 与 原生托管 的协同策略](#88-逐帧直写-与-原生托管-的协同策略)
- [9. 总结](#9-总结)
- [10. 关键源码文件索引](#10-关键源码文件索引)

---

## 1. 概述

本文档基于 `com.rnoh.tester` 应用运行日志 (`ailog.txt`) 和 `App.tsx` 动画代码，详细分析如何将 React Native JS 动画的各种参数配置，通过 DirectBinding 流程，完美映射到 OpenHarmony ArkUI C-API 原生动画接口，实现零 JS/C++ 帧计算开销的原生管线动画。

### 1.1 测试场景

**App.tsx 动画描述**：
- 一个 60×60 的蓝色方块，通过 `Animated.timing` 做 `translateX` 往返移动（0 → 200 → 0）
- `useNativeDriver: false`（JS 驱动动画）
- 下方 ScrollView 包含 1500 个 50×50 的红色小方块（5 列排列，300 行）

```tsx
const translateX = useRef(new Animated.Value(0)).current;
Animated.loop(
  Animated.sequence([
    Animated.timing(translateX, { toValue: 200, duration: 1000, useNativeDriver: false }),
    Animated.timing(translateX, { toValue: 0, duration: 1000, useNativeDriver: false }),
  ])
).start();
```

---

## 2. 日志关键发现

### 2.1 DirectBinding 初始化链路（正常工作）

```
04.836  [DirectBinding] DirectNodeManager created, enabled=TRUE
04.836  [DirectBinding] DirectNodeManager initialized in RNInstanceCAPI
04.888  [DirectBinding] DirectNodeManager set to ArkUISurface, surfaceId=1
04.889  [DirectBinding] onConstraintsChanged size=373.333x842.667, pixelRatio=3.375
05.064  [DirectBinding] DirectNodeManager bound to UIManagerBinding
05.133  [DirectBinding] SchedulerDelegate has DirectNodeManager, isEnabled=TRUE
```

### 2.2 当前动画瓶颈

```
05.733 起: ShadowTree::tryCommit 以 ~16ms 间隔持续调用 (700+ 次)
07.510: [RenderAnimation] SetExpectedFrameRateRange{0, 90, 15}
1060: LOGS OVER PROC QUOTA, 20807 DROPPED
```

**核心问题**：`useNativeDriver: false` → 每帧走 JS re-render → ShadowTree diff → MountingTransaction，1500 个静态节点被迫参与 diff。

---

## 3. RN JS 动画参数体系全景

RN Animated 系统有三种动画类型，每种有不同的参数集。Native 侧 C++ 对应三种 AnimationDriver。

### 3.1 Timing 动画

**JS 侧配置** (`TimingAnimationConfig`)：

| 参数 | 类型 | 默认值 | 说明 |
|------|------|--------|------|
| `toValue` | number | 必填 | 目标值 |
| `duration` | number | 500ms | 动画时长 |
| `easing` | `(t: number) => number` | `Easing.inOut(Easing.ease)` | 缓动函数 |
| `delay` | number | 0 | 延迟开始 |
| `iterations` | number | 1 | 循环次数（-1 为无限） |
| `useNativeDriver` | boolean | false | 是否使用原生驱动 |

**JS 侧 easing 预设完整列表**（`Easing.js`）：

| Easing 函数 | 数学公式 / 等价贝塞尔 | 类型 |
|-------------|----------------------|------|
| `Easing.linear` | `f(t) = t` | 线性 |
| `Easing.ease` | `bezier(0.42, 0, 1, 1)` | 贝塞尔 |
| `Easing.quad` | `f(t) = t²` | 多项式 |
| `Easing.cubic` | `f(t) = t³` | 多项式 |
| `Easing.poly(n)` | `f(t) = tⁿ` | 多项式 |
| `Easing.sin` | `f(t) = 1 - cos(tπ/2)` | 三角函数 |
| `Easing.circle` | `f(t) = 1 - √(1-t²)` | 圆弧 |
| `Easing.exp` | `f(t) = 2^(10(t-1))` | 指数 |
| `Easing.elastic(b)` | 弹性衰减振荡 | 弹性 |
| `Easing.back(s)` | `f(t) = t²((s+1)t - s)` | 回退 |
| `Easing.bounce` | 分段二次弹跳 | 弹跳 |
| `Easing.bezier(x1,y1,x2,y2)` | 三次贝塞尔曲线 | 贝塞尔 |
| `Easing.in(fn)` | 原样 easeIn | 修饰器 |
| `Easing.out(fn)` | `1 - fn(1-t)` easeOut | 修饰器 |
| `Easing.inOut(fn)` | 对称 easeInOut | 修饰器 |

**关键细节**：JS 在传递给 Native 时，TimingAnimation **不传递 easing 函数本身**，而是预计算 frames 数组：

```js
// TimingAnimation.js → __getNativeAnimationConfig()
const frameDuration = 1000.0 / 60.0;  // 16.67ms
const numFrames = Math.round(this._duration / frameDuration);  // 1000ms → 60帧
for (let frame = 0; frame < numFrames; frame++) {
  frames.push(this._easing(frame / numFrames));  // 预采样 easing 曲线
}
frames.push(this._easing(1));  // 最后一帧 = 1.0
// 传给 Native 的是 { type: 'frames', frames: [...], toValue, iterations }
```

**C++ 侧对应**：`FrameBasedAnimationDriver`，逐帧查表插值。

### 3.2 Spring 动画

**JS 侧配置** (`SpringAnimationConfig`)：

| 参数 | 类型 | 默认值 | 说明 |
|------|------|--------|------|
| `toValue` | number | 必填 | 目标值 |
| `stiffness` | number | 计算得出 | 弹簧刚度 k |
| `damping` | number | 计算得出 | 阻尼系数 c |
| `mass` | number | 1 | 质量 m |
| `initialVelocity` | number | 0 | 初始速度 |
| `overshootClamping` | boolean | false | 是否钳制过冲 |
| `restSpeedThreshold` | number | 0.001 | 静止速度阈值 |
| `restDisplacementThreshold` | number | 0.001 | 静止位移阈值 |
| `tension` | number | - | Origami 张力（→ stiffness） |
| `friction` | number | - | Origami 摩擦力（→ damping） |
| `bounciness` | number | - | 弹性度（→ stiffness + damping） |
| `speed` | number | - | 速度（→ stiffness + damping） |
| `iterations` | number | 1 | 循环次数 |

**参数转换关系**（`SpringConfig.js`）：
```
tension/friction → stiffness = stiffnessFromOrigamiValue(tension)
                 → damping = dampingFromOrigamiValue(friction)
bounciness/speed → 通过 SpringConfig.fromBouncinessAndSpeed() 计算
```

**传递给 Native 的标准化参数**：
```json
{ "type": "spring", "stiffness": 679.08, "damping": 16, "mass": 1,
  "initialVelocity": 0, "overshootClamping": false,
  "restSpeedThreshold": 0.001, "restDisplacementThreshold": 0.001,
  "toValue": 200, "iterations": 1 }
```

**C++ 侧物理模型**（`SpringAnimationDriver.cpp`）：
```
二阶 ODE: x'' + (2ζω₀)x' + ω₀²x = 0
其中: ω₀ = √(k/m), ζ = c / (2√(km))

欠阻尼 (ζ < 1): x(t) = e^(-ζω₀t) * [A·sin(ω₁t) + B·cos(ω₁t)]
临界阻尼 (ζ ≥ 1): x(t) = e^(-ω₀t) * [A + B·t]
```

### 3.3 Decay 动画

**JS 侧配置** (`DecayAnimationConfig`)：

| 参数 | 类型 | 默认值 | 说明 |
|------|------|--------|------|
| `velocity` | number | 必填 | 初始速度 |
| `deceleration` | number | 0.998 | 减速系数 |
| `iterations` | number | 1 | 循环次数 |

**传递给 Native 的参数**：
```json
{ "type": "decay", "velocity": 1.5, "deceleration": 0.998, "iterations": 1 }
```

**C++ 侧**：`DecayAnimationDriver` —— `value = fromValue + velocity / (1 - deceleration) * (1 - deceleration^(elapsed))`

### 3.4 动画节点图（Animated Node Graph）

除了三种 Driver，RN Animated 还有一套节点图用于属性路由：

```
Value(tag=1, value=0)        ← AnimationDriver 驱动此节点的 value
  ↓ connect
Transform(tag=2)             ← 包含 [{property:"translateX", nodeTag:1, type:"animated"}]
  ↓ connect
Style(tag=3)                 ← 包含 {transform: 2}
  ↓ connect
Props(tag=4)                 ← 包含 {style: 3}
  ↓ connectToView(viewTag=2)
View(tag=2)                  ← 实际 ArkUI 节点
```

节点类型完整列表：`value`, `style`, `props`, `transform`, `interpolation`, `addition`, `subtraction`, `multiplication`, `division`, `modulus`, `diffclamp`, `tracking`, `object`, `color`

---

## 4. ArkUI C-API 原生动画接口

OpenHarmony ArkUI 提供以下 C-API 动画能力：

### 4.1 属性动画 API（animateTo）

```c
// 创建动画选项
ArkUI_AnimateOption* option = OH_ArkUI_AnimateOption_Create();

// 设置时间参数
OH_ArkUI_AnimateOption_SetDuration(option, 1000);       // 时长 ms
OH_ArkUI_AnimateOption_SetDelay(option, 0);             // 延迟 ms
OH_ArkUI_AnimateOption_SetIterations(option, -1);       // 循环次数，-1=无限
OH_ArkUI_AnimateOption_SetPlayMode(option, playMode);   // NORMAL/REVERSE/ALTERNATE/ALTERNATE_REVERSE

// 设置曲线
OH_ArkUI_AnimateOption_SetICurve(option, curveHandle);  // 曲线句柄

// 执行动画
OH_ArkUI_AnimateTo(context, option, updateCallback, completeCallback);
// updateCallback: 在回调中修改节点属性
// completeCallback: 动画结束回调

// 销毁
OH_ArkUI_AnimateOption_Dispose(option);
```

### 4.2 曲线 API

```c
// 预定义曲线
ArkUI_CurveHandle curve;
curve = OH_ArkUI_CurveHandle_CreateLinearCurve();           // 线性
curve = OH_ArkUI_CurveHandle_CreateEaseCurve();             // ease
curve = OH_ArkUI_CurveHandle_CreateEaseInCurve();           // easeIn
curve = OH_ArkUI_CurveHandle_CreateEaseOutCurve();          // easeOut
curve = OH_ArkUI_CurveHandle_CreateEaseInOutCurve();        // easeInOut
curve = OH_ArkUI_CurveHandle_CreateFastOutSlowInCurve();    // 快出慢入
curve = OH_ArkUI_CurveHandle_CreateFastOutLinearInCurve();  // 快出线性入

// 三次贝塞尔曲线（可自定义控制点）
curve = OH_ArkUI_Curve_CreateCubicBezierCurve(x1, y1, x2, y2);

// 弹簧曲线
curve = OH_ArkUI_Curve_CreateSpringCurve(
    velocity,    // 初始速度
    mass,        // 质量
    stiffness,   // 刚度
    damping      // 阻尼
);

// 弹簧动效（物理弹簧，可 overshoot）
curve = OH_ArkUI_Curve_CreateSpringMotion(
    response,    // 弹簧自然周期 (默认 0.55)
    dampingFraction,  // 阻尼比 (默认 0.825)
    overlapDuration   // 弹簧重叠时长 (默认 0)
);

// 响应式弹簧（interactiveSpring）
curve = OH_ArkUI_Curve_CreateResponsiveSpringMotion(
    response, dampingFraction, overlapDuration
);

// 自定义插值曲线
curve = OH_ArkUI_Curve_CreateInterpolatingSpring(
    velocity, mass, stiffness, damping
);

// 步进曲线
curve = OH_ArkUI_Curve_CreateStepsCurve(count, isEnd);
```

### 4.3 关键帧动画 API

```c
// 创建关键帧动画选项
ArkUI_KeyframeAnimateOption* kfOption = OH_ArkUI_KeyframeAnimateOption_Create(keyframeCount);

// 设置每个关键帧
OH_ArkUI_KeyframeAnimateOption_SetDelay(kfOption, 0);
OH_ArkUI_KeyframeAnimateOption_SetDuration(kfOption, index, duration);
OH_ArkUI_KeyframeAnimateOption_SetCurve(kfOption, index, curveHandle);
OH_ArkUI_KeyframeAnimateOption_SetKeyframe(kfOption, index, updateCallback);

// 执行关键帧动画
OH_ArkUI_KeyframeAnimateTo(context, kfOption);
```

### 4.4 Animator API（更精细控制）

```c
// 创建 Animator 选项
ArkUI_AnimatorOption* animatorOpt = OH_ArkUI_AnimatorOption_Create();
OH_ArkUI_AnimatorOption_SetDuration(animatorOpt, 1000);
OH_ArkUI_AnimatorOption_SetDelay(animatorOpt, 0);
OH_ArkUI_AnimatorOption_SetIterations(animatorOpt, 1);
OH_ArkUI_AnimatorOption_SetFill(animatorOpt, ARKUI_ANIMATION_FILL_MODE_FORWARDS);
OH_ArkUI_AnimatorOption_SetDirection(animatorOpt, ARKUI_ANIMATION_DIRECTION_NORMAL);
OH_ArkUI_AnimatorOption_SetCurve(animatorOpt, curveHandle);
OH_ArkUI_AnimatorOption_SetBegin(animatorOpt, 0.0);   // 起始值
OH_ArkUI_AnimatorOption_SetEnd(animatorOpt, 200.0);    // 目标值

// 创建 Animator
ArkUI_AnimatorHandle animator = OH_ArkUI_Animator_Create(context, animatorOpt);

// 注册回调
OH_ArkUI_Animator_SetOnFrame(animator, onFrameCallback);      // 每帧回调
OH_ArkUI_Animator_SetOnFinish(animator, onFinishCallback);    // 结束回调
OH_ArkUI_Animator_SetOnCancel(animator, onCancelCallback);    // 取消回调

// 控制
OH_ArkUI_Animator_Play(animator);    // 播放
OH_ArkUI_Animator_Pause(animator);   // 暂停
OH_ArkUI_Animator_Reverse(animator); // 反向
OH_ArkUI_Animator_Cancel(animator);  // 取消
OH_ArkUI_Animator_Reset(animator, animatorOpt); // 重置配置
```

---

## 5. JS 动画参数到 ArkUI C-API 的完整映射方案

### 5.1 Timing 动画映射

#### 5.1.1 核心挑战：Easing 函数映射

RN JS 侧的 easing 是任意 JS 函数 `(t) => number`，而 ArkUI 支持的曲线类型是有限的。需要分层映射策略：

**第一层：直接映射（零损失）**

| RN Easing | ArkUI Curve API | 精度 |
|-----------|----------------|------|
| `Easing.linear` | `OH_ArkUI_CurveHandle_CreateLinearCurve()` | 精确 |
| `Easing.ease` | `OH_ArkUI_Curve_CreateCubicBezierCurve(0.42, 0, 1, 1)` | 精确 |
| `Easing.in(Easing.ease)` | `OH_ArkUI_CurveHandle_CreateEaseInCurve()` | 精确 |
| `Easing.out(Easing.ease)` | `OH_ArkUI_CurveHandle_CreateEaseOutCurve()` | 精确 |
| `Easing.inOut(Easing.ease)` | `OH_ArkUI_CurveHandle_CreateEaseInOutCurve()` | 精确（**默认 easing**） |
| `Easing.bezier(x1,y1,x2,y2)` | `OH_ArkUI_Curve_CreateCubicBezierCurve(x1,y1,x2,y2)` | 精确 |

**第二层：贝塞尔近似（高精度）**

对于 `quad`, `cubic`, `poly`, `sin`, `circle`, `exp` 等函数，可通过预计算的贝塞尔控制点近似：

| RN Easing | 近似贝塞尔 (x1,y1,x2,y2) | 最大误差 |
|-----------|--------------------------|----------|
| `Easing.quad` (easeIn) | `(0.55, 0.085, 0.68, 0.53)` | < 0.5% |
| `Easing.cubic` (easeIn) | `(0.55, 0.055, 0.675, 0.19)` | < 0.5% |
| `Easing.sin` (easeIn) | `(0.47, 0, 0.745, 0.715)` | < 0.3% |
| `Easing.circle` (easeIn) | `(0.6, 0.04, 0.98, 0.335)` | < 0.5% |
| `Easing.exp` (easeIn) | `(0.95, 0.05, 0.795, 0.035)` | < 1% |
| `Easing.back(1.7)` (easeIn) | `(0.6, -0.28, 0.735, 0.045)` | < 1% |

`Easing.out(fn)` 和 `Easing.inOut(fn)` 可通过变换贝塞尔控制点自动推导：
```
out(bezier(x1,y1,x2,y2)) = bezier(1-x2, 1-y2, 1-x1, 1-y1)
inOut(bezier(x1,y1,x2,y2)) = 分段拼接（前半 easeIn + 后半 easeOut）
```

**第三层：Steps 曲线映射**

| RN Easing | ArkUI Curve API |
|-----------|-----------------|
| `Easing.step0` | `OH_ArkUI_Curve_CreateStepsCurve(1, false)` |
| `Easing.step1` | `OH_ArkUI_Curve_CreateStepsCurve(1, true)` |

**第四层：帧数组 Fallback（任意函数）**

对于 `elastic`, `bounce` 和任意自定义 easing，无法用单一贝塞尔近似，使用 **关键帧动画** 或 **Animator onFrame** 逐帧驱动：

```c
// 方案 A：关键帧动画（适合分段可贝塞尔近似的函数如 bounce）
ArkUI_KeyframeAnimateOption* kfOption =
    OH_ArkUI_KeyframeAnimateOption_Create(numSegments);
for (int i = 0; i < numSegments; i++) {
    OH_ArkUI_KeyframeAnimateOption_SetDuration(kfOption, i, segDuration);
    OH_ArkUI_KeyframeAnimateOption_SetCurve(kfOption, i, segCurve);
    OH_ArkUI_KeyframeAnimateOption_SetKeyframe(kfOption, i, updateFn);
}
OH_ArkUI_KeyframeAnimateTo(context, kfOption);

// 方案 B：Animator onFrame（任意函数的终极 Fallback）
ArkUI_AnimatorOption* opt = OH_ArkUI_AnimatorOption_Create();
OH_ArkUI_AnimatorOption_SetDuration(opt, duration);
OH_ArkUI_AnimatorOption_SetBegin(opt, 0.0);
OH_ArkUI_AnimatorOption_SetEnd(opt, 1.0);
OH_ArkUI_AnimatorOption_SetCurve(opt, linearCurve);  // 线性采样

ArkUI_AnimatorHandle animator = OH_ArkUI_Animator_Create(ctx, opt);
OH_ArkUI_Animator_SetOnFrame(animator, [frames, fromValue, toValue](
    ArkUI_AnimatorEvent* event) {
    float progress = event->value;  // 0.0 ~ 1.0
    int frameIdx = (int)(progress * (frames.size() - 1));
    float easedProgress = frames[frameIdx];  // 查表
    float value = fromValue + easedProgress * (toValue - fromValue);
    // 设置到 ArkUI 节点
    // NODE_TRANSLATE 是纯视觉属性，不触发周边组件重新布局
    arkNode.setTranslate(value, 0, 0);
});
OH_ArkUI_Animator_Play(animator);
```

> **重要说明**：`NODE_TRANSLATE`、`NODE_TRANSFORM`、`NODE_OPACITY` 等属性是**纯视觉属性**，
> `animateTo` 修改这些属性时，目标节点的布局盒模型(position/size)不变，
> **周边兄弟节点和父节点不会触发重新布局**。这是原生动画零开销的核心前提。
> 相比之下，如果动画修改的是 `NODE_WIDTH`/`NODE_HEIGHT`/`NODE_MARGIN` 等布局属性，
> 则 ArkUI 会触发该节点及其周围组件的重新布局。

#### 5.1.2 Timing 动画完整映射实现

```cpp
// 在 DirectNodeManager 中新增
void DirectNodeManager::startTimingAnimation(
    facebook::react::Tag viewTag,
    facebook::react::Tag animationId,
    const folly::dynamic& config,
    AnimationEndCallback&& endCallback) {

    auto componentInstance = m_registry->findByTag(viewTag);
    if (!componentInstance) return;

    // 1. 解析参数
    double toValue = config["toValue"].asDouble();
    double fromValue = /* 从 ValueAnimatedNode 获取 */;
    int iterations = config.getDefault("iterations", 1).asInt();
    auto& frames = config["frames"];  // JS 预采样的 easing 数组
    int numFrames = frames.size();
    double duration = numFrames * (1000.0 / 60.0);  // 从帧数反推 duration

    // 2. Easing 识别与映射
    ArkUI_CurveHandle curve = identifyAndCreateCurve(frames, numFrames);

    // 3. 判断能否使用 animateTo
    if (curve != nullptr) {
        // ✅ 可以直接用 ArkUI 属性动画
        ArkUI_AnimateOption* option = OH_ArkUI_AnimateOption_Create();
        OH_ArkUI_AnimateOption_SetDuration(option, (int32_t)duration);
        OH_ArkUI_AnimateOption_SetDelay(option, 0);
        OH_ArkUI_AnimateOption_SetIterations(option, iterations);
        OH_ArkUI_AnimateOption_SetICurve(option, curve);

        auto& arkNode = componentInstance->getLocalRootArkUINode();
        OH_ArkUI_AnimateTo(
            m_context, option,
            /* updateCallback */ [&arkNode, toValue]() {
                // NODE_TRANSLATE 是纯视觉属性，不影响布局，周边组件不会重排
                arkNode.setTranslate(toValue, 0, 0);
            },
            /* completeCallback */ [endCallback = std::move(endCallback)]() {
                endCallback(true, std::nullopt);
            });

        OH_ArkUI_AnimateOption_Dispose(option);
    } else {
        // ❌ 无法用单一曲线，使用 Animator + frames 查表
        startFrameBasedArkUIAnimation(
            componentInstance, frames, fromValue, toValue,
            duration, iterations, std::move(endCallback));
    }
}

// Easing 识别引擎
ArkUI_CurveHandle DirectNodeManager::identifyAndCreateCurve(
    const folly::dynamic& frames, int numFrames) {

    if (numFrames < 2) return nullptr;

    // 线性检测：所有帧值等比递增
    bool isLinear = true;
    for (int i = 0; i < numFrames; i++) {
        double expected = (double)i / (numFrames - 1);
        if (std::abs(frames[i].asDouble() - expected) > 0.001) {
            isLinear = false;
            break;
        }
    }
    if (isLinear) return OH_ArkUI_CurveHandle_CreateLinearCurve();

    // 贝塞尔拟合：使用最小二乘法拟合 cubic-bezier
    double x1, y1, x2, y2;
    double fitError = fitCubicBezier(frames, numFrames, x1, y1, x2, y2);
    if (fitError < 0.005) {  // 误差阈值 0.5%
        return OH_ArkUI_Curve_CreateCubicBezierCurve(x1, y1, x2, y2);
    }

    // 无法拟合，返回 nullptr → 走 Animator fallback
    return nullptr;
}
```

### 5.2 Spring 动画映射

#### 5.2.1 直接映射（物理模型匹配）

RN Spring 使用 `stiffness/damping/mass` 三参数物理模型，ArkUI 同样支持：

```cpp
void DirectNodeManager::startSpringAnimation(
    facebook::react::Tag viewTag,
    const folly::dynamic& config,
    AnimationEndCallback&& endCallback) {

    double stiffness = config["stiffness"].asDouble();
    double damping = config["damping"].asDouble();
    double mass = config["mass"].asDouble();
    double initialVelocity = config["initialVelocity"].asDouble();
    double toValue = config["toValue"].asDouble();
    bool overshootClamping = config["overshootClamping"].asBool();

    // 方案 A：使用 ArkUI 弹簧曲线 + animateTo
    ArkUI_CurveHandle springCurve = OH_ArkUI_Curve_CreateInterpolatingSpring(
        initialVelocity,  // velocity
        mass,             // mass
        stiffness,        // stiffness
        damping           // damping
    );

    // 注意：ArkUI InterpolatingSpring 的 duration 由物理参数自动决定
    // 不需要手动设置 duration
    ArkUI_AnimateOption* option = OH_ArkUI_AnimateOption_Create();
    OH_ArkUI_AnimateOption_SetICurve(option, springCurve);

    auto componentInstance = m_registry->findByTag(viewTag);
    auto& arkNode = componentInstance->getLocalRootArkUINode();

    OH_ArkUI_AnimateTo(
        m_context, option,
        [&arkNode, toValue]() {
            arkNode.setTranslate(toValue, 0, 0);
        },
        [endCallback = std::move(endCallback), overshootClamping]() {
            endCallback(true, std::nullopt);
        });

    OH_ArkUI_AnimateOption_Dispose(option);
    OH_ArkUI_CurveHandle_Dispose(springCurve);
}
```

#### 5.2.2 参数映射细节

| RN Spring 参数 | ArkUI InterpolatingSpring | 转换关系 |
|---------------|---------------------------|----------|
| `stiffness` | `stiffness` | 直接 1:1 |
| `damping` | `damping` | 直接 1:1 |
| `mass` | `mass` | 直接 1:1 |
| `initialVelocity` | `velocity` | 需注意方向：RN 为正向，ArkUI 需归一化到 `(toValue-fromValue)` 维度 |
| `overshootClamping` | ArkUI 无原生支持 | 需在 onFrame 回调中手动钳制 |
| `restSpeedThreshold` | ArkUI 内部决定 | ArkUI 自动判定静止，可能需微调 |
| `restDisplacementThreshold` | ArkUI 内部决定 | 同上 |

#### 5.2.3 overshootClamping 处理

ArkUI 弹簧动画不直接支持 overshootClamping。当 `overshootClamping=true` 时，需使用 Animator 手动控制：

```cpp
if (overshootClamping) {
    // 使用 Animator + SpringAnimationDriver 自行驱动
    // 在 onFrame 中检测过冲并立即停止
    ArkUI_AnimatorOption* opt = OH_ArkUI_AnimatorOption_Create();
    OH_ArkUI_AnimatorOption_SetDuration(opt, estimatedDuration);
    OH_ArkUI_AnimatorOption_SetBegin(opt, fromValue);
    OH_ArkUI_AnimatorOption_SetEnd(opt, toValue);
    OH_ArkUI_AnimatorOption_SetCurve(opt, springCurve);

    auto animator = OH_ArkUI_Animator_Create(ctx, opt);
    OH_ArkUI_Animator_SetOnFrame(animator,
        [toValue, overshootClamping](ArkUI_AnimatorEvent* event) {
            float value = event->value;
            if (overshootClamping) {
                // 钳制：到达目标后不允许过冲
                value = clamp(value, min(fromValue, toValue), max(fromValue, toValue));
            }
            arkNode.setTranslate(value, 0, 0);
        });
}
```

### 5.3 Decay 动画映射

#### 5.3.1 映射策略

Decay 动画没有固定终点，由初始速度和减速系数决定最终位置：
```
finalValue = fromValue + velocity / (1 - deceleration)
```

ArkUI 没有直接的 decay 曲线，但可以用以下方案：

```cpp
void DirectNodeManager::startDecayAnimation(
    facebook::react::Tag viewTag,
    const folly::dynamic& config,
    AnimationEndCallback&& endCallback) {

    double velocity = config["velocity"].asDouble();
    double deceleration = config.getDefault("deceleration", 0.998).asDouble();

    double fromValue = /* 从 ValueAnimatedNode 获取 */;
    double finalValue = fromValue + velocity / (1.0 - deceleration);

    // 估算动画时长（达到 99.9% 时视为结束）
    // deceleration^t < 0.001 → t = log(0.001) / log(deceleration)
    double duration = std::log(0.001) / std::log(deceleration);
    double durationMs = duration * (1000.0 / 60.0);  // 帧数→毫秒

    // Decay 的 easing 曲线等价于指数衰减
    // 可以用 CubicBezier 近似或 Animator 精确实现

    // 方案：使用 Animator 精确控制
    ArkUI_AnimatorOption* opt = OH_ArkUI_AnimatorOption_Create();
    OH_ArkUI_AnimatorOption_SetDuration(opt, (int32_t)durationMs);
    OH_ArkUI_AnimatorOption_SetBegin(opt, 0.0);
    OH_ArkUI_AnimatorOption_SetEnd(opt, 1.0);
    OH_ArkUI_AnimatorOption_SetCurve(opt,
        OH_ArkUI_CurveHandle_CreateLinearCurve());  // 线性采样

    auto animator = OH_ArkUI_Animator_Create(ctx, opt);
    OH_ArkUI_Animator_SetOnFrame(animator,
        [fromValue, velocity, deceleration](ArkUI_AnimatorEvent* event) {
            float progress = event->value;  // 0.0 ~ 1.0
            float t = progress * totalFrames;
            // decay 公式：value = fromValue + v/(1-d) * (1 - d^t)
            float value = fromValue +
                velocity / (1.0 - deceleration) *
                (1.0 - std::pow(deceleration, t));
            arkNode.setTranslate(value, 0, 0);
        });
    OH_ArkUI_Animator_Play(animator);
}
```

### 5.4 复合动画映射

RN 支持的复合动画模式：

| RN 复合 API | 行为 | ArkUI 映射策略 |
|------------|------|---------------|
| `Animated.sequence([a, b])` | 按顺序执行 | completeCallback 链式启动下一个 |
| `Animated.parallel([a, b])` | 同时执行 | 同时调用多个 animateTo |
| `Animated.stagger(delay, [a,b,c])` | 错开延迟 | 各动画设置递增的 delay |
| `Animated.loop(anim, {iterations})` | 循环 | `OH_ArkUI_AnimateOption_SetIterations(-1)` + `SetPlayMode(ALTERNATE)` |
| `Animated.delay(ms)` | 延迟 | `OH_ArkUI_AnimateOption_SetDelay(ms)` |

**loop + sequence 的特殊处理**（如 App.tsx 中的往返动画）：

```tsx
// JS 写法
Animated.loop(Animated.sequence([
  Animated.timing(val, {toValue: 200, duration: 1000}),
  Animated.timing(val, {toValue: 0, duration: 1000}),
]))
```

映射为 ArkUI：
```c
// 方案 1：PlayMode.ALTERNATE（如果两段 duration/easing 一致）
ArkUI_AnimateOption* option = OH_ArkUI_AnimateOption_Create();
OH_ArkUI_AnimateOption_SetDuration(option, 1000);
OH_ArkUI_AnimateOption_SetIterations(option, -1);       // 无限循环
OH_ArkUI_AnimateOption_SetPlayMode(option, ARKUI_ANIMATION_PLAY_MODE_ALTERNATE);
OH_ArkUI_AnimateOption_SetICurve(option, easeInOutCurve);

OH_ArkUI_AnimateTo(ctx, option, [&node]() {
    node.setTranslate(200, 0, 0);  // 纯视觉平移，不触发周边布局
}, nullptr);
// ArkUI 会自动：0 → 200 → 0 → 200 → ... 交替执行

// 方案 2：关键帧（如果两段参数不一致）
ArkUI_KeyframeAnimateOption* kfOpt =
    OH_ArkUI_KeyframeAnimateOption_Create(2);
OH_ArkUI_KeyframeAnimateOption_SetDuration(kfOpt, 0, 1000);
OH_ArkUI_KeyframeAnimateOption_SetCurve(kfOpt, 0, curve1);
OH_ArkUI_KeyframeAnimateOption_SetKeyframe(kfOpt, 0, [&node]() {
    node.setTranslate(200, 0, 0);
});
OH_ArkUI_KeyframeAnimateOption_SetDuration(kfOpt, 1, 1000);
OH_ArkUI_KeyframeAnimateOption_SetCurve(kfOpt, 1, curve2);
OH_ArkUI_KeyframeAnimateOption_SetKeyframe(kfOpt, 1, [&node]() {
    node.setTranslate(0, 0, 0);
});
OH_ArkUI_KeyframeAnimateOption_SetIterations(kfOpt, -1);
OH_ArkUI_KeyframeAnimateTo(ctx, kfOpt);
```

---

## 6. 可动画属性映射

### 6.1 RN Animated 支持的属性 → ArkUI C-API

| RN 属性 | ArkUI C-API Attribute | 类型 |
|---------|----------------------|------|
| `transform: [{translateX}]` | `NODE_TRANSLATE` / `NODE_OFFSET` | 非布局 |
| `transform: [{translateY}]` | `NODE_TRANSLATE` / `NODE_OFFSET` | 非布局 |
| `transform: [{scale}]` | `NODE_SCALE` | 非布局 |
| `transform: [{scaleX}]` | `NODE_SCALE` | 非布局 |
| `transform: [{scaleY}]` | `NODE_SCALE` | 非布局 |
| `transform: [{rotate}]` | `NODE_ROTATE` | 非布局 |
| `transform: [{rotateX}]` | `NODE_ROTATE` | 非布局 |
| `transform: [{rotateY}]` | `NODE_ROTATE` | 非布局 |
| `transform: [{perspective}]` | `NODE_TRANSFORM` (matrix) | 非布局 |
| `opacity` | `NODE_OPACITY` | 非布局 |
| `backgroundColor` | `NODE_BACKGROUND_COLOR` | 非布局 |

### 6.2 TransformAnimatedNode 处理

当前 C++ `TransformAnimatedNode::getTransform()` 将所有 transform 操作合并为一个 4x4 矩阵。在 ArkUI 原生动画中，需要拆解为独立属性：

```cpp
// 从动画图中解析目标 transform 属性
struct AnimatableTransform {
    std::string property;       // "translateX", "scale", "rotate" 等
    facebook::react::Tag nodeTag;  // 动画节点 tag
    double fromValue;
    double toValue;
};

// 针对每个 transform 属性独立创建 ArkUI 动画
for (auto& animTransform : transforms) {
    if (animTransform.property == "translateX") {
        // animateTo → 设置 NODE_TRANSLATE
    } else if (animTransform.property == "scale") {
        // animateTo → 设置 NODE_SCALE
    } else if (animTransform.property == "rotate") {
        // animateTo → 设置 NODE_ROTATE
    }
    // ...可同时播放多个属性的动画（ArkUI parallel 支持）
}
```

---

## 7. 架构设计：拦截层

### 7.1 整体架构

```
┌──────────────────────────────────────────────────────────────────┐
│                      JS Thread (一次性)                          │
│  Animated.timing/spring/decay → NativeAnimatedTurboModule       │
│  createAnimatedNode / connectNodes / startAnimatingNode          │
└────────────────────────┬─────────────────────────────────────────┘
                         │
                         ▼
┌──────────────────────────────────────────────────────────────────┐
│            NativeAnimatedTurboModule (拦截判定层)                 │
│                                                                  │
│  startAnimatingNode(animationId, nodeTag, config, callback)      │
│    │                                                             │
│    ├─ 检查 DirectBinding 是否启用                                │
│    ├─ 检查目标 View 是否 DirectBinding 节点                      │
│    ├─ 检查动画属性是否可原生化 (transform/opacity)                │
│    ├─ 检查 easing 是否可映射到 ArkUI Curve                       │
│    │                                                             │
│    ├── ✅ 全部通过 → ArkUI 原生动画路径                          │
│    │     DirectNodeManager::startArkUIAnimation(...)             │
│    │                                                             │
│    └── ❌ 任一不满足 → 保持现有路径                              │
│          AnimatedNodesManager::startAnimatingNode(...)           │
│          → DisplaySoloist 逐帧驱动                               │
│          → synchronouslyUpdateViewOnUIThread                     │
└────────────────────────┬─────────────────────────────────────────┘
                         │ ArkUI 原生路径
                         ▼
┌──────────────────────────────────────────────────────────────────┐
│               DirectNodeManager (ArkUI 动画执行层)               │
│                                                                  │
│  startArkUIAnimation:                                            │
│    1. 解析动画参数 (type/config/transform/iterations)             │
│    2. 映射 Easing → ArkUI_CurveHandle                           │
│    3. 选择 API (animateTo / KeyframeAnimateTo / Animator)        │
│    4. 创建 ArkUI 动画并播放                                      │
│    5. 注册完成回调 → 触发 JS endCallback                         │
│                                                                  │
│  ⚡ 完全在 ArkUI 渲染管线执行                                    │
│  ⚡ 零 C++ 帧计算开销                                            │
│  ⚡ 零 ShadowTree / MountingManager 开销                         │
└──────────────────────────────────────────────────────────────────┘
```

### 7.2 Fallback 策略

不是所有动画都能映射到 ArkUI 原生动画，需要明确的 fallback 策略：

| 场景 | 能否原生化 | 原因 |
|------|:--------:|------|
| timing + transform/opacity | ✅ | 非布局属性，easing 可映射 |
| timing + width/height/margin | ❌ | 布局属性，ArkUI animateTo 不适用 |
| spring + transform/opacity | ✅ | 物理参数直接映射 |
| spring + overshootClamping | ⚠️ | 需 Animator 手动钳制 |
| decay + transform | ✅ | 可用 Animator + 公式 |
| interpolation 节点 | ⚠️ | 需预计算映射表 |
| tracking 节点（跟踪另一个值） | ❌ | 目标值动态变化，无法预测 |
| addition/subtraction 等组合节点 | ⚠️ | 需展开表达式 |

### 7.3 生命周期管理

```cpp
class ArkUIAnimationHandle {
    facebook::react::Tag animationId;
    facebook::react::Tag viewTag;
    ArkUI_AnimatorHandle animator;        // Animator 模式
    ArkUI_CurveHandle curve;              // 曲线句柄
    AnimationEndCallback endCallback;

    void play();
    void stop(bool invokeCallback = true);
    void reset(const folly::dynamic& newConfig);  // resetConfig 支持
    bool isFinished() const;
};

// DirectNodeManager 中管理活跃的 ArkUI 动画
std::unordered_map<facebook::react::Tag, std::unique_ptr<ArkUIAnimationHandle>>
    m_activeArkUIAnimations;
```

**关键生命周期事件**：
- `stopAnimation(animationId)` → `ArkUIAnimationHandle::stop()` → `OH_ArkUI_Animator_Cancel`
- `resetConfig(config)` → `ArkUIAnimationHandle::reset()` → 平滑过渡到新参数
- View 销毁 → 自动取消关联的 ArkUI 动画
- Surface 销毁 → 批量取消所有动画

---

## 8. 逐帧直写：DirectBinding 直接动画通道

### 8.1 方案定位

逐帧直写 是在**保留现有 AnimatedNodesManager/Driver 逐帧计算架构**的前提下，通过**短路 setNativeProps 到 ArkUI 节点的路径**，消除每帧动画更新中最耗时的中间环节。

与 原生托管（ArkUI 原生动画 API 完全接管）不同，逐帧直写 **不改变动画计算方式**（仍由 C++ Driver 每帧计算值），只改变计算结果如何写到屏幕上。

**逐帧直写 的价值**：
- 实现复杂度远低于 原生托管（不需要 Easing 映射、Curve 创建、Animator 生命周期管理）
- 覆盖面更广：原生托管 无法处理的 tracking/interpolation/组合节点等场景，逐帧直写 全部覆盖
- 可以与 原生托管 组合使用：原生托管 处理简单的 timing/spring，逐帧直写 作为通用 fallback

---

### 8.2 当前动画数据流完整追踪

以 App.tsx 的 `translateX` 动画为例，**每帧**执行以下完整链路：

```
【第1步】DisplaySoloist VSync 回调（或 requestAnimationFrame）
  ↓ timestamp

【第2步】NativeAnimatedTurboModule::runUpdates(frameTimeNanos)
  │ 文件: NativeAnimatedTurboModule.cpp:684
  │ 线程: DisplaySoloist 回调线程（非 MAIN 线程）
  ↓

【第3步】AnimatedNodesManager::runUpdates(frameTimeNanos)
  │ 文件: AnimatedNodesManager.cpp:267
  │ ├─ 遍历所有 AnimationDriver
  │ │   └─ FrameBasedAnimationDriver::runAnimationStep()
  │ │       └─ 查 frames 表 → 插值 → ValueAnimatedNode::setValue(nextValue)
  │ ├─ updateNodes()  // 拓扑排序遍历节点图
  │ │   └─ Value(tag=1) → Transform(tag=2) → Style(tag=3) → Props(tag=4)
  │ │       └─ PropsAnimatedNode::updateView()
  │ │           └─ 返回 {viewTag=2, folly::dynamic{"transform": [{"matrix": [16个float]}]}}
  │ └─ 返回 PropUpdatesList
  ↓

【第4步】线程切换 → MAIN 线程
  │ 文件: NativeAnimatedTurboModule.cpp:695
  │ m_ctx.taskExecutor->runTask(TaskThread::MAIN, ...)
  ↓

【第5步】NativeAnimatedTurboModule::setNativeProps(tagsToUpdate)
  │ 文件: NativeAnimatedTurboModule.cpp:712
  │ for (auto& [tag, props] : tagsToUpdate)
  ↓

【第6步】RNInstanceCAPI::synchronouslyUpdateViewOnUIThread(tag, props)
  │ 文件: RNInstanceCAPI.cpp:62
  │ ├─ m_componentInstanceRegistry->findByTag(tag)        ← 哈希查找
  │ ├─ componentInstance->getComponentHandle()             ← 获取组件句柄
  │ ├─ m_scheduler->findComponentDescriptorByHandle_       ← ⚠️ "DO_NOT_USE_THIS_IS_BROKEN"
  │ │   DO_NOT_USE_THIS_IS_BROKEN(componentHandle)
  │ └─ m_mountingManager->updateView(tag, props, componentDescriptor)
  ↓

【第7步】MountingManagerCAPI::updateView(tag, props, componentDescriptor)  ← 🔴 核心瓶颈
  │ 文件: MountingManagerCAPI.cpp:195
  │
  │ ┌─ 7a. findSurfaceIdForComponentInstance()             ← ⚠️ 遍历 parent 链到 root
  │ │       while (parentInstance) { parent = parent->getParent(); }
  │ │       return rootTag % 10 == 1 ? rootTag : nullopt;
  │ │
  │ ├─ 7b. ignoredPropKeys 处理
  │ │       oldKeys = componentInstance->getIgnoredPropKeys();  // {"transform"}
  │ │       for (key in props.keys()) propKeys.insert(key);     // 合并
  │ │
  │ ├─ 7c. componentDescriptor.cloneProps(oldProps, RawProps(props))  ← 🔴🔴🔴 最耗时
  │ │       ├─ RawProps(props): folly::dynamic → RawProps 序列化
  │ │       ├─ cloneProps: 解析 transform 矩阵 → ViewProps 结构体
  │ │       │   └─ 对每个 prop key: parse → type check → convert → store
  │ │       └─ 返回 newProps (shared_ptr<ViewProps>)
  │ │
  │ ├─ 7d. componentInstance->setIgnoredPropKeys({})       ← 临时清空
  │ ├─ 7e. componentInstance->setProps(newProps)            ← 触发 onPropsChanged
  │ │       └─ CppComponentInstance::onPropsChanged()
  │ │           ├─ isTransformManagedByAnimated = ignoredKeys.count("transform") > 0
  │ │           │   → 此时 ignoredKeys 已清空！所以 = false
  │ │           ├─ resolveTransform(layoutMetrics)           ← ⚠️ 再次解析 4x4 矩阵
  │ │           └─ ArkUINode::setTransform(transform, pointScaleFactor)  ← ✅ 最终写入
  │ │               └─ setAttribute(NODE_TRANSFORM, 16 * float)  ← ArkUI C-API
  │ │
  │ ├─ 7f. componentInstance->finalizeUpdates()             ← 再次 transform 检查
  │ └─ 7g. componentInstance->setIgnoredPropKeys(propKeys)  ← 恢复
  │
  └─ 完成一帧
```

### 8.3 逐环节开销分析

| 步骤 | 环节 | 开销来源 | 是否可消除 |
|:----:|------|----------|:----------:|
| 3 | AnimationDriver 计算 + 节点图遍历 | CPU 数学运算 + 拓扑排序 | 逐帧直写 保留 |
| 3 | TransformAnimatedNode::getTransform() | 合并 transform 为 4x4 矩阵 → folly::dynamic | ⚠️ 可简化 |
| 3 | PropsAnimatedNode::updateView() | 组装 `{"transform": [{"matrix": [...]}]}` | ⚠️ 可消除 |
| 4 | 线程切换 MAIN | taskExecutor->runTask | 逐帧直写 保留 |
| 6 | findComponentDescriptorByHandle | `_DO_NOT_USE_THIS_IS_BROKEN` | ✅ 消除 |
| 7a | findSurfaceIdForComponentInstance | 遍历 parent 链 O(depth) | ✅ 消除 |
| 7c | **RawProps(props) + cloneProps** | **folly::dynamic 序列化 + Props 完整重解析** | ✅✅✅ 消除 |
| 7d-7g | ignoredPropKeys save/clear/restore | 3次 set + 2次 props diff | ✅ 消除 |
| 7e | resolveTransform(layoutMetrics) | 4x4 矩阵再次解析 | ✅ 消除 |
| 7e | ArkUINode::setTransform | setAttribute(NODE_TRANSFORM) | 逐帧直写 保留（但可用更高效 API）|

**cloneProps 是核心瓶颈**：每帧调用 `componentDescriptor.cloneProps(oldProps, RawProps(props))`，这涉及：
1. `RawProps` 构造：将 `folly::dynamic` 遍历并序列化
2. `cloneProps`：通过 ComponentDescriptor 的 prop parser 逐字段解析
3. 对于 transform：解析 `[{"matrix": [16个float]}]` → `facebook::react::Transform`
4. 分配新的 `shared_ptr<ViewProps>` — 内存分配+引用计数

这一切都是**无意义的反序列化/重序列化**，因为动画系统已经知道确切的属性和数值。

---

### 8.4 逐帧直写 方案设计：直接属性通道

#### 8.4.1 核心思路

**在 `setNativeProps` 中，绕过 `synchronouslyUpdateViewOnUIThread` → `MountingManagerCAPI::updateView` 的整个 Props 重解析管线，直接将动画值写到 ArkUI 节点。**

```
当前路径（每帧 7+ 步）：
  AnimationDriver → ValueNode → TransformNode → StyleNode → PropsNode
    → folly::dynamic{"transform":[{"matrix":[...]}]}
      → synchronouslyUpdateViewOnUIThread
        → componentDescriptor.cloneProps(oldProps, RawProps(props))  ← 🔴 重解析
          → setProps → onPropsChanged → resolveTransform
            → ArkUINode::setTransform(transform, scale)  ← 16 float 矩阵

逐帧直写 直接路径（每帧 3 步）：
  AnimationDriver → ValueNode.getValue()
    → 直接获取 componentInstance → ArkUINode
      → arkNode.setTranslate(value, 0, 0)  ← 3 float，精准属性
```

#### 8.4.2 两个子方案对比

**逐帧直写-A: setNativeProps 快速路径（最小改动）**

在 `NativeAnimatedTurboModule::setNativeProps` 中新增快速路径，检测到 DirectBinding 节点时跳过 `synchronouslyUpdateViewOnUIThread`，直接操作 ArkUI 节点：

```cpp
// NativeAnimatedTurboModule.cpp — 修改 setNativeProps
void NativeAnimatedTurboModule::setNativeProps(
    PropUpdatesList const& tagsToUpdate) {
  if (auto instance = m_ctx.safeInstance.lock(); instance != nullptr) {
    auto directNodeMgr = instance->getDirectNodeManager();  // 新增
    for (auto const& [tag, props] : tagsToUpdate) {
      if (directNodeMgr && directNodeMgr->isEnabled()) {
        // ✅ 逐帧直写 快速路径：直接写 ArkUI 节点
        directNodeMgr->applyAnimatedProps(tag, props);
      } else {
        // 原路径
        instance->synchronouslyUpdateViewOnUIThread(tag, props);
      }
    }
  }
}
```

`DirectNodeManager::applyAnimatedProps` 实现：

```cpp
void DirectNodeManager::applyAnimatedProps(
    facebook::react::Tag tag, const folly::dynamic& props) {
  auto componentInstance = m_registry->findByTag(tag);
  if (!componentInstance) return;

  auto& arkNode = componentInstance->getLocalRootArkUINode();
  float pointScaleFactor = getPointScaleFactor();

  // 直接解析动画 props 并写入 ArkUI 节点
  for (const auto& [key, value] : props.items()) {
    if (key == "transform") {
      // props["transform"] = [{"matrix": [16 floats]}]
      auto& matrix = value[0]["matrix"];
      facebook::react::Transform transform;
      for (int i = 0; i < 16; i++) {
        transform.matrix[i] = matrix[i].asDouble();
      }
      arkNode.setTransform(transform, pointScaleFactor);
    } else if (key == "opacity") {
      arkNode.setOpacity(value.asDouble());
    } else if (key == "backgroundColor") {
      arkNode.setBackgroundColor(static_cast<uint32_t>(value.asDouble()));
    }
    // 其他属性按需添加
  }
}
```

**逐帧直写-A 省掉的环节**：
- ❌ ~~findComponentDescriptorByHandle_DO_NOT_USE_THIS_IS_BROKEN~~
- ❌ ~~findSurfaceIdForComponentInstance (遍历 parent 链)~~
- ❌ ~~RawProps 构造~~
- ❌ ~~componentDescriptor.cloneProps (Props 完整重解析)~~
- ❌ ~~setIgnoredPropKeys 三次操作~~
- ❌ ~~setProps → onPropsChanged 全量属性 diff~~
- ❌ ~~resolveTransform 重复解析~~
- ❌ ~~finalizeUpdates 重复检查~~

**逐帧直写-A 仍然保留的开销**：
- 仍通过节点图遍历（Value → Transform → Style → Props），生成 `folly::dynamic`
- `TransformAnimatedNode::getTransform()` 仍合并为 4x4 矩阵 → `folly::dynamic` 序列化
- `applyAnimatedProps` 中仍需解析 `folly::dynamic` 取出 matrix

---

**逐帧直写-B: 直接值通道（最优路径）**

跳过整个 PropsAnimatedNode → folly::dynamic 管线，直接从 ValueAnimatedNode 取值写到 ArkUI 节点：

```cpp
// 新增类：DirectAnimationChannel — 缓存动画属性与 ArkUI 节点的直接绑定
struct DirectAnimationBinding {
  facebook::react::Tag viewTag;
  ComponentInstance::Weak componentInstance;
  // 从动画图解析出的属性描述
  struct PropertyTarget {
    std::string property;       // "translateX", "opacity", "scale" ...
    facebook::react::Tag valueNodeTag;  // ValueAnimatedNode tag
  };
  std::vector<PropertyTarget> targets;
};

class DirectAnimationChannel {
public:
  // 在 connectAnimatedNodeToView 时建立绑定
  void registerBinding(
      facebook::react::Tag propsNodeTag,
      facebook::react::Tag viewTag,
      AnimatedNodesManager& nodesManager,
      ComponentInstanceRegistry& registry);

  // 每帧调用：直接从 ValueNode 取值 → ArkUI 节点
  void applyUpdates(
      AnimatedNodesManager& nodesManager,
      float pointScaleFactor);

private:
  std::unordered_map<facebook::react::Tag,  // propsNodeTag
      DirectAnimationBinding> m_bindings;
};
```

核心实现 `applyUpdates`：

```cpp
void DirectAnimationChannel::applyUpdates(
    AnimatedNodesManager& nodesManager,
    float pointScaleFactor) {
  for (auto& [propsNodeTag, binding] : m_bindings) {
    auto comp = binding.componentInstance.lock();
    if (!comp) continue;
    auto& arkNode = comp->getLocalRootArkUINode();

    for (auto& target : binding.targets) {
      auto& valueNode = nodesManager.getValueNodeByTag(target.valueNodeTag);
      double value = valueNode.getOutputAsDouble();

      // 直接写入精确的 ArkUI 属性
      if (target.property == "translateX") {
        arkNode.setTranslate(static_cast<float>(value), 0, 0);
      } else if (target.property == "translateY") {
        arkNode.setTranslate(0, static_cast<float>(value), 0);
      } else if (target.property == "scale") {
        // NOTE: ArkUINode 目前没有 setScale，需新增
        // 或使用 setTransform 构建纯缩放矩阵
        auto transform = facebook::react::Transform::Scale(value, value, 1);
        arkNode.setTransform(transform, pointScaleFactor);
      } else if (target.property == "opacity") {
        arkNode.setOpacity(static_cast<float>(value));
      } else if (target.property == "rotate") {
        auto transform = facebook::react::Transform::Rotate(0, 0, value);
        arkNode.setTransform(transform, pointScaleFactor);
      }
    }
  }
}
```

**逐帧直写-B 在 `runUpdates` 中的集成**：

```cpp
// NativeAnimatedTurboModule::runUpdates 修改
void NativeAnimatedTurboModule::runUpdates(long long frameTimeNanos) {
  auto lock = this->acquireLock();
  try {
    // 第1步：仍由 Driver 计算 ValueAnimatedNode 的值
    auto tagsToUpdate = this->m_animatedNodesManager.runUpdates(frameTimeNanos);

    // 第2步：逐帧直写-B 直接通道（在 MAIN 线程）
    m_ctx.taskExecutor->runTask(TaskThread::MAIN,
      [weakSelf = weak_from_this(), tagsToUpdate = std::move(tagsToUpdate)] {
        auto self = weakSelf.lock();
        if (!self) return;

        // ✅ 逐帧直写-B: 使用直接通道更新已注册的绑定
        if (self->m_directChannel) {
          self->m_directChannel->applyUpdates(
              self->m_animatedNodesManager,
              self->getPointScaleFactor());
          return;  // 跳过 setNativeProps
        }

        // Fallback: 原路径
        self->setNativeProps(tagsToUpdate);
      });
  } catch (...) { /* ... */ }
}
```

**逐帧直写-B 额外省掉的环节**（相比 逐帧直写-A）：
- ❌ ~~PropsAnimatedNode::updateView() — 不再组装 folly::dynamic~~
- ❌ ~~StyleAnimatedNode::getStyle() — 不再收集样式~~
- ❌ ~~TransformAnimatedNode::getTransform() — 不再合并 4x4 矩阵~~
- ❌ ~~folly::dynamic 的创建/序列化/解析~~
- ✅ 直接从 ValueAnimatedNode::getOutputAsDouble() 取 double → 一步写到 ArkUI

---

### 8.5 逐帧直写-B 绑定建立过程

在 `connectAnimatedNodeToView(propsNodeTag, viewTag)` 时分析动画图结构：

```cpp
void DirectAnimationChannel::registerBinding(
    facebook::react::Tag propsNodeTag,
    facebook::react::Tag viewTag,
    AnimatedNodesManager& nodesManager,
    ComponentInstanceRegistry& registry) {

  auto comp = registry.findByTag(viewTag);
  if (!comp) return;

  DirectAnimationBinding binding;
  binding.viewTag = viewTag;
  binding.componentInstance = comp;

  // 解析 PropsNode → StyleNode → TransformNode 链
  auto& propsNode = dynamic_cast<PropsAnimatedNode&>(
      nodesManager.getNodeByTag(propsNodeTag));

  // propsNode 的 m_tagByPropName: {"style": styleNodeTag}
  // styleNode 的 m_tagByPropName: {"transform": transformNodeTag, "opacity": valueNodeTag}
  // transformNode 的 m_transforms: [{property:"translateX", nodeTag: valueNodeTag}]

  // 递归解析，找到所有叶子 ValueAnimatedNode 及其属性名
  // 例如对 App.tsx：translateX → valueNodeTag=1
  parseNodeGraph(propsNodeTag, nodesManager, binding.targets);

  if (!binding.targets.empty()) {
    m_bindings[propsNodeTag] = std::move(binding);
  }
}

void DirectAnimationChannel::parseNodeGraph(
    facebook::react::Tag nodeTag,
    AnimatedNodesManager& nodesManager,
    std::vector<DirectAnimationBinding::PropertyTarget>& targets) {
  auto& node = nodesManager.getNodeByTag(nodeTag);

  if (auto* propsNode = dynamic_cast<PropsAnimatedNode*>(&node)) {
    // 遍历 props → style/value 子节点
    for (auto& childTag : propsNode->getChildrenTags()) {
      parseNodeGraph(childTag, nodesManager, targets);
    }
  } else if (auto* styleNode = dynamic_cast<StyleAnimatedNode*>(&node)) {
    for (auto& childTag : styleNode->getChildrenTags()) {
      parseNodeGraph(childTag, nodesManager, targets);
    }
  } else if (auto* transformNode = dynamic_cast<TransformAnimatedNode*>(&node)) {
    // 从 transformNode 的配置中提取每个 transform 属性 + 对应 valueNode
    for (auto& config : transformNode->getTransforms()) {
      if (auto* animated = std::get_if<AnimatedTransformConfig>(&config)) {
        targets.push_back({
          .property = animated->property,
          .valueNodeTag = animated->nodeTag
        });
      }
    }
  } else if (auto* valueNode = dynamic_cast<ValueAnimatedNode*>(&node)) {
    // 直接值属性（如 opacity）
    targets.push_back({
      .property = "opacity",  // 需从父节点传递属性名
      .valueNodeTag = nodeTag
    });
  }
}
```

### 8.6 App.tsx 场景下 逐帧直写-B 的完整帧流程

```
【优化后每帧流程】

1. DisplaySoloist 回调 (timestamp)
   ↓
2. FrameBasedAnimationDriver::runAnimationStep()
   └─ 查 frames[frameIndex] → ValueAnimatedNode::setValue(nextValue)
   └─ nextValue = fromValue + (toValue - fromValue) * frames[idx]
   ↓
3. DirectAnimationChannel::applyUpdates() — 在 MAIN 线程
   ├─ valueNode.getOutputAsDouble() → 例如 123.45
   └─ arkNode.setTranslate(123.45f, 0, 0)
       └─ setAttribute(NODE_TRANSLATE, {123.45, 0, 0})  ← 一次 ArkUI 调用

总计：1次 Driver 计算 + 1次 ArkUI setAttribute
```

对比当前路径：

| 指标 | 当前路径 | 逐帧直写-A | 逐帧直写-B |
|------|---------|------|------|
| ArkUI 调用 | `NODE_TRANSFORM` (16 float) | `NODE_TRANSFORM` (16 float) | `NODE_TRANSLATE` (3 float) |
| Props 解析 | cloneProps 全量 | ❌ 跳过 | ❌ 跳过 |
| folly::dynamic | 创建 + 序列化 + 解析 | 创建 + 轻量解析 | ❌ 完全跳过 |
| 矩阵运算 | TransformNode 合并 + resolveTransform | TransformNode 合并 | ❌ 跳过 |
| findComponentDescriptor | 每帧 | ❌ 跳过 | ❌ 跳过 |
| findSurfaceId (遍历 parent) | 每帧 | ❌ 跳过 | ❌ 跳过 |
| ignoredPropKeys 操作 | 3次/帧 | ❌ 跳过 | ❌ 跳过 |
| 内存分配 | shared_ptr<Props> 每帧 | ❌ 跳过 | ❌ 跳过 |
| 改动范围 | — | 约 50 行 | 约 200 行 |

### 8.7 逐帧直写 需要注意的边界问题

#### 8.7.1 多属性同时动画

当一个 View 同时有多个动画属性时（如 translateX + scale + opacity），逐帧直写-B 需正确处理：

```cpp
// 多 transform 属性时需合并为一次 setTransform 调用
facebook::react::Transform composedTransform;
for (auto& target : binding.targets) {
  double value = nodesManager.getValueNodeByTag(target.valueNodeTag)
      .getOutputAsDouble();
  if (target.property == "translateX") {
    composedTransform = composedTransform *
        facebook::react::Transform::Translate(value, 0, 0);
  } else if (target.property == "scale") {
    composedTransform = composedTransform *
        facebook::react::Transform::Scale(value, value, 1);
  }
  // ... 其他 transform 属性
}
arkNode.setTransform(composedTransform, pointScaleFactor);
// opacity 单独设置
arkNode.setOpacity(opacityValue);
```

> **注意**：如果只有单一 translateX/translateY，可使用 `setTranslate`（3 float）而非 `setTransform`（16 float），性能更优。

#### 8.7.2 与非动画 Props 更新的同步

当 JS 侧同时更新动画属性和非动画属性（如 backgroundColor 变化 + translateX 动画）时：
- 逐帧直写 通道处理动画属性（transform/opacity）
- 非动画属性仍通过正常的 ShadowTree → MountingManager 路径
- 不冲突：`setTranslate`/`setOpacity` 与 `setBackgroundColor` 是独立的 ArkUI 属性

#### 8.7.3 动画结束时的状态同步

动画结束后需确保最终值同步到 ComponentInstance 的 Props，以防后续非动画更新覆盖：

```cpp
// 动画结束回调中
void onAnimationFinished(Tag viewTag, const std::string& property, double finalValue) {
  // 通知 ComponentInstance 记录动画最终值
  // 确保下次 setProps → onPropsChanged 时不会回退到动画前的值
}
```

#### 8.7.4 NODE_TRANSLATE vs NODE_TRANSFORM 的选择

| 场景 | 推荐 API | 原因 |
|------|---------|------|
| 仅 translateX 或 translateY | `NODE_TRANSLATE` | 3 float，最轻量 |
| 仅 scale | `NODE_SCALE` (如果存在) 或 `NODE_TRANSFORM` | 需检查 ArkUI 支持 |
| 仅 rotate | `NODE_ROTATE` (如果存在) 或 `NODE_TRANSFORM` | 需检查 ArkUI 支持 |
| 多个 transform 属性组合 | `NODE_TRANSFORM` | 必须用 4x4 矩阵 |
| opacity | `NODE_OPACITY` | 1 float |

---

### 8.8 逐帧直写 与 原生托管 的协同策略

```
                          动画请求
                            │
                  ┌─────────┴─────────┐
                  ▼                   ▼
           原生托管 可处理？            原生托管 不可处理
         (简单 timing/spring      (tracking/interpolation/
          + 可映射 easing          组合节点/自定义 easing)
          + 非布局属性)
                  │                   │
                  ▼                   ▼
         ArkUI 原生动画         逐帧直写 可处理？
         (animateTo/Animator)   (DirectBinding 节点
                                 + 非布局属性)
                                      │
                               ┌──────┴──────┐
                               ▼             ▼
                         逐帧直写-B 直接通道    原有路径
                         (Driver计算      (synchronouslyUpdate
                          + 直接写ArkUI)   ViewOnUIThread)
```

**分层 fallback**：
- **原生托管 层**：timing + 可映射 easing → ArkUI animateTo（零帧计算）
- **逐帧直写-B 层**：任意动画 + DirectBinding 节点 → Driver 计算 + 直接写 ArkUI（省掉 cloneProps）
- **原有层**：非 DirectBinding 节点或布局属性 → 完整 synchronouslyUpdateViewOnUIThread 路径

---

## 9. 总结

本方案提供了 **逐帧直写 + 原生托管 两级优化架构**：

**原生托管（ArkUI 原生动画）**：在 `NativeAnimatedTurboModule::startAnimatingNode` 处设置拦截判定层，对于满足条件的动画（DirectBinding 节点 + 非布局属性 + 可映射 easing），将 RN 的动画参数翻译为 ArkUI C-API 原生动画调用，实现动画完全在 ArkUI 渲染管线内执行，**零 C++ 帧计算开销**。

**逐帧直写（DirectBinding 直接通道）**：在 `setNativeProps` 处短路属性写入路径，跳过 `componentDescriptor.cloneProps` / `RawProps` / `onPropsChanged` 等重量级环节，将 AnimationDriver 计算的值直接写到 ArkUI 节点。逐帧直写-B 方案进一步跳过 folly::dynamic 序列化和节点图输出管线，**每帧仅需 1 次 Driver 计算 + 1 次 ArkUI setAttribute**。

**三种动画的映射核心（原生托管）**：
- **Timing**：easing 映射四层策略（直接 → 贝塞尔近似 → Steps → Animator fallback）
- **Spring**：`stiffness/damping/mass` 1:1 映射到 `InterpolatingSpring`
- **Decay**：Animator onFrame 精确驱动指数衰减公式

**逐帧直写 的核心瓶颈消除**：
- 消除每帧 `cloneProps` 重解析（最大瓶颈）
- 消除 `findComponentDescriptorByHandle_DO_NOT_USE_THIS_IS_BROKEN`
- 消除 `findSurfaceIdForComponentInstance` 的 parent 链遍历
- 逐帧直写-B 额外消除 folly::dynamic 序列化和 4x4 矩阵合并

**最终效果**：
- 原生托管 场景（App.tsx translateX 往返动画）：识别为 `timing + easeInOut + loop(ALTERNATE)`，1 个 `OH_ArkUI_AnimateTo` 调用，完全原生
- 逐帧直写 场景（复杂动画图）：每帧 1 次 Driver 计算 + 1 次 `setTranslate(value, 0, 0)`，跳过全部中间层

---

## 10. 关键源码文件索引

| 文件 | 作用 |
|------|------|
| `packages/tester/App.tsx` | 测试动画应用 |
| `RNOH/DirectNodeManager.h/cpp` | DirectBinding 核心管理器 |
| `RNOH/DirectNodeManagerInterface.h` | DirectBinding 接口定义 |
| `UIManagerBinding.cpp` | JS ↔ Native UI 操作拦截层 |
| `RNOH/RNInstanceCAPI.cpp` | `synchronouslyUpdateViewOnUIThread` 实现 |
| `Animated/NativeAnimatedTurboModule.cpp` | 原生动画 TurboModule（拦截入口） |
| `Animated/AnimatedNodesManager.cpp` | 动画节点图管理 + runUpdates |
| `Animated/Nodes/PropsAnimatedNode.h` | 动画属性输出节点 |
| `Animated/Nodes/TransformAnimatedNode.cpp` | Transform 节点（属性拆解参考） |
| `Animated/Nodes/StyleAnimatedNode.h` | Style 节点 |
| `Animated/Drivers/FrameBasedAnimationDriver.cpp` | Timing 驱动（frames 查表） |
| `Animated/Drivers/SpringAnimationDriver.cpp` | Spring 物理模型 |
| `Animated/Drivers/DecayAnimationDriver.cpp` | Decay 驱动 |
| `Libraries/Animated/Easing.js` | JS Easing 函数全集 |
| `Libraries/Animated/animations/TimingAnimation.js` | Timing 动画 → frames 预采样 |
| `Libraries/Animated/animations/SpringAnimation.js` | Spring 配置转换逻辑 |
| `Libraries/Animated/SpringConfig.js` | tension/friction → stiffness/damping |

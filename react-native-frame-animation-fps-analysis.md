# React Native 帧动画帧率分析报告

## 1. 概述

本文档分析 React Native 帧动画 (Frame Animation) 在 JS 端和各原生平台的帧率设置情况。

---

## 2. JS 端帧率

### 2.1 固定 60fps

**文件**: `packages/react-native/Libraries/Animated/animations/TimingAnimation.js`

```javascript
__getNativeAnimationConfig(): {
  const frameDuration = 1000.0 / 60.0;  // ≈ 16.67ms，固定 60fps
  const frames = [];
  const numFrames = Math.round(this._duration / frameDuration);
  for (let frame = 0; frame < numFrames; frame++) {
    frames.push(this._easing(frame / numFrames));
  }
  frames.push(this._easing(1));
  return {
    type: 'frames',
    frames,
    toValue: this._toValue,
    iterations: this.__iterations,
    platformConfig: this._platformConfig,
  };
}
```

### 2.2 JS 端动画执行

当 `useNativeDriver: false` 时，JS 端通过 `requestAnimationFrame` 驱动动画：

```javascript
start(fromValue, onUpdate, onEnd, previousAnimation, animatedValue) {
  // ...
  if (!useNativeDriver) {
    if (this._duration === 0) {
      this._onUpdate(this._toValue);
      this.__notifyAnimationEnd({finished: true});
    } else {
      this._animationFrame = requestAnimationFrame(() => this.onUpdate());
    }
  }
}

onUpdate() {
  // 基于时间差计算动画进度，而非固定帧率
  const now = Date.now();
  const progress = (now - this._startTime) / this._duration;
  // ...
  if (this.__active) {
    this._animationFrame = requestAnimationFrame(this.onUpdate.bind(this));
  }
}
```

---

## 3. 原生侧帧率

### 3.1 Android 平台

**文件**: `ReactAndroid/src/main/java/com/facebook/react/animated/FrameBasedAnimationDriver.kt`

```kotlin
internal class FrameBasedAnimationDriver(config: ReadableMap) : AnimationDriver() {
  // ...
  
  override fun runAnimationStep(frameTimeNanos: Long) {
    val timeFromStartMillis = (frameTimeNanos - startFrameTimeNanos) / 1000000
    val frameIndex = Math.round(timeFromStartMillis / FRAME_TIME_MILLIS).toInt()
    // ...
  }

  companion object {
    // 60FPS
    private const val FRAME_TIME_MILLIS = 1000.0 / 60.0
  }
}
```

**结论**: Android 原生侧固定 **60fps**

---

### 3.2 iOS 平台

**文件**: `Libraries/NativeAnimation/Drivers/RCTAnimationDriver.h`

```objc
static CGFloat RCTSingleFrameInterval = (CGFloat)(1.0 / 60.0);
```

**文件**: `Libraries/NativeAnimation/Drivers/RCTFrameAnimation.mm`

```objc
- (void)stepAnimationWithTime:(NSTimeInterval)currentTime {
  // ...
  NSUInteger startIndex = floor(currentDuration / RCTSingleFrameInterval);
  NSUInteger nextIndex = startIndex + 1;
  // ...
}
```

**结论**: iOS 原生侧固定 **60fps**

---

### 3.3 HarmonyOS 平台

**文件**: `RNOHCorePackage/TurboModules/Animated/Drivers/FrameBasedAnimationDriver.cpp`

```cpp
// 60 FPS is hardcoded in React Native
double FRAME_TIME_MILLIS = 1000.0 / 60.0;

void FrameBasedAnimationDriver::runAnimationStep(long long frameTimeNanos) {
  // ...
  auto timeFromStart = frameTimeNanos - m_startTimeNanos;
  double timeFromStartMillis = timeFromStart / 1e6;
  auto frameIndex =
      static_cast<uint64_t>((timeFromStartMillis) / FRAME_TIME_MILLIS);
  // ...
}
```

**结论**: HarmonyOS 原生侧固定 **60fps**

---

## 4. 各平台帧率汇总

| 平台 | 帧率 | 每帧时间 | 常量定义 | 是否硬编码 |
|------|------|----------|----------|------------|
| **JS 端** | 60fps | 16.67ms | `frameDuration = 1000.0 / 60.0` | ✅ 是 |
| **Android** | 60fps | 16.67ms | `FRAME_TIME_MILLIS = 1000.0 / 60.0` | ✅ 是 |
| **iOS** | 60fps | 16.67ms | `RCTSingleFrameInterval = 1.0 / 60.0` | ✅ 是 |
| **HarmonyOS** | 60fps | 16.67ms | `FRAME_TIME_MILLIS = 1000.0 / 60.0` | ✅ 是 |

---

## 5. 动画执行模式对比

### 5.1 Native Driver 模式 (`useNativeDriver: true`)

```
┌─────────────────────────────────────────────────────────────┐
│                    Native Driver 动画流程                     │
├─────────────────────────────────────────────────────────────┤
│                                                             │
│  JS Thread:                                                 │
│  ┌─────────────────────────────────────────────────────┐   │
│  │ TimingAnimation.__getNativeAnimationConfig()         │   │
│  │     ↓                                                │   │
│  │ 生成 frames 数组 (按 60fps 计算帧数)                  │   │
│  │     ↓                                                │   │
│  │ NativeAnimatedModule.startAnimatingNode(config)      │   │
│  └─────────────────────────────────────────────────────┘   │
│                          │                                  │
│                          ▼                                  │
│  Native Thread:                                             │
│  ┌─────────────────────────────────────────────────────┐   │
│  │ FrameBasedAnimationDriver.runAnimationStep()         │   │
│  │     ↓                                                │   │
│  │ 根据 frameTimeNanos 计算 frameIndex                  │   │
│  │     ↓                                                │   │
│  │ 从 frames[frameIndex] 获取插值进度                   │   │
│  │     ↓                                                │   │
│  │ 更新 AnimatedValue → 直接更新 View 属性              │   │
│  └─────────────────────────────────────────────────────┘   │
│                                                             │
└─────────────────────────────────────────────────────────────┘
```

**特点**:
- 动画完全在原生线程执行
- 不阻塞 JS 线程
- 帧率可以匹配设备刷新率（虽然 frames 按 60fps 生成）
- 性能更好，更流畅

### 5.2 JS Driver 模式 (`useNativeDriver: false`)

```
┌─────────────────────────────────────────────────────────────┐
│                     JS Driver 动画流程                        │
├─────────────────────────────────────────────────────────────┤
│                                                             │
│  JS Thread:                                                 │
│  ┌─────────────────────────────────────────────────────┐   │
│  │ requestAnimationFrame (60fps 目标)                   │   │
│  │     ↓                                                │   │
│  │ TimingAnimation.onUpdate()                           │   │
│  │     ↓                                                │   │
│  │ 基于时间差计算 easing 进度                           │   │
│  │     ↓                                                │   │
│  │ AnimatedValue._updateValue()                         │   │
│  │     ↓                                                │   │
│  │ setNativeProps() ──────────────────────────────────┼───┐│
│  └─────────────────────────────────────────────────────┘   ││
│                                                             ││
│  Native Thread:                                             ││
│  ┌─────────────────────────────────────────────────────┐   ││
│  │ 接收 setNativeProps 更新 View 属性                   │◀──┘│
│  └─────────────────────────────────────────────────────┘    │
│                                                             │
└─────────────────────────────────────────────────────────────┘
```

**特点**:
- 动画在 JS 线程执行
- 每帧需要跨线程通信
- JS 线程繁忙时可能掉帧
- 支持更多属性动画（如 layout 属性）

---

## 6. 实际渲染帧率

### 6.1 设备刷新率影响

虽然动画逻辑按 60fps 计算，但实际渲染帧率取决于：

| 设备刷新率 | 理论最大帧率 | 动画逻辑帧率 |
|------------|--------------|--------------|
| 60Hz | 60fps | 60fps |
| 90Hz | 90fps | 60fps (逻辑) |
| 120Hz | 120fps | 60fps (逻辑) |

### 6.2 高刷新率设备的影响

在高刷新率设备上：
- **Native Driver**: 可以利用更高刷新率，通过插值使动画更平滑
- **JS Driver**: 受 `requestAnimationFrame` 限制，通常仍为 60fps

---

## 7. 各平台插帧操作对比

### 7.1 什么是插帧操作

插帧操作是指在预生成的 60fps 帧数据之间进行**线性插值**，使动画在高刷新率设备（90Hz/120Hz）上更加流畅。

### 7.2 iOS - ✅ 有插帧操作

**文件**: `Libraries/NativeAnimation/Drivers/RCTFrameAnimation.mm`

```objc
- (void)stepAnimationWithTime:(NSTimeInterval)currentTime {
  // ...
  NSUInteger startIndex = floor(currentDuration / RCTSingleFrameInterval);
  NSUInteger nextIndex = startIndex + 1;
  
  // Do a linear remap of the two frames to safeguard against variable framerates
  NSNumber *fromFrameValue = _frames[startIndex];
  NSNumber *toFrameValue = _frames[nextIndex];
  NSTimeInterval fromInterval = (double)startIndex * RCTSingleFrameInterval;
  NSTimeInterval toInterval = (double)nextIndex * RCTSingleFrameInterval;

  // Interpolate between the individual frames to ensure the animations are
  // smooth and of the proper duration regardless of the framerate.
  CGFloat frameOutput = RCTInterpolateValue(
      currentDuration,
      fromInterval,
      toInterval,
      fromFrameValue.doubleValue,
      toFrameValue.doubleValue,
      EXTRAPOLATE_TYPE_EXTEND,
      EXTRAPOLATE_TYPE_EXTEND);
  // ...
}
```

**说明**: iOS 会在相邻两帧之间进行**线性插值**，确保在不同刷新率设备上动画都能流畅。

### 7.3 Android - ❌ 没有插帧操作

**文件**: `ReactAndroid/.../animated/FrameBasedAnimationDriver.kt`

```kotlin
override fun runAnimationStep(frameTimeNanos: Long) {
  val timeFromStartMillis = (frameTimeNanos - startFrameTimeNanos) / 1000000
  val frameIndex = Math.round(timeFromStartMillis / FRAME_TIME_MILLIS).toInt()
  // ...
  nextValue = fromValue + frames[frameIndex] * (toValue - fromValue)
}
```

**说明**: Android 直接使用 `Math.round()` 四舍五入取最近的帧索引，**没有在帧之间进行插值**。

### 7.4 HarmonyOS - ✅ 有插帧操作

**文件**: `RNOHCorePackage/TurboModules/Animated/Drivers/FrameBasedAnimationDriver.cpp`

```cpp
void FrameBasedAnimationDriver::resetConfig(folly::dynamic const& config) {
  // 预计算每帧之间的速度
  for (auto i = 0; i < numberOfFrames - 1; i++) {
    m_speeds[i] =
        (frames[i + 1].asDouble() - frames[i].asDouble()) / FRAME_TIME_MILLIS;
    m_frames[i] = frames[i].asDouble();
  }
}

void FrameBasedAnimationDriver::runAnimationStep(long long frameTimeNanos) {
  // ...
  double timeStartMillis = frameIndex * FRAME_TIME_MILLIS;
  double distanceStart = m_frames[frameIndex];

  // 在帧之间进行线性插值
  nextValue = m_fromValue +
      (m_toValue - m_fromValue) *
          (distanceStart +
           (timeFromStartMillis - timeStartMillis) * m_speeds[frameIndex]);
}
```

**说明**: HarmonyOS 预计算了每帧之间的速度 (`m_speeds`)，根据实际时间进行**线性插值**。

### 7.5 插帧操作对比汇总

| 平台 | 插帧操作 | 实现方式 | 高刷适配 |
|------|----------|----------|----------|
| **iOS** | ✅ 有 | `RCTInterpolateValue` 线性插值 | ✅ 更流畅 |
| **Android** | ❌ 无 | 直接取最近帧索引 | ⚠️ 可能卡顿 |
| **HarmonyOS** | ✅ 有 | 预计算速度 + 线性插值 | ✅ 更流畅 |

### 7.6 在 120Hz 设备上的表现差异

```
帧数据 (60fps): [0, 0.5, 1.0]  (每帧 16.67ms)

120Hz 设备实际调用时机 (每 8.33ms):
├── t=0ms      → 帧0
├── t=8.33ms   → 帧0和帧1之间
├── t=16.67ms  → 帧1
├── t=25ms     → 帧1和帧2之间
└── t=33.33ms  → 帧2

iOS/HarmonyOS (有插帧):
├── t=8.33ms → 插值计算 = 0.25 ✅ 平滑过渡
└── t=25ms   → 插值计算 = 0.75 ✅ 平滑过渡

Android (无插帧):
├── t=8.33ms → round(0.5) = 帧1 = 0.5 ⚠️ 跳跃
└── t=25ms   → round(1.5) = 帧2 = 1.0 ⚠️ 跳跃
```

### 7.7 iOS 90Hz 设备插值实现详解

#### 基础数据

```
JS 端生成的 frames 数组 (60fps, 假设 duration=100ms):
├── frames[0] = 0.0    (t=0ms)
├── frames[1] = 0.17   (t=16.67ms)
├── frames[2] = 0.33   (t=33.33ms)
├── frames[3] = 0.50   (t=50ms)
├── frames[4] = 0.67   (t=66.67ms)
├── frames[5] = 0.83   (t=83.33ms)
└── frames[6] = 1.0    (t=100ms)

RCTSingleFrameInterval = 1.0 / 60.0 = 0.01667秒 = 16.67ms
```

#### 90Hz 设备调用时机

90Hz 设备每 **11.11ms** 调用一次 `stepAnimationWithTime`：

```
调用序列:
├── t=0ms       → 第1次调用
├── t=11.11ms   → 第2次调用 (在帧0和帧1之间)
├── t=22.22ms   → 第3次调用 (在帧1和帧2之间)
├── t=33.33ms   → 第4次调用 (恰好在帧2)
├── t=44.44ms   → 第5次调用 (在帧2和帧3之间)
├── ...
```

#### iOS 插值代码逻辑

```objc
- (void)stepAnimationWithTime:(NSTimeInterval)currentTime {
    // currentDuration = 当前时间 - 动画开始时间
    NSTimeInterval currentDuration = (currentTime - _animationStartTime);
    
    // Step 1: 计算当前时间落在哪两帧之间
    NSUInteger startIndex = floor(currentDuration / RCTSingleFrameInterval);
    NSUInteger nextIndex = startIndex + 1;
    
    // Step 2: 获取这两帧的值
    NSNumber *fromFrameValue = _frames[startIndex];
    NSNumber *toFrameValue = _frames[nextIndex];
    
    // Step 3: 计算这两帧对应的时间点
    NSTimeInterval fromInterval = (double)startIndex * RCTSingleFrameInterval;
    NSTimeInterval toInterval = (double)nextIndex * RCTSingleFrameInterval;
    
    // Step 4: 线性插值
    CGFloat frameOutput = RCTInterpolateValue(
        currentDuration,      // 当前时间
        fromInterval,         // 起始帧时间
        toInterval,           // 结束帧时间
        fromFrameValue,       // 起始帧值
        toFrameValue,         // 结束帧值
        EXTRAPOLATE_TYPE_EXTEND,
        EXTRAPOLATE_TYPE_EXTEND);
}
```

#### 具体插值计算示例 (t=11.11ms)

```
Step 1: 计算帧索引
├── startIndex = floor(11.11 / 16.67) = floor(0.667) = 0
└── nextIndex = 0 + 1 = 1

Step 2: 获取帧值
├── fromFrameValue = frames[0] = 0.0
└── toFrameValue = frames[1] = 0.17

Step 3: 计算时间区间
├── fromInterval = 0 * 16.67 = 0ms
└── toInterval = 1 * 16.67 = 16.67ms

Step 4: 线性插值公式
frameOutput = fromValue + (currentTime - fromInterval) * (toValue - fromValue) / (toInterval - fromInterval)
            = 0.0 + (11.11 - 0) * (0.17 - 0.0) / (16.67 - 0)
            = 0.0 + 11.11 * 0.17 / 16.67
            = 0.0 + 1.889 / 16.67
            = 0.113

最终输出: 0.113 (介于 frames[0]=0.0 和 frames[1]=0.17 之间)
```

#### 插值公式图示

```
帧数据:     [0.0]────────────[0.17]────────────[0.33]
时间轴:       0ms              16.67ms           33.33ms
             │                  │                  │
             │    ▼ t=11.11ms   │                  │
             │    │             │                  │
             └────┴─────────────┘                  │
                  │                                │
                  │  插值计算:                      │
                  │  progress = (11.11-0)/(16.67-0) = 0.667
                  │  value = 0.0 + 0.667 * (0.17-0.0) = 0.113
                  │                                │
                  ▼                                │
              输出: 0.113                          │
```

#### 90Hz 完整插值序列

| 时间 | 帧区间 | 插值进度 | 实际输出 | 备注 |
|------|--------|----------|----------|------|
| 0ms | [0,1] | 0.0 | 0.0 | 起始 |
| 11.11ms | [0,1] | 0.667 | 0.113 | ← 插值 |
| 22.22ms | [1,2] | 0.333 | 0.223 | ← 插值 |
| 33.33ms | [2,3] | 0.0 | 0.33 | 恰好对齐 |
| 44.44ms | [2,3] | 0.667 | 0.447 | ← 插值 |
| 55.55ms | [3,4] | 0.333 | 0.557 | ← 插值 |
| 66.67ms | [4,5] | 0.0 | 0.67 | 恰好对齐 |
| 77.78ms | [4,5] | 0.667 | 0.777 | ← 插值 |
| 88.89ms | [5,6] | 0.333 | 0.887 | ← 插值 |
| 100ms | [6,6] | 1.0 | 1.0 | 结束 |

#### iOS vs Android 对比 (t=11.11ms)

| 项目 | iOS (有插帧) | Android (无插帧) |
|------|--------------|------------------|
| **计算方式** | 线性插值 | Math.round() 取最近帧 |
| **帧索引** | 在 [0,1] 之间插值 | round(0.667) = 1 |
| **输出值** | 0.113 | 0.17 |
| **误差** | 0 (精确插值) | 0.057 (跳跃) |
| **视觉效果** | ✅ 平滑过渡 | ⚠️ 轻微卡顿 |

---

## 8. 帧动画与 useNativeDriver 的关系

### 8.1 核心结论

**FrameBasedAnimationDriver（帧动画）对应的是 `useNativeDriver: true`**

### 8.2 两种模式的驱动方式

| 配置 | 执行位置 | 驱动方式 | 动画驱动类 |
|------|----------|----------|------------|
| `useNativeDriver: true` | 原生线程 | FrameBasedAnimationDriver | Android/iOS/HarmonyOS 原生实现 |
| `useNativeDriver: false` | JS 线程 | requestAnimationFrame | TimingAnimation.onUpdate() |

### 8.3 JS 端分发逻辑

**文件**: `TimingAnimation.js`

```javascript
start(fromValue, onUpdate, onEnd, previousAnimation, animatedValue) {
  const start = () => {
    this._startTime = Date.now();

    // 尝试启动原生动画
    const useNativeDriver = this.__startAnimationIfNative(animatedValue);
    
    if (!useNativeDriver) {
      // useNativeDriver: false → JS 端执行，基于时间差计算
      if (this._duration === 0) {
        this._onUpdate(this._toValue);
        this.__notifyAnimationEnd({finished: true});
      } else {
        this._animationFrame = requestAnimationFrame(() => this.onUpdate());
      }
    }
    // useNativeDriver: true → 原生侧执行，由 FrameBasedAnimationDriver 处理
  };
}
```

### 8.4 流程对比图

```
┌─────────────────────────────────────────────────────────────┐
│                    Animated.timing() 调用                    │
├─────────────────────────────────────────────────────────────┤
│                                                             │
│  useNativeDriver: true                                      │
│  ┌─────────────────────────────────────────────────────┐   │
│  │ TimingAnimation.__getNativeAnimationConfig()         │   │
│  │     ↓                                                │   │
│  │ 生成 frames 数组 (按 60fps)                          │   │
│  │     ↓                                                │   │
│  │ NativeAnimatedModule.startAnimatingNode(config)      │   │
│  │     ↓                                                │   │
│  │ FrameBasedAnimationDriver.runAnimationStep()  ← 帧动画│   │
│  │     ↓                                                │   │
│  │ iOS/HarmonyOS: 插帧  |  Android: 直接取帧            │   │
│  └─────────────────────────────────────────────────────┘   │
│                                                             │
│  useNativeDriver: false                                     │
│  ┌─────────────────────────────────────────────────────┐   │
│  │ requestAnimationFrame()                              │   │
│  │     ↓                                                │   │
│  │ TimingAnimation.onUpdate()  ← 基于时间差计算         │   │
│  │     ↓                                                │   │
│  │ setNativeProps() 更新视图 (无预生成 frames)          │   │
│  └─────────────────────────────────────────────────────┘   │
│                                                             │
└─────────────────────────────────────────────────────────────┘
```

---

## 9. 帧率相关的其他组件

### 9.1 Decay 动画

**文件**: `DecayAnimationDriver.cpp`

```cpp
// Since we don't know the actual framerate, we use 16ms as the frame time.
m_startTimeMillis = frameTimeMillis - 16;
```

### 9.2 FPS 调试工具

**文件**: `FpsDebugFrameCallback.kt`

```kotlin
private companion object {
    private const val DEFAULT_FPS = 60.0
}

public val fps: Double
    get() = if (lastFrameTime == firstFrameTime) {
        0.0
    } else numFrames.toDouble() * 1e9 / (lastFrameTime - firstFrameTime)
```

---

## 10. 优化建议

### 10.1 使用 Native Driver

```javascript
// ✅ 推荐：使用原生驱动
Animated.timing(animatedValue, {
  toValue: 100,
  duration: 1000,
  useNativeDriver: true,  // 关键配置
}).start();
```

### 10.2 避免频繁重新创建动画

```javascript
// ❌ 不推荐：每次渲染创建新动画
const animation = Animated.timing(value, { toValue: 100 });

// ✅ 推荐：使用 useRef 缓存动画
const animation = useRef(
  Animated.timing(value, { toValue: 100, useNativeDriver: true })
).current;
```

### 10.3 复杂动画使用 Reanimated

对于需要更高帧率或更复杂交互的动画，考虑使用 `react-native-reanimated`:

```javascript
import Animated, { 
  useSharedValue, 
  useAnimatedStyle, 
  withTiming 
} from 'react-native-reanimated';

const offset = useSharedValue(0);
const animatedStyles = useAnimatedStyle(() => ({
  transform: [{ translateX: withTiming(offset.value) }],
}));
```

---

## 11. 结论

| 结论项 | 描述 |
|--------|------|
| **JS 端帧率** | 固定 60fps，硬编码在 `TimingAnimation.js` |
| **原生侧帧率** | 所有平台（Android/iOS/HarmonyOS）统一 60fps |
| **是否可配置** | ❌ 不可配置，需修改源码 |
| **高刷设备** | Native Driver 可通过插值利用高刷新率 |
| **优化方向** | 优先使用 `useNativeDriver: true` |

---

## 参考文件

| 平台 | 文件路径 |
|------|----------|
| **JS** | `Libraries/Animated/animations/TimingAnimation.js` |
| **Android** | `ReactAndroid/.../animated/FrameBasedAnimationDriver.kt` |
| **iOS** | `Libraries/NativeAnimation/Drivers/RCTAnimationDriver.h` |
| **HarmonyOS** | `RNOHCorePackage/TurboModules/Animated/Drivers/FrameBasedAnimationDriver.cpp` |

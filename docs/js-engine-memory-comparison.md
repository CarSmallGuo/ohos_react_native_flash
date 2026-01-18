# Hermes vs QuickJS vs V8 内存管理策略对比

## 1. 核心架构对比

| 特性 | Hermes | QuickJS | V8 |
|------|--------|---------|-----|
| **GC 算法** | 分代 GC (HadesGC) | 引用计数 + 循环检测 | 分代 GC (Orinoco) |
| **编译方式** | AOT 字节码 | 解释执行 | JIT 编译 |
| **目标场景** | 移动端 React Native | 嵌入式/小型应用 | 高性能服务端/浏览器 |
| **内存占用** | 低 (~15-25MB) | 极低 (~1-5MB) | 较高 (~20-35MB) |
| **启动速度** | 快 (预编译) | 中等 | 慢 (JIT 预热) |

---

## 2. GC 策略详细对比

### 2.1 Hermes - HadesGC

```
┌─────────────────────────────────────────────────────────────┐
│                      HadesGC (分代式)                        │
├─────────────────────────────────────────────────────────────┤
│  Young Generation          │     Old Generation             │
│  ┌─────────────────────┐   │   ┌─────────────────────────┐  │
│  │ Bump-pointer 分配   │   │   │ Freelist 分配           │  │
│  │ 完全疏散式 GC       │───┼──►│ 并发标记-清扫           │  │
│  │ Stop-the-world      │   │   │ 增量式/后台线程         │  │
│  └─────────────────────┘   │   └─────────────────────────┘  │
└─────────────────────────────────────────────────────────────┘
```

**特点**：
- Young Gen: Bump 分配极快，完全复制式 GC
- Old Gen: 后台线程并发标记，减少主线程暂停
- Write Barrier 追踪跨代引用

### 2.2 QuickJS - 引用计数 + 循环检测

```
┌─────────────────────────────────────────────────────────────┐
│                QuickJS (引用计数)                            │
├─────────────────────────────────────────────────────────────┤
│                                                             │
│  对象分配 ──► refcount = 1                                  │
│       │                                                     │
│       ▼                                                     │
│  JS_DupValue() ──► refcount++                               │
│  JS_FreeValue() ──► refcount--                              │
│       │                                                     │
│       ▼                                                     │
│  refcount == 0? ──► 立即释放                                │
│       │                                                     │
│       ▼ (周期性)                                            │
│  循环检测 ──► Mark-Sweep 处理循环引用                        │
│                                                             │
└─────────────────────────────────────────────────────────────┘
```

**特点**：
- 对象释放**立即且确定性**
- 无需显式 GC roots 管理
- 循环引用需额外 Mark-Sweep 处理

### 2.3 V8 - Orinoco GC

```
┌─────────────────────────────────────────────────────────────┐
│                    V8 Orinoco GC                            │
├─────────────────────────────────────────────────────────────┤
│  New Space (Semi-space)     │    Old Space                  │
│  ┌────────┐  ┌────────┐    │   ┌──────────────────────────┐│
│  │From    │  │To      │    │   │ Mark-Sweep-Compact       ││
│  │Space   │──│Space   │────┼──►│ 三色标记 (白-灰-黑)       ││
│  │        │  │        │    │   │ 增量标记 + 并发清扫       ││
│  └────────┘  └────────┘    │   │ 可选压缩                  ││
│     Scavenger (Cheney)      │   └──────────────────────────┘│
│                             │                               │
│  ┌──────────────────────────┴──────────────────────────────┐│
│  │ Large Object Space | Code Space | Map Space             ││
│  └─────────────────────────────────────────────────────────┘│
└─────────────────────────────────────────────────────────────┘
```

**特点**：
- Semi-space 复制式收集器 (Young)
- 增量、并发、并行 GC 技术
- 复杂的空间划分和优化策略

---

## 3. 性能指标对比

| 指标 | Hermes | QuickJS | V8 |
|------|--------|---------|-----|
| **启动内存** | 15-25 MB | 1-5 MB | 20-35 MB |
| **GC 暂停时间** | 中等 (10-50ms) | 极短 (确定性) | 可控 (增量) |
| **峰值内存** | 低 | 极低 | 高 |
| **执行速度** | 中等 | 较慢 | 极快 |
| **GC 频率** | 中等 | 实时释放 | 低 |
| **大堆处理** | 好 | 一般 | 优秀 |

---

## 4. Hermes 的优势

| 优势 | 说明 |
|------|------|
| **移动端优化** | 专为 React Native 设计，针对移动设备内存限制 |
| **快速启动** | AOT 字节码，无 JIT 预热开销 |
| **压缩指针** | 可节省 40-50% 堆内存 |
| **SmallHermesValue** | 4 bytes vs 8 bytes，进一步压缩 |
| **并发 OG GC** | 后台线程标记清扫，减少主线程暂停 |
| **内存占用可控** | 相比 V8 更低的基线内存 |

---

## 5. Hermes 的劣势

| 劣势 | 说明 |
|------|------|
| **无 JIT** | 执行速度不如 V8，计算密集型任务较慢 |
| **YG GC Stop-the-world** | Young Gen GC 会暂停主线程 |
| **循环引用处理** | 依赖 GC，不如引用计数确定性 |
| **大对象分配** | 可能触发 Full GC |
| **调试工具** | 不如 V8 DevTools 成熟 |
| **社区生态** | 相比 V8 更小 |

---

## 6. 下一步优化措施

### 6.1 短期优化（配置调整）

```cpp
// 1. 根据应用场景调整堆大小
auto gcConfig = GCConfig::Builder()
    .withInitHeapSize(16 << 20)          // 16MB (降低初始占用)
    .withMaxHeapSize(256 << 20)          // 256MB (根据设备调整)
    .withOccupancyTarget(0.65)           // 65% 触发 GC
    .withShouldReleaseUnused(kReleaseUnusedYoungAlways)
    .build();

// 2. TTI 前直接分配到 OG，减少 YG GC
gcConfig.withAllocInYoung(false).withRevertToYGAtTTI(true);
```

### 6.2 中期优化（代码层面）

| 优化项 | 方法 | 预期效果 |
|--------|------|----------|
| **减少临时对象** | 对象池、避免频繁创建 | 降低 YG GC 频率 |
| **使用 TypedArray** | 替代普通数组存储数值 | 减少装箱开销 |
| **及时解引用** | 大对象用完置 null | 加速回收 |
| **避免闭包捕获** | 减少不必要的闭包 | 降低内存占用 |
| **分批处理大数据** | 避免一次性加载 | 降低峰值内存 |

### 6.3 长期优化（引擎层面）

| 优化方向 | 具体措施 | 难度 |
|----------|----------|------|
| **增量 YG GC** | 将 YG GC 分多步执行 | ⭐⭐⭐⭐ |
| **并行 YG GC** | 多线程并行复制 | ⭐⭐⭐⭐ |
| **Lazy Sweeping** | 延迟清扫，按需释放 | ⭐⭐⭐ |
| **Compressed OOP** | 进一步压缩对象指针 | ⭐⭐⭐ |
| **分段式 OG** | 类似 V8 的多空间设计 | ⭐⭐⭐⭐⭐ |
| **内存预取优化** | 利用 CPU 预取指令 | ⭐⭐⭐ |

### 6.4 借鉴其他引擎

| 来源 | 可借鉴技术 | 适用性 |
|------|-----------|--------|
| **V8** | 增量标记、并发清扫 | ✅ 已部分采用 |
| **V8** | Idle-time GC | ✅ 适合移动端 |
| **QuickJS** | 引用计数快速释放 | ⚠️ 需权衡复杂度 |
| **V8** | 写屏障优化 | ✅ 可改进 |
| **JSC** | 并行 Scavenger | ✅ 适合多核设备 |

---

## 7. 总结

```
┌─────────────────────────────────────────────────────────────┐
│                   JS 引擎选择建议                            │
├─────────────────────────────────────────────────────────────┤
│                                                             │
│  移动端 React Native ──────────────────► Hermes ✅          │
│  (内存受限、快速启动)                                        │
│                                                             │
│  嵌入式/IoT ────────────────────────────► QuickJS ✅        │
│  (极低内存、确定性 GC)                                       │
│                                                             │
│  服务端/高性能计算 ─────────────────────► V8 ✅             │
│  (执行速度优先)                                              │
│                                                             │
│  Hermes 下一步优化重点：                                     │
│  ┌─────────────────────────────────────────────────────────┐│
│  │ 1. 增量式 YG GC（减少暂停时间）                          ││
│  │ 2. Idle-time GC（利用空闲时间）                          ││
│  │ 3. 更激进的压缩指针（进一步降低内存）                     ││
│  │ 4. 对象池复用（减少分配压力）                            ││
│  └─────────────────────────────────────────────────────────┘│
│                                                             │
└─────────────────────────────────────────────────────────────┘
```

---

## 8. allocInOldGenBeforeTTI 深度分析

### 8.1 各平台默认值

| 平台 | 默认值 | 代码位置 |
|------|--------|----------|
| **iOS** | `false` | `RCTRootViewFactory.mm:267` |
| **Android** | `false` | `HermesInstance.kt:21` |
| **Harmony** | `false` | `JSEngineProvider.h:39` |

**结论**：React Native 官方在所有平台**默认关闭**此特性。

### 8.2 工作原理

```
启动阶段                              TTI 之后
┌─────────────────┐                 ┌─────────────────┐
│ AllocInYoung=false │              │ AllocInYoung=true │
│ 直接分配到 Old Gen  │  ──TTI触发──▶ │ 正常分配到 Young Gen│
│ 避免 YG GC 开销    │               │ 短命对象快速回收   │
└─────────────────┘                 └─────────────────┘
```

**核心逻辑**：
- 启动阶段创建的对象大多是长生命周期的（UI 组件、全局状态等）
- 如果分配到 Young Gen，很快会触发 YG GC 导致卡顿
- Pre-tenuring 直接分配到 Old Gen，避免不必要的 YG GC

### 8.3 是否是通用做法？

**不是通用做法**。原因：

1. **官方默认关闭**：React Native iOS/Android/Harmony 都默认 `false`
2. **需要手动调用 ttiReached()**：忘记调用会导致内存问题
3. **并非所有应用都适用**：只有启动阶段创建大量长生命周期对象的应用才适合

### 8.4 潜在副作用

| 副作用 | 描述 | 严重程度 |
|--------|------|----------|
| **Nepotism 问题** | 被晋升到 OG 后死亡的对象会导致它引用的年轻对象也被晋升，产生连锁反应 | 中等 |
| **内存开销** | 短命对象如果在 TTI 前分配会直接进入 OG，无法被快速回收 | 中等 |
| **必须调用 ttiReached()** | 如果忘记调用，所有对象将永远分配到 OG，导致严重内存问题 | **高** |
| **中等生命周期对象** | 存活一段时间后死亡的对象会在 OG 中积累 | 低 |

### 8.5 性能收益

根据官方和社区测试：

| 指标 | 改善幅度 |
|------|----------|
| TTI (Time To Interactive) | 减少 20-40% |
| 启动内存峰值 | 减少 30-40% |
| GC 暂停次数 | 显著减少 |
| 启动流畅度 | 明显改善 |

### 8.6 使用方法

```cpp
// C++ 配置
auto gcConfig = hermes::vm::GCConfig::Builder()
    .withAllocInYoung(false)      // 启动阶段直接分配到 OG
    .withRevertToYGAtTTI(true);   // TTI 后恢复到 YG

// JavaScript 端调用（必须！）
HermesInternal.ttiReached();  // 在首屏渲染完成后调用
```

### 8.7 适用场景

| 场景 | 推荐 | 原因 |
|------|------|------|
| 大型应用、复杂初始化 | ✅ 适用 | 启动创建大量长生命周期对象 |
| 小型应用、简单页面 | ❌ 不需要 | 使用默认值即可 |
| 启动性能敏感场景 | ✅ 适用 | 可显著改善 TTI |
| 内存受限设备 | ⚠️ 谨慎 | 必须确保调用 ttiReached() |
| 无法准确判断 TTI 时机 | ❌ 不推荐 | 可能导致内存问题 |

### 8.8 React Native Harmony 建议

当前 Harmony 平台**未启用**此特性。如需启用：

1. **修改 JSEngineProvider.h**：将 `false` 改为 `true`
2. **添加 ttiReached() 调用**：在 ArkTS 层首屏渲染完成后通过 NAPI 调用
3. **进行性能测试**：对比启用前后的 TTI 和内存指标

---

## 9. HadesGC 分代技术详解

### 9.1 什么是分代 GC？

**分代 GC (Generational GC)** 基于核心假设——**分代假说 (Generational Hypothesis)**：

> "Young objects are more likely to die than old objects."
> （年轻对象比老对象更容易死亡）

根据这个假设，将堆内存分成不同的"代"，对不同代采用不同的回收策略。

### 9.2 HadesGC 分代架构

```
┌─────────────────────────────────────────────────────────────────────┐
│                        HadesGC 分代架构                               │
├─────────────────────────────────────────────────────────────────────┤
│                                                                     │
│  ┌────────────────────┐       晋升        ┌────────────────────────┐│
│  │   Young Generation │  ──────────────►  │    Old Generation      ││
│  │   (单个 4MB Segment)│                   │   (多个 4MB Segments)  ││
│  │                    │                   │                        ││
│  │  • Bump-pointer 分配│                   │  • Freelist 分配       ││
│  │  • 完全疏散式 GC   │                   │  • 并发标记-清扫       ││
│  │  • Stop-the-world  │                   │  • 后台 GC 线程        ││
│  │  • 频繁回收        │                   │  • 不频繁回收          ││
│  └────────────────────┘                   └────────────────────────┘│
│                                                                     │
│              │                                      │               │
│              ▼                                      ▼               │
│    ┌─────────────────────┐              ┌─────────────────────┐     │
│    │ Write Barrier       │              │ Card Table          │     │
│    │ (追踪 OG→YG 引用)   │              │ (每 512 bytes 一张卡)│     │
│    └─────────────────────┘              └─────────────────────┘     │
│                                                                     │
└─────────────────────────────────────────────────────────────────────┘
```

### 9.3 两代特性对比

| 特性 | Young Generation | Old Generation |
|------|------------------|----------------|
| **大小** | 单个 4MB Segment | 多个 4MB Segments |
| **分配算法** | Bump-pointer（极快） | Freelist（支持碎片） |
| **GC 算法** | 完全疏散式（复制） | Mark-Sweep（标记清扫） |
| **线程模型** | 主线程 (Stop-the-world) | 后台线程（并发） |
| **回收频率** | 高频 | 低频 |
| **暂停时间** | 短（几毫秒） | 极短（大部分工作并发） |
| **目标** | 快速回收短命对象 | 高效管理长命对象 |

### 9.4 工作流程

```
对象分配流程:
┌──────────┐     失败      ┌──────────┐     失败      ┌──────────┐
│ YG Bump  │ ──────────► │ YG GC    │ ──────────► │ 直接分配 │
│ 分配     │             │ 疏散     │              │ 到 OG    │
└──────────┘             └──────────┘              └──────────┘
     │                        │                         │
     ▼                        ▼                         ▼
  分配成功              存活对象晋升到 OG          OG 满触发 OG GC
```

**YG Collection 流程**：
1. 标记 YG 中所有可达对象
2. 通过 Card Table 找到 OG→YG 的引用
3. 将存活对象复制到 OG
4. 清空整个 YG

**OG Collection 流程**（并发）：
1. **Mark Phase**：后台线程标记，使用 SATB Write Barrier
2. **Complete Marking**：暂停 Mutator，处理 WeakRef/WeakMap
3. **Sweep Phase**：后台线程清扫，重建 Freelist
4. **Compact Phase**（可选）：压缩单个 Segment

### 9.5 关键技术

#### Write Barrier（写屏障）
```cpp
// 当 OG 对象引用 YG 对象时，记录到 Card Table
if (isOldGenPointer(source) && isYoungGenPointer(target)) {
    dirtyCard(source);
}
```

#### SATB (Snapshot-at-the-Beginning)
```cpp
// 并发标记时，记录指针修改前的旧值
void writeBarrier(Object* src, Object* oldVal, Object* newVal) {
    if (isConcurrentMarkingActive()) {
        markObject(oldVal);  // 保证旧值被标记
    }
}
```

**SATB 优点**：
- 不需要重新访问已标记对象
- 标记工作量有限，可预测
- 无需在结束时暂停 Mutator 追赶

#### 并发 vs 增量模式

| 模式 | 适用平台 | 原理 |
|------|----------|------|
| **Concurrent** | 64-bit CPU | 后台线程并发标记 |
| **Incremental** | 32-bit CPU | 每次 YG GC 时增量处理 OG |

### 9.6 应用场景

| 场景 | 适用性 | 原因 |
|------|--------|------|
| **移动端 React Native** | ✅ 非常适合 | 低暂停、低内存 |
| **交互式 UI 应用** | ✅ 非常适合 | 避免 GC 卡顿 |
| **实时响应系统** | ✅ 适合 | 可预测的暂停时间 |
| **大量临时对象** | ✅ 适合 | YG 快速回收 |
| **长时间运行服务** | ⚠️ 一般 | V8 JIT 可能更好 |
| **计算密集型** | ⚠️ 一般 | Hermes 无 JIT |
| **嵌入式/极低内存** | ❌ 不太适合 | QuickJS 更轻量 |

### 9.7 性能指标

| 指标 | GenGC (旧) | HadesGC | 改善 |
|------|------------|---------|------|
| **YG GC 暂停** | 10-50ms | 1-5ms | ~10x |
| **OG GC 暂停** | 100-500ms | <10ms | ~50x |
| **内存占用** | 中等 | 略高（并发需要） | 持平 |
| **吞吐量** | 较高 | 略低（Write Barrier） | -5~10% |

### 9.8 与其他引擎对比

| 特性 | Hermes HadesGC | V8 Orinoco | QuickJS |
|------|----------------|------------|---------|
| **分代** | 2 代 | 2+ 代 | 无（引用计数） |
| **并发** | ✅ OG 并发 | ✅ 多阶段并发 | ❌ |
| **压缩** | 增量单 Segment | 并行压缩 | 无需 |
| **暂停** | <10ms | <10ms | 确定性 |
| **复杂度** | 中等 | 高 | 低 |

### 9.9 分代 GC 核心价值

1. **低暂停时间**：后台并发处理 OG，YG 暂停极短
2. **适应移动端**：专为 React Native 内存受限场景优化
3. **可预测性**：SATB 保证标记工作量有限
4. **灵活性**：支持 Pre-tenuring、增量模式等配置

---

## 10. React Native 各平台 GC 实际配置

### 10.1 配置代码位置

| 平台 | 架构 | 配置文件 |
|------|------|----------|
| **Harmony** | Bridgeless | `JSEngineProvider.h` |
| **Android** | Bridgeless | `HermesInstance.cpp` (ReactCommon) |
| **Android** | Bridge | `OnLoad.cpp` (ReactAndroid) |
| **iOS** | Bridgeless | `HermesInstance.cpp` (ReactCommon) |

### 10.2 Bridgeless 架构配置 (通用)

**文件**: `ReactCommon/react/runtime/hermes/HermesInstance.cpp`

```cpp
auto gcConfig = ::hermes::vm::GCConfig::Builder()
    .withMaxHeapSize(3072 << 20)  // 3GB
    .withName("RNBridgeless");

if (allocInOldGenBeforeTTI) {
  gcConfig.withAllocInYoung(false).withRevertToYGAtTTI(true);
}
```

**特点**：
- MaxHeapSize 明确设置为 3GB
- 其他参数使用默认值
- Pre-tenuring 默认关闭

### 10.3 Android Bridge 模式配置

**文件**: `ReactAndroid/src/main/jni/react/hermes/OnLoad.cpp`

```cpp
static ::hermes::vm::RuntimeConfig makeRuntimeConfig(jlong heapSizeMB) {
  namespace vm = ::hermes::vm;
  auto gcConfigBuilder = vm::GCConfig::Builder().withName("RN");
  if (heapSizeMB > 0) {
    gcConfigBuilder.withMaxHeapSize(heapSizeMB << 20);
  }
  return vm::RuntimeConfig::Builder()
      .withGCConfig(gcConfigBuilder.build())
      .withEnableSampleProfiling(true)
      .build();
}
```

**特点**：
- GC Name 为 "RN"（区别于 Bridgeless 的 "RNBridgeless"）
- MaxHeapSize 可选配置，不配置则使用默认值 3GB
- 启用 Sample Profiling

### 10.4 Harmony 平台配置

**文件**: `RNOH/JSEngineProvider.h`

```cpp
std::unique_ptr<facebook::react::JSRuntime> createJSRuntime(
    std::shared_ptr<facebook::react::MessageQueueThread>
        msgQueueThread) noexcept override {
  return m_instance->createJSRuntime(
      m_reactNativeConfig, nullptr, msgQueueThread, false);
      // allocInOldGenBeforeTTI = false
};
```

**特点**：
- 使用 Bridgeless 架构
- allocInOldGenBeforeTTI 硬编码为 false
- 继承 HermesInstance.cpp 的配置

### 10.5 GCConfig 默认值

**文件**: `hermes/include/hermes/Public/GCConfig.h`

| 参数 | 默认值 | 说明 |
|------|--------|------|
| **InitHeapSize** | 32 MB | 初始堆大小 |
| **MaxHeapSize** | 3 GB | 最大堆大小 |
| **OccupancyTarget** | 0.5 (50%) | 触发 GC 的占用率 |
| **ShouldReleaseUnused** | kReleaseUnusedOld | 仅释放 OG 未使用内存 |
| **AllocInYoung** | true | 新对象分配到 YG |
| **RevertToYGAtTTI** | false | TTI 后不恢复 YG 分配 |

### 10.6 平台配置汇总表

| 配置项 | Harmony | Android (Bridge) | Android (Bridgeless) | iOS |
|--------|---------|------------------|---------------------|-----|
| **MaxHeapSize** | 3 GB | 可配置 / 默认 3GB | 3 GB | 3 GB |
| **InitHeapSize** | 32 MB (默认) | 32 MB (默认) | 32 MB (默认) | 32 MB (默认) |
| **GC Name** | "RNBridgeless" | "RN" | "RNBridgeless" | "RNBridgeless" |
| **allocInOldGenBeforeTTI** | ❌ false | ❌ false | ❌ false | ❌ false |
| **OccupancyTarget** | 50% (默认) | 50% (默认) | 50% (默认) | 50% (默认) |
| **kConcurrentGC** | ✅ (64-bit) | ✅ (64-bit) | ✅ (64-bit) | ✅ (64-bit) |

### 10.7 关键发现

1. **所有平台配置基本一致**：React Native 官方在三个平台上使用几乎相同的 GC 配置

2. **Pre-tenuring 全部禁用**：`allocInOldGenBeforeTTI` 在所有平台都是 `false`

3. **并发模式自动启用**：64-bit 设备自动使用 Concurrent GC，32-bit 使用 Incremental

4. **最大堆统一为 3GB**：Bridgeless 架构明确设置，Bridge 架构使用默认值（也是 3GB）

5. **Harmony 使用 Bridgeless 架构**：继承了 `HermesInstance.cpp` 的配置

### 10.8 Harmony 优化建议

如需针对 Harmony 平台优化 GC 配置，可修改 `JSEngineProvider.h`：

```cpp
// 方案1: 启用 Pre-tenuring（需配合 ttiReached 调用）
return m_instance->createJSRuntime(
    m_reactNativeConfig, nullptr, msgQueueThread, true);

// 方案2: 自定义 GCConfig（需修改 HermesInstance 接口）
auto gcConfig = ::hermes::vm::GCConfig::Builder()
    .withInitHeapSize(16 << 20)       // 16MB 初始堆
    .withMaxHeapSize(512 << 20)       // 512MB 最大堆（根据设备调整）
    .withOccupancyTarget(0.65)        // 65% 触发 GC
    .withName("RNHarmony")
    .build();
```

**注意事项**：
- 启用 `allocInOldGenBeforeTTI` 后必须调用 `HermesInternal.ttiReached()`
- 根据目标设备内存调整 MaxHeapSize
- 建议进行 A/B 测试对比优化效果

---

## 参考资料

- [Memory Management in V8, garbage collection and improvements](https://dev.to/jennieji/memory-management-in-v8-garbage-collection-and-improvements-18e6)
- [Visualizing memory management in V8 Engine](https://deepu.tech/memory-management-in-v8/)
- [Anatomy of QuickJS garbage collection algorithm](https://medium.com/@landerlyoung/anatomy-of-quickjs-garbage-collection-algorithm-fc02f6813ba1)
- [QuickJS Javascript Engine](https://bellard.org/quickjs/)
- [React Native Memory profiling (JSC vs V8 vs Hermes)](https://medium.com/walmartglobaltech/react-native-memory-profiling-jsc-vs-v8-vs-hermes-1626949a653b)
- [A Deeper Dive on How Hermes Works in React Native](https://willkencel.medium.com/a-deeper-dive-on-how-hermes-works-in-react-native-4c1cddfeb395)
- [Toward Hermes being the Default - React Native](https://reactnative.dev/blog/2021/10/26/toward-hermes-being-the-default)
- [Hermes GenGC Documentation](https://github.com/facebook/hermes/blob/main/doc/GenGC.md)
- [Hermes Performance on iOS - Callstack](https://www.callstack.com/blog/hermes-performance-on-ios)
- [Facebook Engineering Blog - Hermes](https://engineering.fb.com/2019/07/12/android/hermes/)

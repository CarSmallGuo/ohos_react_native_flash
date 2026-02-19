# React Native 虚拟机 GC 触发机制分析

## 一、Android 平台

### 1. 触发 GC 的主要情况

**系统内存压力回调**：
- 当 Android 系统检测到内存紧张时，会通过 `ComponentCallbacks2.onTrimMemory()` 回调应用
- React Native 会根据压力等级决定是否触发 GC

**内存压力等级及 GC 触发策略**：

| 等级 | 数值 | 说明 | 是否触发 GC |
|------|------|------|-------------|
| `TRIM_MEMORY_BACKGROUND` | 40 | 应用进入后台 | ✅ 是 |
| `TRIM_MEMORY_COMPLETE` | 80 | 系统内存极度紧张 | ✅ 是 |
| `TRIM_MEMORY_MODERATE` | 60 | 中等内存压力 | ✅ 是 |
| `TRIM_MEMORY_RUNNING_CRITICAL` | 15 | 前台运行但内存极度紧张 | ✅ 是 |
| `TRIM_MEMORY_RUNNING_LOW` | 10 | 前台运行，内存较低 | ❌ 否 |
| `TRIM_MEMORY_RUNNING_MODERATE` | 5 | 前台运行，内存中等 | ❌ 否 |
| `TRIM_MEMORY_UI_HIDDEN` | 20 | UI 隐藏 | ❌ 否 |

### 2. 完整调用链

```
Android System → MemoryPressureRouter.onTrimMemory(40)
    ↓
MemoryPressureRouter.dispatchMemoryPressure(40)
    ↓
ReactInstance.handleMemoryPressure(40) [Java]
    ↓
ReactInstance.handleMemoryPressureJs(40) [native]
    ↓
JReactInstance::handleMemoryPressureJs(40) [JNI]
    ↓
ReactInstance::handleMemoryPressureJs(40) [C++]
    ↓
runtimeScheduler_->scheduleWork([...]) 
    ↓
runtime.instrumentation().collectGarbage("TRIM_MEMORY_BACKGROUND")
```

### 3. 应用切换到后台的情况

✅ **会触发 GC**：当应用切换到后台时，Android 系统会调用 `onTrimMemory(TRIM_MEMORY_BACKGROUND = 40)`，这属于严重级别，会触发 JavaScript 引擎的**完整分代 GC**。

### 4. 后台 GC 的具体类型

**触发的 GC 类型**：
- **Hermes**: 完整的分代 GC（包含 Young Generation 和 Old Generation）
- **V8**: Minor GC 优先，必要时升级为 Major GC  
- **JavaScriptCore**: Eden collection，可能触发 Full collection

**GC 执行内容**：
1. **Young Generation GC**: 清理新生代中的短命对象
2. **Old Generation GC**: 清理老年代中的长命对象
3. **Full GC**: 在内存压力严重时执行完整的垃圾回收

**设计目的**：
- 🔸 **及时释放内存** - 为前台应用腾出更多系统资源
- 🔸 **预防 OOM** - 降低应用被系统终止的风险  
- 🔸 **优化性能** - 减少下次启动时的 GC 压力

## 二、iOS 平台

### 1. 触发 GC 的主要情况

**内存警告通知**：
- iOS 通过 `UIApplicationDidReceiveMemoryWarningNotification` 通知应用内存紧张
- React Native 监听此通知并触发 GC

**相关代码位置**：
- 文件：`React/CxxBridge/RCTCxxBridge.mm:314-316`
- 监听内存警告通知并处理

### 2. 应用切换到后台的情况

在 iOS 中，应用切换到后台通常**不会直接触发 GC**，除非系统发送内存警告。iOS 的内存管理机制与 Android 不同，它更依赖于系统的 Jetsam 机制来终止内存消耗过大的应用。

## 三、界面遮挡情况

### Android 平台
❌ **一般不会触发 GC**：单纯的界面遮挡（如弹窗、其他 Activity 覆盖）通常不会触发系统内存压力回调，因此不会主动触发 GC。

### iOS 平台
❌ **一般不会触发 GC**：界面遮挡同样不会直接触发内存警告，除非遮挡导致内存使用急剧增加。

## 四、JSI 接口和引擎实现

### JSI 统一接口
```cpp
runtime.instrumentation().collectGarbage("BACKGROUND");
```

### 各引擎实现
- **Hermes**：执行完整的分代 GC（Young/Old Generation）
- **V8**：触发 Minor GC，必要时触发 Major GC
- **JavaScriptCore**：执行 Eden collection，可能触发 Full collection

## 五、HarmonyOS 平台现状

❌ **当前没有触发 GC**：根据代码分析，HarmonyOS 版本在应用切换到后台时仅暂停定时器，没有调用 `runtime.instrumentation().collectGarbage()` 来触发垃圾回收。

**建议改进**：
```cpp
// 建议在 HarmonyOS 后台处理中添加 GC 调用
void onAppBackground() {
    // 暂停定时器（现有逻辑）
    scheduler_->pauseTimers();
    
    // 新增：触发内存回收
    runtimeScheduler_->scheduleWork([=](jsi::Runtime& runtime) {
        runtime.instrumentation().collectGarbage("APP_BACKGROUND");
    });
}
```

## 六、总结

| 平台 | 应用切后台 | 界面遮挡 | 内存紧张 | 建议 |
|------|------------|----------|----------|------|
| **Android** | ✅ 触发完整分代 GC | ❌ 不会 | ✅ 触发相应级别 GC | 已完善 |
| **iOS** | ⚠️ 仅内存警告时触发 | ❌ 不会 | ✅ 触发相应级别 GC | 正常 |
| **HarmonyOS** | ❌ 不会触发 | ❌ 不会 | ❌ 不会 | 需要改进 |

**建议改进 HarmonyOS 平台**：在应用切换到后台时主动调用 GC，以及时释放内存，避免应用因内存不足被系统终止。
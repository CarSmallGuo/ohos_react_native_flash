# React Native 后台内存管理机制分析

## 概述

本文档分析了 React Native 在应用切换到后台时的内存管理机制，对比了 Android 平台的实现与 HarmonyOS 平台的现状。

---

## Android 平台实现

### 完整调用链

```
1. Android Framework
   └─ ComponentCallbacks2.onTrimMemory(int level)

2. MemoryPressureRouter (Java)
   └─ MemoryPressureRouter.java:42
      public void onTrimMemory(int level) {
        dispatchMemoryPressure(level);
      }

3. ReactInstance (Java)
   └─ ReactInstance.java:514
      public void handleMemoryPressure(int level) {
        handleMemoryPressureJs(level);  // native 方法
      }

4. JNI 层
   └─ JReactInstance.cpp:209
      void JReactInstance::handleMemoryPressureJs(jint level) {
        instance_->handleMemoryPressureJs(level);
      }

5. ReactCommon (C++)
   └─ ReactInstance.cpp:613
      void ReactInstance::handleMemoryPressureJs(int pressureLevel) {
        // 根据压力等级决定是否触发 GC
        runtimeScheduler_->scheduleWork([=](jsi::Runtime& runtime) {
          runtime.instrumentation().collectGarbage(levelName);  // 🔥 触发 GC
        });
      }
```

### 核心代码位置

**文件**: `packages/react-native/packages/react-native/ReactCommon/react/runtime/ReactInstance.cpp`

**行号**: 670-673

```cpp
runtimeScheduler_->scheduleWork([=](jsi::Runtime& runtime) {
  SystraceSection s("ReactInstance::handleMemoryPressure");
  runtime.instrumentation().collectGarbage(levelName);  // 调用 JS 引擎的 GC
});
```

### 内存压力等级

Android 系统定义了多个内存压力等级（来自 `ComponentCallbacks2`）：

| 等级常量 | 数值 | 说明 | 是否触发 GC |
|---------|------|------|------------|
| `TRIM_MEMORY_BACKGROUND` | 40 | 应用进入后台 | ✅ 是 |
| `TRIM_MEMORY_COMPLETE` | 80 | 系统内存极度紧张，应用可能被杀 | ✅ 是 |
| `TRIM_MEMORY_MODERATE` | 60 | 中等内存压力 | ✅ 是 |
| `TRIM_MEMORY_RUNNING_CRITICAL` | 15 | 前台运行但系统内存极度紧张 | ✅ 是 |
| `TRIM_MEMORY_RUNNING_LOW` | 10 | 前台运行，内存较低 | ❌ 否 |
| `TRIM_MEMORY_RUNNING_MODERATE` | 5 | 前台运行，内存中等 | ❌ 否 |
| `TRIM_MEMORY_UI_HIDDEN` | 20 | UI 隐藏 | ❌ 否 |

### GC 触发策略

**代码位置**: `ReactInstance.cpp:653-681`

```cpp
switch (pressureLevel) {
  case TRIM_MEMORY_RUNNING_LOW:
  case TRIM_MEMORY_RUNNING_MODERATE:
  case TRIM_MEMORY_UI_HIDDEN:
    // 非严重级别：仅记录日志，不触发 GC
    LOG(INFO) << "Memory warning (pressure level: " << levelName
              << ") received by JS VM, ignoring because it's non-severe";
    break;

  case TRIM_MEMORY_BACKGROUND:
  case TRIM_MEMORY_COMPLETE:
  case TRIM_MEMORY_MODERATE:
  case TRIM_MEMORY_RUNNING_CRITICAL:
    // 严重级别：触发 GC
    LOG(INFO) << "Memory warning (pressure level: " << levelName
              << ") received by JS VM, running a GC";
    runtimeScheduler_->scheduleWork([=](jsi::Runtime& runtime) {
      SystraceSection s("ReactInstance::handleMemoryPressure");
      runtime.instrumentation().collectGarbage(levelName);
    });
    break;

  default:
    LOG(WARNING) << "Memory warning (pressure level: " << pressureLevel
                 << ") received by JS VM, unrecognized pressure level";
    break;
}
```

### 关键组件

#### 1. MemoryPressureRouter

**文件**: `ReactAndroid/src/main/java/com/facebook/react/MemoryPressureRouter.java`

**职责**:
- 实现 `ComponentCallbacks2` 接口
- 在应用注册时注册系统回调
- 将系统内存压力事件分发给所有监听器

```java
public class MemoryPressureRouter implements ComponentCallbacks2 {
  private final CopyOnWriteArrayList<MemoryPressureListener> mListeners = new CopyOnWriteArrayList();

  public MemoryPressureRouter(Context context) {
    context.getApplicationContext().registerComponentCallbacks(this);
  }

  @Override
  public void onTrimMemory(int level) {
    dispatchMemoryPressure(level);
  }

  private void dispatchMemoryPressure(int level) {
    for (MemoryPressureListener listener : mListeners) {
      listener.handleMemoryPressure(level);
    }
  }
}
```

#### 2. ReactInstance (Java)

**文件**: `ReactAndroid/src/main/java/com/facebook/react/runtime/ReactInstance.java`

**关键方法**:

```java
private native void handleMemoryPressureJs(int pressureLevel);

public void handleMemoryPressure(int level) {
  try {
    handleMemoryPressureJs(level);
  } catch (NullPointerException e) {
    ReactSoftExceptionLogger.logSoftException(TAG,
      new ReactNoCrashSoftException(
        "Native method handleMemoryPressureJs is called earlier than librninstance.so got ready."));
  }
}
```

#### 3. JSI Runtime 接口

**调用**: `runtime.instrumentation().collectGarbage(levelName)`

**支持的 JS 引擎**:
- **Hermes**: 调用 Hermes 引擎的 GC
- **V8**: 调用 V8 引擎的 GC
- **JavaScriptCore (JSC)**: 调用 JSC 的 GC

这是跨引擎的统一抽象接口，所有 JS 引擎都实现了这个接口。

---

## HarmonyOS 平台现状

### 生命周期调用链

```
1. UIAbility
   └─ RNAbility.onBackground()

2. RNInstancesCoordinator
   └─ RNInstancesCoordinator.onBackground()

3. RNInstance (ArkTS)
   └─ RNInstance.onBackground()
      └─ this.postMessageToCpp('BACKGROUND', {});

4. C++ 层
   └─ HarmonyTimerRegistry::LifecycleObserver::onMessageReceived("BACKGROUND")
      └─ HarmonyTimerRegistry::onBackground()
         └─ pauseTimers();  // 仅暂停定时器
```

### 关键代码位置

#### 1. RNAbility (ArkTS)

**文件**: `packages/tester/harmony/react_native_openharmony/src/main/ets/RNOH/RNAbility.ets:179`

```typescript
onBackground() {
  this.rnInstancesCoordinator?.onBackground();
}
```

#### 2. RNInstance (ArkTS)

**文件**: `packages/tester/harmony/react_native_openharmony/src/main/ets/RNOH/RNInstance.ts:1090`

```typescript
public onBackground() {
  if (this.lifecycleState === LifecycleState.BEFORE_CREATE) {
    return
  }
  this.lifecycleState = LifecycleState.PAUSED;
  this.lifecycleEventEmitter.emit('BACKGROUND');
  this.postMessageToCpp('BACKGROUND', {});  // 发送到 C++ 层
}
```

#### 3. HarmonyTimerRegistry (C++)

**文件**: `packages/tester/harmony/react_native_openharmony/src/main/cpp/RNOH/HarmonyTimerRegistry.cpp:70`

```cpp
void HarmonyTimerRegistry::onBackground() {
  assertJSThread();
  if (isForeground) {
    isForeground = false;
    pauseTimers();  // 仅暂停定时器，没有调用 GC
  }
}
```

### 问题总结

**HarmonyOS 版本目前存在的问题**:

- ❌ **没有调用 GC**: 应用切换到后台时，不会触发 JavaScript 引擎的垃圾回收
- ❌ **没有内存压力管理**: 没有根据系统内存压力动态调整行为
- ❌ **没有清理缓存**: 没有释放不必要的资源和缓存
- ✅ **仅暂停定时器**: 只有 `HarmonyTimerRegistry` 会暂停定时器

---

## 改进建议

### 方案 1: 最小改动方案

在 `RNInstance.onBackground()` 中直接调用 GC：

**修改文件**: `RNInstanceInternal.cpp`

添加处理 BACKGROUND 消息的逻辑：

```cpp
// 在某个消息处理函数中添加
if (message.name == "BACKGROUND") {
  // 调用 GC
  m_reactInstance->getBufferedRuntimeExecutor()(
    [](facebook::jsi::Runtime& rt) {
      rt.instrumentation().collectGarbage("BACKGROUND");
      LOG(INFO) << "GC triggered due to app going to background";
    }
  );
}
```

### 方案 2: 完整内存压力管理

参考 Android 实现，添加完整的内存压力管理机制：

1. **创建 MemoryPressureManager**
   - 监听 HarmonyOS 系统内存事件
   - 定义内存压力等级

2. **添加 handleMemoryPressure 方法**
   - 在 `RNInstanceInternal` 中实现
   - 根据压力等级决定是否触发 GC

3. **集成到生命周期**
   - 在 `onBackground()` 时触发内存压力处理
   - 在低内存回调时触发

### 示例实现

**添加到 RNInstanceInternal.h**:

```cpp
class RNInstanceInternal {
public:
  // 添加内存压力处理方法
  void handleMemoryPressure(int pressureLevel);

protected:
  // 内存压力等级定义（参考 Android）
  enum MemoryPressureLevel {
    PRESSURE_BACKGROUND = 40,
    PRESSURE_MODERATE = 60,
    PRESSURE_CRITICAL = 80
  };
};
```

**实现 handleMemoryPressure**:

```cpp
void RNInstanceInternal::handleMemoryPressure(int pressureLevel) {
  const char* levelName;

  switch (pressureLevel) {
    case PRESSURE_BACKGROUND:
      levelName = "BACKGROUND";
      break;
    case PRESSURE_MODERATE:
      levelName = "MODERATE";
      break;
    case PRESSURE_CRITICAL:
      levelName = "CRITICAL";
      break;
    default:
      levelName = "UNKNOWN";
      break;
  }

  // 触发 GC
  LOG(INFO) << "Memory pressure (" << levelName << "), triggering GC";

  m_reactInstance->getBufferedRuntimeExecutor()(
    [levelName](facebook::jsi::Runtime& rt) {
      rt.instrumentation().collectGarbage(levelName);
    }
  );
}
```

**在 onBackground 时调用**:

```cpp
// 在处理 BACKGROUND 消息时
void RNInstanceInternal::onBackground() {
  // 现有的定时器暂停逻辑
  // ...

  // 添加内存压力处理
  handleMemoryPressure(PRESSURE_BACKGROUND);
}
```

---

## JSI collectGarbage 接口

### 接口定义

```cpp
namespace facebook::jsi {
  class Instrumentation {
  public:
    virtual void collectGarbage(const char* cause) = 0;
  };

  class Runtime {
  public:
    virtual Instrumentation& instrumentation() = 0;
  };
}
```

### 引擎实现

#### Hermes

Hermes 引擎会执行完整的垃圾回收，包括：
- Young generation GC
- Old generation GC（如果需要）
- 压缩堆内存

#### V8

V8 引擎会：
- 触发 Minor GC（Scavenge）
- 根据压力等级可能触发 Major GC（Mark-Sweep-Compact）

#### JavaScriptCore

JSC 会执行：
- Eden collection
- 可能触发 Full collection

### 使用示例

```cpp
// 在 JS 线程中执行
runtimeScheduler_->scheduleWork([](jsi::Runtime& runtime) {
  // 触发 GC，传入原因字符串用于日志/性能分析
  runtime.instrumentation().collectGarbage("BACKGROUND");
});
```

---

## 性能影响

### GC 触发时机的考量

**优点**:
- 💚 **降低内存占用**: 及时释放不再使用的对象
- 💚 **减少 OOM 风险**: 降低应用因内存不足被系统杀死的概率
- 💚 **改善后台性能**: 为其他应用释放内存资源

**缺点**:
- 💛 **GC 耗时**: 可能需要几十到几百毫秒
- 💛 **暂停 JS 执行**: GC 期间 JavaScript 代码会暂停（取决于引擎实现）
- 💛 **CPU 开销**: GC 过程消耗 CPU 资源

### 最佳实践

1. **仅在后台触发**: 不影响前台用户体验
2. **使用异步调度**: 通过 `runtimeScheduler_->scheduleWork` 在合适的时机执行
3. **避免频繁触发**: 根据内存压力等级判断，避免过度 GC
4. **监控和日志**: 记录 GC 触发时机和耗时，用于性能分析

---

## 参考代码路径

### Android React Native

```
packages/react-native/packages/react-native/
├── ReactAndroid/src/main/java/com/facebook/react/
│   ├── MemoryPressureRouter.java              # 内存压力路由
│   ├── bridge/MemoryPressureListener.kt       # 监听器接口
│   └── runtime/
│       ├── ReactInstance.java                  # Java 层入口
│       └── ReactHostImpl.java                  # 创建监听器
├── ReactAndroid/src/main/jni/react/runtime/jni/
│   └── JReactInstance.cpp                      # JNI 桥接
└── ReactCommon/react/runtime/
    └── ReactInstance.cpp:613                   # C++ 核心实现
```

### HarmonyOS React Native

```
packages/tester/harmony/react_native_openharmony/src/main/
├── ets/RNOH/
│   ├── RNAbility.ets:179                       # Ability 生命周期
│   ├── RNInstancesCoordinator.ets:326          # 实例协调器
│   └── RNInstance.ts:1090                      # RN 实例生命周期
└── cpp/RNOH/
    ├── HarmonyTimerRegistry.h:69               # 定时器注册表
    ├── HarmonyTimerRegistry.cpp:70             # onBackground 实现
    └── RNInstanceInternal.cpp                  # 核心实例（待添加 GC）
```

---

## 总结

- **Android**: 拥有完整的内存压力管理机制，在后台和系统内存紧张时会自动触发 GC
- **HarmonyOS**: 目前仅暂停定时器，**没有触发 GC**，需要参考 Android 实现添加相应功能
- **改进方向**: 建议在 `onBackground()` 时调用 `runtime.instrumentation().collectGarbage()` 来释放内存

---

## 更新日志

- **2026-01-14**: 初始版本，分析 Android 和 HarmonyOS 的内存管理机制差异

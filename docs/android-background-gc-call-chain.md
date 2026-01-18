# React Native Android 后台 GC 调用链详解

## 概述

本文档详细列出 React Native Android 从应用切换到后台到触发 JavaScript GC 的完整调用链，**所有函数均可在代码中找到验证**。

---

## 🔄 完整调用链

### 调用链概览

```
Android System Framework (系统回调)
  ↓
1. MemoryPressureRouter.onTrimMemory(int level)
  ↓
2. MemoryPressureRouter.dispatchMemoryPressure(int level)
  ↓
3. MemoryPressureListener.handleMemoryPressure(int level) [匿名实现]
  ↓
4. ReactInstance.handleMemoryPressure(int level)
  ↓
5. ReactInstance.handleMemoryPressureJs(int level) [native]
  ↓
6. JReactInstance::handleMemoryPressureJs(jint level) [JNI]
  ↓
7. ReactInstance::handleMemoryPressureJs(int pressureLevel) [C++]
  ↓
8. runtimeScheduler_->scheduleWork(...)
  ↓
9. runtime.instrumentation().collectGarbage(levelName) [JSI]
```

---

## 📝 详细调用链（含代码位置）

### 🔴 层级 1: Android 系统回调

#### **Android Framework → MemoryPressureRouter**

**系统行为**: 应用进入后台时，Android 系统调用已注册的 `ComponentCallbacks2.onTrimMemory(40)`

---

### 🟠 层级 2: Java 层 - 内存压力路由

#### **函数 1: `MemoryPressureRouter.onTrimMemory(int level)`**

**文件**: `ReactAndroid/src/main/java/com/facebook/react/MemoryPressureRouter.java`

**行号**: 42-44

**代码**:
```java
@Override
public void onTrimMemory(int level) {
  dispatchMemoryPressure(level);
}
```

**作用**: 接收 Android 系统的内存压力回调

**参数**: `level = 40` (TRIM_MEMORY_BACKGROUND)

---

#### **函数 2: `MemoryPressureRouter.dispatchMemoryPressure(int level)`**

**文件**: `ReactAndroid/src/main/java/com/facebook/react/MemoryPressureRouter.java`

**行号**: 52-56

**代码**:
```java
private void dispatchMemoryPressure(int level) {
  for (MemoryPressureListener listener : mListeners) {
    listener.handleMemoryPressure(level);
  }
}
```

**作用**: 遍历所有监听器，分发内存压力事件

**参数**: `level = 40`

---

### 🟡 层级 3: Java 层 - ReactHost 监听器

#### **函数 3: `MemoryPressureListener.handleMemoryPressure(int level)`**

**文件**: `ReactAndroid/src/main/java/com/facebook/react/runtime/ReactHostImpl.java`

**行号**: 621-632

**代码**:
```java
private MemoryPressureListener createMemoryPressureListener(ReactInstance reactInstance) {
  WeakReference<ReactInstance> weakReactInstance = new WeakReference<>(reactInstance);
  return (level) -> {
    mBGExecutor.execute(() -> {
      @Nullable ReactInstance strongReactInstance = weakReactInstance.get();
      if (strongReactInstance != null) {
        strongReactInstance.handleMemoryPressure(level);  // ⭐ 调用下一层
      }
    });
  };
}
```

**作用**:
- Lambda 表达式实现 `MemoryPressureListener` 接口
- 在后台线程执行内存压力处理
- 使用 WeakReference 避免内存泄漏

**参数**: `level = 40`

**重要**: 这是一个匿名 lambda 实现，在 `ReactHostImpl` 中创建

---

### 🟢 层级 4: Java 层 - ReactInstance 处理

#### **函数 4: `ReactInstance.handleMemoryPressure(int level)`**

**文件**: `ReactAndroid/src/main/java/com/facebook/react/runtime/ReactInstance.java`

**行号**: 514-524

**代码**:
```java
public void handleMemoryPressure(int level) {
  try {
    handleMemoryPressureJs(level);  // ⭐ 调用 native 方法
  } catch (NullPointerException e) {
    ReactSoftExceptionLogger.logSoftException(
        TAG,
        new ReactNoCrashSoftException(
            "Native method handleMemoryPressureJs is called earlier than librninstance.so got ready."));
  }
}
```

**作用**: 调用 native 方法，进入 JNI 层

**参数**: `level = 40`

---

#### **函数 5: `ReactInstance.handleMemoryPressureJs(int pressureLevel)` [Native 声明]**

**文件**: `ReactAndroid/src/main/java/com/facebook/react/runtime/ReactInstance.java`

**行号**: 509

**代码**:
```java
private native void handleMemoryPressureJs(int pressureLevel);
```

**作用**: Native 方法声明，桥接到 C++ 层

**参数**: `pressureLevel = 40`

---

### 🔵 层级 5: JNI 层 - Java 到 C++ 桥接

#### **函数 6: `JReactInstance::handleMemoryPressureJs(jint level)`**

**文件**: `ReactAndroid/src/main/jni/react/runtime/jni/JReactInstance.cpp`

**行号**: 209-211

**代码**:
```cpp
void JReactInstance::handleMemoryPressureJs(jint level) {
  instance_->handleMemoryPressureJs(level);  // ⭐ 调用 C++ ReactInstance
}
```

**作用**: JNI 包装器，转发到 C++ ReactInstance

**参数**: `level = 40`

**类型转换**: `jint` (Java int) → `int` (C++ int)

---

### 🟣 层级 6: C++ 层 - 核心处理逻辑

#### **函数 7: `ReactInstance::handleMemoryPressureJs(int pressureLevel)`**

**文件**: `ReactCommon/react/runtime/ReactInstance.cpp`

**行号**: 613-682

**代码**:
```cpp
void ReactInstance::handleMemoryPressureJs(int pressureLevel) {
  // 定义内存压力等级枚举
  enum AndroidMemoryPressure {
    TRIM_MEMORY_BACKGROUND = 40,
    TRIM_MEMORY_COMPLETE = 80,
    TRIM_MEMORY_MODERATE = 60,
    TRIM_MEMORY_RUNNING_CRITICAL = 15,
    TRIM_MEMORY_RUNNING_LOW = 10,
    TRIM_MEMORY_RUNNING_MODERATE = 5,
    TRIM_MEMORY_UI_HIDDEN = 20,
  };

  const char* levelName;
  switch (pressureLevel) {
    case TRIM_MEMORY_BACKGROUND:  // pressureLevel = 40
      levelName = "TRIM_MEMORY_BACKGROUND";
      break;
    // ... 其他 case
  }

  switch (pressureLevel) {
    case TRIM_MEMORY_RUNNING_LOW:
    case TRIM_MEMORY_RUNNING_MODERATE:
    case TRIM_MEMORY_UI_HIDDEN:
      // ❌ 非严重级别：不触发 GC
      LOG(INFO) << "Memory warning (pressure level: " << levelName
                << ") received by JS VM, ignoring because it's non-severe";
      break;

    case TRIM_MEMORY_BACKGROUND:       // ⭐ 40 - 进入后台
    case TRIM_MEMORY_COMPLETE:         // 80
    case TRIM_MEMORY_MODERATE:         // 60
    case TRIM_MEMORY_RUNNING_CRITICAL: // 15
      // ✅ 严重级别：触发 GC
      LOG(INFO) << "Memory warning (pressure level: " << levelName
                << ") received by JS VM, running a GC";
      runtimeScheduler_->scheduleWork([=](jsi::Runtime& runtime) {
        SystraceSection s("ReactInstance::handleMemoryPressure");
        runtime.instrumentation().collectGarbage(levelName);  // ⭐ 触发 GC
      });
      break;

    default:
      LOG(WARNING) << "Memory warning (pressure level: " << pressureLevel
                   << ") received by JS VM, unrecognized pressure level";
      break;
  }
}
```

**作用**:
- 根据内存压力等级决定是否触发 GC
- 对于严重级别（包括 TRIM_MEMORY_BACKGROUND），通过 RuntimeScheduler 调度 GC

**参数**: `pressureLevel = 40`

---

### ⚪ 层级 7: RuntimeScheduler - 异步调度

#### **函数 8: `runtimeScheduler_->scheduleWork(...)`**

**位置**: ReactInstance.cpp:670-673

**代码**:
```cpp
runtimeScheduler_->scheduleWork([=](jsi::Runtime& runtime) {
  SystraceSection s("ReactInstance::handleMemoryPressure");
  runtime.instrumentation().collectGarbage(levelName);
});
```

**作用**:
- 在 JavaScript 线程上异步执行 lambda
- 确保 GC 在正确的线程上调用
- 使用 Systrace 记录性能数据

**参数**: `levelName = "TRIM_MEMORY_BACKGROUND"`

---

### ⚫ 层级 8: JSI 接口 - GC 触发

#### **函数 9: `runtime.instrumentation().collectGarbage(levelName)`**

**位置**: ReactInstance.cpp:672 (lambda 内部)

**接口定义**: `ReactCommon/jsi/jsi/instrumentation.h:60-63`

**代码**:
```cpp
// 接口定义
class Instrumentation {
public:
  virtual void collectGarbage(std::string cause) = 0;
};

// 调用
runtime.instrumentation().collectGarbage(levelName);
```

**作用**:
- 调用 JavaScript 引擎的 GC 接口
- 跨引擎统一接口（Hermes、V8、JSC）
- 传入原因字符串用于日志和性能分析

**参数**: `cause = "TRIM_MEMORY_BACKGROUND"`

---

## 📊 调用链汇总表

| 层级 | 函数名 | 文件位置 | 行号 | 语言 | 参数 |
|------|--------|---------|------|------|------|
| 1 | `onTrimMemory` | `MemoryPressureRouter.java` | 42 | Java | `level=40` |
| 2 | `dispatchMemoryPressure` | `MemoryPressureRouter.java` | 52 | Java | `level=40` |
| 3 | `handleMemoryPressure` (lambda) | `ReactHostImpl.java` | 623-628 | Java | `level=40` |
| 4 | `handleMemoryPressure` | `ReactInstance.java` | 514 | Java | `level=40` |
| 5 | `handleMemoryPressureJs` | `ReactInstance.java` | 509 | Java (native) | `pressureLevel=40` |
| 6 | `handleMemoryPressureJs` | `JReactInstance.cpp` | 209 | C++ (JNI) | `level=40` |
| 7 | `handleMemoryPressureJs` | `ReactInstance.cpp` | 613 | C++ | `pressureLevel=40` |
| 8 | `scheduleWork` | `ReactInstance.cpp` | 670 | C++ | lambda |
| 9 | `collectGarbage` | `ReactInstance.cpp` | 672 | C++ (JSI) | `"TRIM_MEMORY_BACKGROUND"` |

---

## 🔍 关键代码验证路径

### 验证步骤

使用以下命令可以验证每个函数的存在：

#### 1. Java 层验证

```bash
# 函数 1 & 2
grep -n "onTrimMemory\|dispatchMemoryPressure" \
  packages/react-native/packages/react-native/ReactAndroid/src/main/java/com/facebook/react/MemoryPressureRouter.java

# 函数 3
grep -n "createMemoryPressureListener" \
  packages/react-native/packages/react-native/ReactAndroid/src/main/java/com/facebook/react/runtime/ReactHostImpl.java

# 函数 4 & 5
grep -n "handleMemoryPressure" \
  packages/react-native/packages/react-native/ReactAndroid/src/main/java/com/facebook/react/runtime/ReactInstance.java
```

#### 2. JNI 层验证

```bash
# 函数 6
grep -n "handleMemoryPressureJs" \
  packages/react-native/packages/react-native/ReactAndroid/src/main/jni/react/runtime/jni/JReactInstance.cpp
```

#### 3. C++ 层验证

```bash
# 函数 7, 8, 9
grep -n "handleMemoryPressureJs\|scheduleWork\|collectGarbage" \
  packages/react-native/packages/react-native/ReactCommon/react/runtime/ReactInstance.cpp
```

---

## 🎯 关键知识点

### 1. 系统回调机制

```java
// MemoryPressureRouter 注册到系统
public MemoryPressureRouter(Context context) {
  context.getApplicationContext().registerComponentCallbacks(this);
}
```

- Android 系统通过 `ComponentCallbacks2` 接口回调
- 应用进入后台时，系统自动调用 `onTrimMemory(40)`

---

### 2. 线程调度

```java
// ReactHostImpl 中的后台线程执行
mBGExecutor.execute(() -> {
  strongReactInstance.handleMemoryPressure(level);
});
```

```cpp
// ReactInstance 中的 JS 线程调度
runtimeScheduler_->scheduleWork([=](jsi::Runtime& runtime) {
  runtime.instrumentation().collectGarbage(levelName);
});
```

- Java 层：在后台线程接收回调
- C++ 层：通过 RuntimeScheduler 调度到 JS 线程执行 GC

---

### 3. 内存压力分级处理

```cpp
switch (pressureLevel) {
  case TRIM_MEMORY_BACKGROUND:       // 40 ✅ 触发 GC
  case TRIM_MEMORY_COMPLETE:         // 80 ✅ 触发 GC
  case TRIM_MEMORY_MODERATE:         // 60 ✅ 触发 GC
  case TRIM_MEMORY_RUNNING_CRITICAL: // 15 ✅ 触发 GC
    // 严重级别：触发 GC
    break;

  case TRIM_MEMORY_RUNNING_LOW:      // 10 ❌ 不触发
  case TRIM_MEMORY_RUNNING_MODERATE: // 5  ❌ 不触发
  case TRIM_MEMORY_UI_HIDDEN:        // 20 ❌ 不触发
    // 非严重级别：仅记录日志
    break;
}
```

---

### 4. JSI 跨引擎抽象

```cpp
// JSI 统一接口
runtime.instrumentation().collectGarbage(levelName);
```

- Hermes: 调用 Hermes GC
- V8: 调用 V8 GC
- JavaScriptCore: 调用 JSC GC

**统一的抽象层，支持多种 JavaScript 引擎**

---

## 📁 完整文件路径索引

### Java 文件

```
packages/react-native/packages/react-native/
├── ReactAndroid/src/main/java/com/facebook/react/
│   ├── MemoryPressureRouter.java (行 42, 52)
│   └── runtime/
│       ├── ReactHostImpl.java (行 621-632)
│       └── ReactInstance.java (行 509, 514)
```

### C++ 文件

```
packages/react-native/packages/react-native/
├── ReactAndroid/src/main/jni/react/runtime/jni/
│   └── JReactInstance.cpp (行 209)
└── ReactCommon/
    ├── react/runtime/
    │   └── ReactInstance.cpp (行 613-682)
    └── jsi/jsi/
        └── instrumentation.h (行 60)
```

---

## 🔄 时序图

```
时间轴：用户操作 → 系统回调 → React Native 响应 → GC 执行
━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━━

T0: 用户按 Home 键，应用进入后台
    │
T1: Android System 检测到应用状态变化
    │
T2: System → MemoryPressureRouter.onTrimMemory(40)
    │         ↓
T3:           MemoryPressureRouter.dispatchMemoryPressure(40)
    │         ↓
T4:           MemoryPressureListener.handleMemoryPressure(40)
    │         ↓ [后台线程]
T5:           ReactInstance.handleMemoryPressure(40)
    │         ↓
T6:           ReactInstance.handleMemoryPressureJs(40) [Java native]
    │         ↓ [JNI]
T7:           JReactInstance::handleMemoryPressureJs(40)
    │         ↓
T8:           ReactInstance::handleMemoryPressureJs(40) [C++]
    │         ↓
T9:           runtimeScheduler_->scheduleWork(...)
    │         ↓ [JS 线程]
T10:          runtime.instrumentation().collectGarbage("TRIM_MEMORY_BACKGROUND")
    │         ↓
T11: JavaScript GC 执行完成，内存释放
    │
    ▼
```

---

## 📌 总结

### 核心要点

1. ✅ **所有函数均可在代码中找到**
2. ✅ **完整的跨语言调用链**：Java → JNI → C++ → JSI
3. ✅ **线程调度清晰**：后台线程接收 → JS 线程执行 GC
4. ✅ **内存压力分级处理**：严重级别才触发 GC
5. ✅ **跨引擎统一接口**：支持 Hermes、V8、JSC

### 关键数字

- **9 个函数调用**：从系统回调到 GC 执行
- **3 种语言**：Java、C++、JSI
- **2 个线程**：后台线程（接收）+ JS 线程（执行）
- **1 个目标**：释放内存，避免应用被杀

---

## 更新日志

- **2026-01-14**: 初始版本，完整的 Android 后台 GC 调用链分析

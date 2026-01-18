# Hermes JavaScript Stack Trace API

## 概述

本文档介绍如何从 Hermes JavaScript 引擎中获取 JavaScript 调用栈信息。

---

## API 方法

### 方法 1: 运行时捕获栈信息

**文件位置**: `hermes/API/hermes/DebuggerAPI.h:223`

```cpp
/// Capture the current stack trace.
/// \return a StackTrace representing the current call stack.
StackTrace captureStackTrace() const;
```

**使用场景**:
- ✅ 在 JavaScript 代码正常执行时捕获调用栈
- ✅ 用于日志记录、错误报告、性能分析
- ✅ 不需要启用调试器
- ✅ 可以在任何时候调用

**使用示例**:

```cpp
#include <hermes/DebuggerAPI.h>

// 假设已经有 Debugger 实例
facebook::hermes::debugger::Debugger& debugger = getDebugger();

// 捕获当前调用栈
facebook::hermes::debugger::StackTrace stackTrace = debugger.captureStackTrace();

// 遍历调用栈帧
uint32_t frameCount = stackTrace.callFrameCount();
LOG(INFO) << "Stack trace has " << frameCount << " frames";

for (uint32_t i = 0; i < frameCount; i++) {
  facebook::hermes::debugger::CallFrameInfo frame = stackTrace.callFrameForIndex(i);

  LOG(INFO) << "Frame " << i << ": "
            << frame.functionName << " at "
            << frame.location.fileName << ":"
            << frame.location.line << ":"
            << frame.location.column;
}
```

---

### 方法 2: 调试器暂停时获取栈信息

**文件位置**: `hermes/API/hermes/DebuggerAPI.h:92`

```cpp
/// Get the current stack trace.
/// \return the current StackTrace, which contains a list of CallFrameInfos.
const StackTrace& getStackTrace() const;
```

**使用场景**:
- ✅ 在调试器暂停时（断点、异常、单步执行）获取栈信息
- ✅ 需要调试器处于暂停状态
- ⚠️ 只能在 `ProgramState` 对象上调用
- ⚠️ 不能在正常执行时调用

**使用示例**:

```cpp
#include <hermes/DebuggerAPI.h>

// 在调试器暂停回调中
void onDebuggerPaused(const facebook::hermes::debugger::ProgramState& state) {
  // 获取当前调用栈
  const facebook::hermes::debugger::StackTrace& stackTrace = state.getStackTrace();

  uint32_t frameCount = stackTrace.callFrameCount();
  LOG(INFO) << "Debugger paused with " << frameCount << " frames";

  for (uint32_t i = 0; i < frameCount; i++) {
    facebook::hermes::debugger::CallFrameInfo frame = stackTrace.callFrameForIndex(i);

    LOG(INFO) << "Frame " << i << ": "
              << frame.functionName << " at "
              << frame.location.fileName << ":"
              << frame.location.line << ":"
              << frame.location.column;
  }
}
```

---

## 数据结构

### StackTrace

**文件位置**: `hermes/Public/DebuggerTypes.h:75-95`

```cpp
/// StackTrace represents a list of call frames, either in the current execution
/// or captured in an exception.
struct StackTrace {
  /// \return the number of call frames.
  uint32_t callFrameCount() const {
    return frames_.size();
  }

  /// \return call frame info at a given index. 0 represents the topmost
  /// (current) frame on the call stack.
  CallFrameInfo callFrameForIndex(uint32_t index) const {
    return frames_.at(index);
  }

  StackTrace() {}

 private:
  explicit StackTrace(std::vector<CallFrameInfo> frames)
      : frames_(std::move(frames)){};
  friend ProgramState;
  friend ::hermes::vm::Debugger;
  std::vector<CallFrameInfo> frames_;
};
```

**说明**:
- `callFrameCount()`: 返回调用栈帧的数量
- `callFrameForIndex(index)`: 获取指定索引的栈帧信息
  - 索引 0 表示最顶层（当前正在执行）的栈帧
  - 索引递增表示调用链向上追溯

---

### CallFrameInfo

**文件位置**: `hermes/Public/DebuggerTypes.h:64-71`

```cpp
/// CallFrameInfo is a value type representing an entry in a call stack.
struct CallFrameInfo {
  /// Name of the function executing in this frame.
  String functionName;

  /// Source location of the program counter for this frame.
  SourceLocation location;
};
```

**字段说明**:
- `functionName`: 当前栈帧正在执行的函数名称
- `location`: 当前执行位置的源代码位置信息

---

### SourceLocation

**文件位置**: `hermes/Public/DebuggerTypes.h:50-62`

```cpp
/// A SourceLocation is a small value-type representing a location in a source
/// file.
constexpr uint32_t kInvalidLocation = ~0u;
struct SourceLocation {
  /// Line in the source. 1 based.
  uint32_t line = kInvalidLocation;

  /// Column in the source. 1 based.
  uint32_t column = kInvalidLocation;

  /// Identifier of the source file.
  ScriptID fileId = kInvalidLocation;

  /// Name of the source file.
  String fileName;
};
```

**字段说明**:
- `line`: 源代码行号（从 1 开始）
- `column`: 源代码列号（从 1 开始）
- `fileId`: 脚本文件的唯一标识符
- `fileName`: 源代码文件名

---

## 完整使用示例

### 示例 1: 在异常处理中捕获调用栈

```cpp
#include <hermes/DebuggerAPI.h>
#include <glog/logging.h>

void handleJavaScriptException(
    facebook::hermes::debugger::Debugger& debugger,
    const std::exception& e) {

  LOG(ERROR) << "JavaScript exception: " << e.what();

  // 捕获当前调用栈
  facebook::hermes::debugger::StackTrace stackTrace = debugger.captureStackTrace();

  LOG(ERROR) << "Stack trace:";
  uint32_t frameCount = stackTrace.callFrameCount();

  for (uint32_t i = 0; i < frameCount; i++) {
    auto frame = stackTrace.callFrameForIndex(i);

    LOG(ERROR) << "  at " << frame.functionName
               << " (" << frame.location.fileName
               << ":" << frame.location.line
               << ":" << frame.location.column << ")";
  }
}
```

---

### 示例 2: 在性能分析中记录调用栈

```cpp
#include <hermes/DebuggerAPI.h>
#include <chrono>

class PerformanceTracker {
public:
  void recordSlowOperation(
      facebook::hermes::debugger::Debugger& debugger,
      const std::string& operationName,
      double durationMs) {

    if (durationMs > 100.0) {  // 超过 100ms 认为是慢操作
      LOG(WARNING) << "Slow operation: " << operationName
                   << " took " << durationMs << "ms";

      // 捕获调用栈以便分析
      auto stackTrace = debugger.captureStackTrace();

      LOG(WARNING) << "Call stack:";
      for (uint32_t i = 0; i < stackTrace.callFrameCount(); i++) {
        auto frame = stackTrace.callFrameForIndex(i);
        LOG(WARNING) << "  " << i << ": " << frame.functionName;
      }
    }
  }
};
```

---

### 示例 3: 在调试器暂停回调中分析栈帧

```cpp
#include <hermes/DebuggerAPI.h>

class MyDebuggerDelegate {
public:
  void onBreakpointHit(
      const facebook::hermes::debugger::ProgramState& state,
      facebook::hermes::debugger::BreakpointID breakpointId) {

    LOG(INFO) << "Breakpoint " << breakpointId << " hit";

    // 获取调用栈
    const auto& stackTrace = state.getStackTrace();

    // 打印当前函数
    if (stackTrace.callFrameCount() > 0) {
      auto topFrame = stackTrace.callFrameForIndex(0);
      LOG(INFO) << "Current function: " << topFrame.functionName;
      LOG(INFO) << "Location: " << topFrame.location.fileName
                << ":" << topFrame.location.line;
    }

    // 打印调用链
    LOG(INFO) << "Call chain:";
    for (uint32_t i = 0; i < stackTrace.callFrameCount(); i++) {
      auto frame = stackTrace.callFrameForIndex(i);
      LOG(INFO) << "  " << i << ". " << frame.functionName;
    }
  }
};
```

---

## 方法对比

| 特性 | `captureStackTrace()` | `getStackTrace()` |
|------|----------------------|-------------------|
| **调用位置** | `Debugger` 对象 | `ProgramState` 对象 |
| **使用时机** | 任何时候 | 仅在调试器暂停时 |
| **需要调试器暂停** | ❌ 否 | ✅ 是 |
| **性能开销** | 较低 | 无额外开销（已捕获） |
| **典型用途** | 错误日志、性能分析 | 调试断点、单步执行 |
| **返回值** | 新创建的 `StackTrace` | 引用已有的 `StackTrace` |

---

## 注意事项

### 1. 线程安全

⚠️ 这些 API 必须在 JavaScript 执行线程中调用，不能跨线程使用。

```cpp
// ✅ 正确：在 JS 线程中调用
runtimeScheduler_->scheduleWork([&](jsi::Runtime& runtime) {
  auto stackTrace = debugger.captureStackTrace();
  // 处理 stackTrace...
});

// ❌ 错误：在其他线程直接调用
std::thread([&]() {
  auto stackTrace = debugger.captureStackTrace();  // 危险！
}).detach();
```

---

### 2. 性能影响

- `captureStackTrace()` 会遍历当前调用栈并创建副本，有一定性能开销
- 建议仅在需要时调用（如异常、错误、性能瓶颈分析）
- 不要在高频调用的代码路径中使用

---

### 3. 字符串编码

**文件位置**: `hermes/Public/DebuggerTypes.h:31-34`

```cpp
/// Strings in the Debugger are UTF-8 encoded. When converting from a JavaScript
/// string, valid UTF-16 surrogate pairs are decoded. Surrogate halves are
/// converted into the Unicode replacement character.
using String = std::string;
```

- 所有字符串（函数名、文件名）都使用 UTF-8 编码
- 无效的 UTF-16 代理对会被转换为 Unicode 替换字符

---

### 4. 栈帧索引

```cpp
// 索引 0 = 最顶层（当前正在执行的函数）
auto currentFrame = stackTrace.callFrameForIndex(0);

// 索引递增 = 向调用链上层追溯
auto callerFrame = stackTrace.callFrameForIndex(1);
auto callerCallerFrame = stackTrace.callFrameForIndex(2);
```

---

## 相关文件路径

### Hermes 引擎

```
packages/tester/harmony/react_native_openharmony/src/main/cpp/third-party/hermes/
├── API/hermes/
│   └── DebuggerAPI.h                    # Debugger 主接口（行 92, 223）
└── public/hermes/Public/
    └── DebuggerTypes.h                  # 类型定义（行 50-62, 64-71, 75-95）
```

### React Native

```
packages/react-native/packages/react-native/ReactCommon/
├── hermes/
│   └── inspector/                       # Chrome DevTools 协议实现
└── jsi/
    └── jsi/instrumentation.h            # JSI 性能分析接口
```

---

## 实际应用场景

### 1. 错误报告

在生产环境中捕获 JavaScript 异常时，附带调用栈信息有助于快速定位问题。

### 2. 性能分析

记录执行缓慢的操作的调用栈，帮助识别性能瓶颈。

### 3. 调试工具

实现 Chrome DevTools 协议时，需要将 Hermes 的调用栈信息转换为 DevTools 格式。

### 4. 崩溃分析

在 C++ 层捕获到异常时，同时记录 JavaScript 调用栈，提供完整的崩溃上下文。

---

## 总结

- **运行时捕获**: 使用 `Debugger::captureStackTrace()` - 适用于日志、错误报告、性能分析
- **调试器暂停**: 使用 `ProgramState::getStackTrace()` - 适用于断点、单步调试
- **数据结构**: `StackTrace` → `CallFrameInfo` → `SourceLocation` 三层结构
- **注意事项**: 必须在 JS 线程调用，注意性能开销

---

## 更新日志

- **2026-01-14**: 初始版本，介绍 Hermes 调用栈 API

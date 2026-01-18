# jsvmInitOptions 从 ArkTS 到 C++ 的完整调用链

## 📋 概述

`jsvmInitOptions` 用于配置 JSVM（JavaScript 虚拟机）的启动参数，最终传递给 HarmonyOS 的 `OH_JSVM_Init` API。

---

## 🔄 完整调用链

### 层级 1: ArkTS 用户代码

**用户使用**:

```typescript
// 在创建 RN 实例时配置
const rnInstance = new RNInstance({
  jsvmInitOptions: [
    '--expose-gc',           // 暴露 gc() 函数
    '--max-old-space-size=512',  // 设置最大内存
    '--optimize-for-size',   // 优化内存占用
  ]
});
```

---

### 层级 2: RNInstance (ArkTS)

**文件**: `RNInstance.ts:467-572`

```typescript
export type JSVMInitOption = string;

interface RNInstanceDescriptor {
  jsvmInitOptions?: ReadonlyArray<JSVMInitOption>;
  // ...
}

class RNInstance {
  constructor(
    // ...
    private jsvmInitOptions?: ReadonlyArray<JSVMInitOption>,
  ) {
    // ...
  }

  async start() {
    // 传递给 NapiBridge
    const napiBridge = this.napiBridge.create(
      // ...
      this.jsvmInitOptions ?? JSVM_INIT_OPTIONS_PRESET.DEFAULT,  // ⭐ 使用默认值或用户配置
    );
  }
}
```

**预设选项**:

```typescript
export const JSVM_INIT_OPTIONS_PRESET = {
  DEFAULT: [],  // 默认为空数组
  // 可以定义其他预设
} as const satisfies Record<string, ReadonlyArray<JSVMInitOption>>;
```

---

### 层级 3: NapiBridge (ArkTS → Native)

**文件**: `NapiBridge.ts:169-193`

```typescript
class NapiBridge {
  create(
    instanceId: number,
    turboModuleProvider: TurboModuleProvider,
    mutationsListener: MutationsListener,
    componentCommandsListener: ComponentCommandsListener,
    onCppMessage: OnCppMessage,
    shouldEnableDebugger: boolean,
    cppFeatureFlags: CppFeatureFlag[],
    resourceManager: ohosResourceManager.ResourceManager,
    fontPathByFontFamily: Record<string, string>,
    jsvmInitOptions: ReadonlyArray<JSVMInitOption>,  // ⭐ 参数 9
    hspModuleName: string,
    imageSourceByName: Record<string, string>,
  ) {
    const result = this.libRNOHApp?.onCreateRNInstance(
      instanceId,
      turboModuleProvider,
      mutationsListener,
      componentCommandsListener,
      onCppMessage,
      shouldEnableDebugger,
      cppFeatureFlagStatusByName,
      frameNodeFactoryRef,
      resourceManager,
      envId,
      fontPathByFontFamily,
      jsvmInitOptions,  // ⭐ 传递到 C++ 层
      hspModuleName,
      imageSourceByName,
    );
    return this.unwrapResult(result)
  }
}
```

---

### 层级 4: RNOHAppNapiBridge (C++ NAPI 入口)

**文件**: `RNOHAppNapiBridge.cpp:278-352`

```cpp
static napi_value onCreateRNInstance(napi_env env, napi_callback_info info) {
  return invoke(env, [&] {
    ArkJS arkJS(env);
    auto args = arkJS.getCallbackArgs(info, 14);  // 接收 14 个参数

    size_t rnInstanceId = arkJS.getDouble(args[0]);
    // ... args[1] ~ args[10] 处理其他参数

    // ⭐ 参数 11: jsvmInitOptions (从 ArkTS Array 转换为 folly::dynamic)
    auto jsvmInitOptions = arkJS.getDynamic(args[11]);

    auto hspModuleName = arkJS.getString(args[12]);
    auto imageSourceByName = arkJS.getObjectProperties(args[13]);

    // 创建 JS 引擎
#if USE_HERMES
    // Hermes 不需要 initOptions
    auto jsEngineProvider =
        std::make_shared<JSEngineProvider<facebook::react::HermesInstance>>(
            std::make_shared<facebook::react::EmptyReactNativeConfig>());
#else
    // ⭐ JSVM 使用 initOptions
    auto jsEngineProvider =
        std::make_shared<JSEngineProvider<jsvm::JSVMInstance>>(
            std::make_shared<facebook::react::EmptyReactNativeConfig>(),
            jsvmInitOptions);  // ⭐ 传递给 JSVMInstance
#endif

    // 创建 RN 实例
    auto rnInstance = createRNInstance(
        rnInstanceId,
        env,
        // ...
        jsEngineProvider,  // ⭐ 包含 jsvmInitOptions
        // ...
    );

    // ...
  });
}
```

**关键点**:
- `arkJS.getDynamic(args[11])` 将 ArkTS 数组转换为 `folly::dynamic`
- `folly::dynamic` 是 Facebook 的动态类型库，类似 JSON

---

### 层级 5: JSEngineProvider

**文件**: `RNInstanceFactory.h` (推测路径)

```cpp
template<typename JSEngineType>
class JSEngineProvider {
public:
  JSEngineProvider(
      std::shared_ptr<const ReactNativeConfig> config,
      folly::dynamic initOptions)  // ⭐ 保存 initOptions
      : config_(config), initOptions_(std::move(initOptions)) {}

  std::unique_ptr<JSRuntime> createJSRuntime(
      std::shared_ptr<CrashManager> crashManager,
      std::shared_ptr<MessageQueueThread> msgQueueThread,
      bool allocInOldGenBeforeTTI) {
    return JSEngineType::createJSRuntime(
        config_,
        crashManager,
        msgQueueThread,
        allocInOldGenBeforeTTI,
        initOptions_);  // ⭐ 传递给具体的 JSEngine
  }

private:
  std::shared_ptr<const ReactNativeConfig> config_;
  folly::dynamic initOptions_;
};
```

---

### 层级 6: JSVMInstance

**文件**: `JSVMInstance.h:20-28`

```cpp
class JSVMInstance {
public:
  static std::unique_ptr<JSRuntime> createJSRuntime(
      std::shared_ptr<const ReactNativeConfig> reactNativeConfig,
      std::shared_ptr<CrashManager> crashManager,
      std::shared_ptr<MessageQueueThread> msgQueueThread,
      bool allocInOldGenBeforeTTI,
      folly::dynamic initOptions) noexcept;  // ⭐ 接收 initOptions
};
```

**文件**: `JSVMInstance.cpp:49-63`

```cpp
std::unique_ptr<JSRuntime> JSVMInstance::createJSRuntime(
    std::shared_ptr<const ReactNativeConfig> reactNativeConfig,
    std::shared_ptr<CrashManager> crashManager,
    std::shared_ptr<MessageQueueThread> msgQueueThread,
    bool allocInOldGenBeforeTTI,
    folly::dynamic initOptions) noexcept {

  assert(msgQueueThread != nullptr);

  std::unique_ptr<JSVMRuntime> jsvmRuntime;
  msgQueueThread->runOnQueueSync([&]() {
    // ⭐ 创建 JSVMRuntime，传递 initOptions
    jsvmRuntime = std::make_unique<JSVMRuntime>(msgQueueThread, initOptions);
  });

  return std::make_unique<JSVMJSRuntime>(std::move(jsvmRuntime));
}
```

---

### 层级 7: JSVMRuntime (最终生效)

**文件**: `JSVMRuntime.cpp:33-77`

#### 构造函数

```cpp
JSVMRuntime::JSVMRuntime(
    std::shared_ptr<facebook::react::MessageQueueThread> jsQueue,
    folly::dynamic initOptions)  // ⭐ 接收 initOptions
    : JSVMRuntime(initOptions) {  // ⭐ 委托给另一个构造函数
  this->jsQueue = jsQueue;
  OH_JSVM_SetInstanceData(env, /* ... */);
}
```

#### 核心逻辑构造函数

```cpp
JSVMRuntime::JSVMRuntime(folly::dynamic initOptions)
    : hostObjectClass(nullptr) {
  static std::mutex lockInit;
  {
    const std::lock_guard<std::mutex> lock(lockInit);
    if (!initialized) {  // ⭐ 首次初始化
      auto len = initOptions.size();  // 获取选项数量

      if (len > 0) {
        // ⭐ 将 folly::dynamic 转换为 C 字符串数组
        int argc = len + 1;
        std::vector<std::string> temp(len);
        std::vector<const char*> args(argc);

        for (size_t i = 0; i < len; i++) {
          temp.push_back(initOptions[i].asString());  // folly::dynamic → std::string
          args[i + 1] = temp.back().c_str();          // std::string → const char*
        }

        // ⭐ 关键：调用 HarmonyOS JSVM 初始化 API
        JSVM_InitOptions init_options{
            nullptr,       // snapshot_blob
            &argc,         // argc (参数数量)
            (char**)args.data(),  // argv (参数数组)
            true           // is_for_snapshot
        };
        OH_JSVM_Init(&init_options);  // ⭐⭐⭐ 最终生效！
      } else {
        // 没有选项，使用默认初始化
        OH_JSVM_Init(nullptr);
      }
      initialized = true;
    }
  }

  // 创建 JSVM 实例
  JSVMPointerValue::isJsThread = true;
  memset(&options, 0, sizeof(options));
  OH_JSVM_CreateVM(&options, &vm);
  OH_JSVM_OpenVMScope(vm, &vmScope);
  OH_JSVM_CreateEnv(vm, 0, nullptr, &env);
  OH_JSVM_OpenEnvScope(env, &envScope);
}
```

---

## 🎯 关键要点

### 1. 数据类型转换链

```
TypeScript Array<string>
  ↓ (NAPI)
folly::dynamic (C++ 动态类型)
  ↓ (asString())
std::vector<std::string>
  ↓ (c_str())
char** (C 字符串数组)
  ↓
OH_JSVM_Init()
```

---

### 2. OH_JSVM_Init 参数结构

```cpp
typedef struct {
  const char* snapshot_blob;  // 快照数据（nullptr 表示不使用）
  int* argc;                  // 参数数量指针
  char*** argv;               // 参数数组指针
  bool is_for_snapshot;       // 是否用于快照
} JSVM_InitOptions;
```

**传递的参数示例**:

```cpp
// 用户配置: ['--expose-gc', '--max-old-space-size=512']
// 转换后:
argc = 3  // len + 1
argv = [nullptr, "--expose-gc", "--max-old-space-size=512"]
       ↑
       占位符 (argv[0] 通常是程序名，这里不使用)
```

---

### 3. 单例初始化模式

```cpp
static std::mutex lockInit;
static bool initialized = false;

if (!initialized) {
  OH_JSVM_Init(&init_options);  // ⭐ 全局仅初始化一次
  initialized = true;
}
```

**重要**:
- `OH_JSVM_Init` 在整个进程生命周期中**仅调用一次**
- 后续创建的 `JSVMRuntime` 实例不会重复初始化
- 因此 `jsvmInitOptions` 只在**第一个 RN 实例**创建时生效

---

## 📊 调用链总结表

| 层级 | 文件/类 | 方法/函数 | 参数名 | 类型 |
|------|--------|----------|--------|------|
| 1 | 用户代码 | RNInstance 构造 | `jsvmInitOptions` | `Array<string>` |
| 2 | `RNInstance.ts` | `constructor` | `jsvmInitOptions` | `ReadonlyArray<JSVMInitOption>` |
| 3 | `NapiBridge.ts` | `create` | `jsvmInitOptions` | `ReadonlyArray<JSVMInitOption>` |
| 4 | `RNOHAppNapiBridge.cpp` | `onCreateRNInstance` | `args[11]` | `folly::dynamic` |
| 5 | `JSEngineProvider` | `createJSRuntime` | `initOptions` | `folly::dynamic` |
| 6 | `JSVMInstance.cpp` | `createJSRuntime` | `initOptions` | `folly::dynamic` |
| 7 | `JSVMRuntime.cpp` | 构造函数 | `initOptions` | `folly::dynamic` |
| 8 | **HarmonyOS API** | `OH_JSVM_Init` | `JSVM_InitOptions*` | `char**` |

---

## 💡 常用配置选项

### 内存相关

```typescript
jsvmInitOptions: [
  '--max-old-space-size=512',    // 最大老生代内存 (MB)
  '--max-semi-space-size=16',    // 最大新生代内存 (MB)
  '--optimize-for-size',         // 优化内存占用
]
```

### 调试相关

```typescript
jsvmInitOptions: [
  '--expose-gc',                 // 暴露 global.gc() 函数
  '--trace-gc',                  // 打印 GC 日志
  '--trace-gc-verbose',          // 详细 GC 日志
]
```

### 性能相关

```typescript
jsvmInitOptions: [
  '--jitless',                   // 禁用 JIT 编译
  '--no-opt',                    // 禁用优化
  '--always-opt',                // 总是优化
]
```

---

## 🔍 验证方法

### 1. 添加日志验证传递

在 `JSVMRuntime.cpp:40-51` 添加日志：

```cpp
auto len = initOptions.size();
LOG(INFO) << "[JSVM] Received " << len << " init options:";

if (len > 0) {
  for (size_t i = 0; i < len; i++) {
    auto option = initOptions[i].asString();
    LOG(INFO) << "[JSVM]   [" << i << "] " << option;
    temp.push_back(option);
    args[i + 1] = temp.back().c_str();
  }
  // ...
  OH_JSVM_Init(&init_options);
  LOG(INFO) << "[JSVM] OH_JSVM_Init called with " << argc << " arguments";
}
```

### 2. 查看日志输出

```bash
hdc shell hilog | grep "\[JSVM\]"
```

**期望输出**:

```
[JSVM] Received 3 init options:
[JSVM]   [0] --expose-gc
[JSVM]   [1] --max-old-space-size=512
[JSVM]   [2] --optimize-for-size
[JSVM] OH_JSVM_Init called with 4 arguments
```

---

## ⚠️ 注意事项

### 1. 全局单例初始化

```cpp
static bool initialized = false;
if (!initialized) {
  OH_JSVM_Init(&init_options);  // 仅执行一次
  initialized = true;
}
```

**影响**:
- 第一个 RN 实例的 `jsvmInitOptions` 会生效
- 后续 RN 实例的 `jsvmInitOptions` **会被忽略**
- 如果需要不同配置，必须在首次创建实例时设置

---

### 2. 选项有效性

并非所有 V8/Node.js 选项都被 JSVM 支持。需要参考 HarmonyOS JSVM 文档确认可用选项。

---

### 3. Hermes vs JSVM

```cpp
#if USE_HERMES
    // Hermes 不使用 initOptions
    auto jsEngineProvider = /* ... */;
#else
    // JSVM 使用 initOptions
    auto jsEngineProvider = /* ... initOptions */;
#endif
```

如果使用 Hermes 引擎，`jsvmInitOptions` **不会生效**。

---

## 📁 相关文件索引

### ArkTS 层

```
packages/tester/harmony/react_native_openharmony/src/main/ets/RNOH/
├── RNInstance.ts (L467, L572, L713)
├── NapiBridge.ts (L169, L189)
└── RNInstanceRegistry.ets (L125)
```

### C++ 层

```
packages/tester/harmony/react_native_openharmony/src/main/cpp/
├── RNOHAppNapiBridge.cpp (L278-352)
└── RNOH/JSEngine/jsvm/
    ├── JSVMInstance.h (L27)
    ├── JSVMInstance.cpp (L49-63)
    └── JSVMRuntime.cpp (L33-77)  ⭐ 最终生效
```

---

## 🎯 总结

### 数据流向

```
用户配置 (TypeScript Array)
  ↓
RNInstance (ArkTS)
  ↓
NapiBridge (ArkTS → Native)
  ↓
onCreateRNInstance (NAPI C++)
  ↓
JSEngineProvider (模板类)
  ↓
JSVMInstance::createJSRuntime (静态方法)
  ↓
JSVMRuntime::JSVMRuntime (构造函数)
  ↓
OH_JSVM_Init (HarmonyOS JSVM API) ⭐ 最终生效
```

### 关键点

1. ✅ `jsvmInitOptions` 从 ArkTS 传递到 C++ 层
2. ✅ 通过 `folly::dynamic` 进行跨语言数据传递
3. ✅ 在 `JSVMRuntime` 构造函数中转换为 C 字符串数组
4. ✅ 最终调用 `OH_JSVM_Init()` 初始化 JSVM
5. ⚠️ 全局仅初始化一次，后续实例的配置会被忽略

---

## 更新日志

- **2026-01-15**: 初始版本，完整的 jsvmInitOptions 调用链分析

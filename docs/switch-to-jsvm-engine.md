# 从 Hermes 切换到 JSVM 引擎

## 📋 当前状态

### 修改前
- **引擎**: Hermes
- **配置**: `USE_HERMES ON`

### 修改后
- **引擎**: JSVM (HarmonyOS 原生 JavaScript 引擎)
- **配置**: `USE_HERMES OFF`

---

## 🔧 修改内容

### 文件修改

**文件**: `packages/tester/harmony/react_native_openharmony/src/main/cpp/CMakeLists.txt`

**行号**: 15-18

#### 修改前

```cmake
if(NOT DEFINED USE_HERMES)
  set(USE_HERMES ON)  # 默认使用 Hermes
endif()
message("USE_HERMES is set to: ${USE_HERMES}")
```

#### 修改后

```cmake
if(NOT DEFINED USE_HERMES)
  set(USE_HERMES OFF)  # ✅ 切换到 JSVM 引擎
endif()
message("USE_HERMES is set to: ${USE_HERMES}")
```

---

## 🔄 引擎切换的影响

### 1. 编译时的变化

#### Hermes 模式 (USE_HERMES=1)

**文件**: `RNOHAppNapiBridge.cpp:341-346`

```cpp
#if USE_HERMES
    DLOG(INFO) << "Using HermesInstance";
    auto jsEngineProvider =
        std::make_shared<JSEngineProvider<facebook::react::HermesInstance>>(
            std::make_shared<facebook::react::EmptyReactNativeConfig>());
#else
```

**编译结果**:
- ✅ 编译 Hermes 相关代码
- ✅ 链接 `libhermes.so`
- ✅ 创建 `HermesInstance`

---

#### JSVM 模式 (USE_HERMES=0)

**文件**: `RNOHAppNapiBridge.cpp:347-351`

```cpp
#else
    DLOG(INFO) << "Using JSVMInstance";
    auto jsEngineProvider =
        std::make_shared<JSEngineProvider<jsvm::JSVMInstance>>(
            std::make_shared<facebook::react::EmptyReactNativeConfig>(),
            arkJS.getDynamic(args[11]));  // ⭐ 使用 jsvmInitOptions
#endif
```

**编译结果**:
- ✅ 编译 JSVM 相关代码
- ✅ 链接 HarmonyOS JSVM 库
- ✅ 创建 `JSVMInstance`
- ✅ **支持 `jsvmInitOptions` 配置**

---

### 2. 运行时的变化

#### 启动日志对比

**Hermes 模式**:
```
[INFO] Using HermesInstance
[INFO] Hermes engine initialized
```

**JSVM 模式**:
```
[INFO] Using JSVMInstance
[INFO] JSVM engine initialized with options: [--expose-gc, ...]
```

---

#### 内存和性能

| 特性 | Hermes | JSVM |
|------|--------|------|
| **内存占用** | 较低 | 中等 |
| **启动速度** | 快 | 中等 |
| **执行性能** | 优化的字节码 | JIT 编译 |
| **调试支持** | Chrome DevTools | HarmonyOS DevTools |
| **AOT 编译** | ✅ 支持 | ❌ 不支持 |
| **JIT 优化** | ❌ 不支持 | ✅ 支持 |

---

### 3. 可用功能的变化

#### jsvmInitOptions 配置

**Hermes 模式**:
```typescript
// ❌ jsvmInitOptions 会被忽略
const rnInstance = new RNInstance({
  jsvmInitOptions: ['--expose-gc']  // 无效
});
```

**JSVM 模式**:
```typescript
// ✅ jsvmInitOptions 生效
const rnInstance = new RNInstance({
  jsvmInitOptions: [
    '--expose-gc',              // ✅ 生效
    '--max-old-space-size=512', // ✅ 生效
    '--optimize-for-size',      // ✅ 生效
  ]
});
```

---

#### JavaScript 引擎特性

**Hermes 特性** (仅 Hermes 可用):
```javascript
// Hermes 特有的 API
if (global.HermesInternal) {
  HermesInternal.getRuntimeProperties();
  HermesInternal.getInstrumentedStats();
}
```

**JSVM 特性** (仅 JSVM 可用):
```javascript
// JSVM 支持的配置选项
if (typeof gc === 'function') {  // --expose-gc 启用后
  gc();  // 手动触发 GC
}
```

---

## 📊 编译选项配置

### CMakeLists.txt 中的条件编译

**文件**: `RNOH/CMakeLists.txt:42-52`

```cmake
if(USE_HERMES)
  # Hermes 模式
  file(GLOB RNOH_HERMES_SRC "${CMAKE_CURRENT_SOURCE_DIR}/JSEngine/hermes/*.cpp")
  target_sources(rnoh PRIVATE ${RNOH_HERMES_SRC})
  target_compile_definitions(rnoh
                             PUBLIC USE_HERMES=1)
else()
  # JSVM 模式
  file(GLOB RNOH_JSVM_SRC "${CMAKE_CURRENT_SOURCE_DIR}/JSEngine/jsvm/*.cpp")
  target_sources(rnoh PRIVATE ${RNOH_JSVM_SRC})
  target_compile_definitions(rnoh
                             PUBLIC USE_HERMES=0)
endif()
```

**编译影响**:

#### Hermes 模式
- 包含源文件: `JSEngine/hermes/*.cpp`
- 定义宏: `USE_HERMES=1`
- 链接库: Hermes 引擎库

#### JSVM 模式
- 包含源文件: `JSEngine/jsvm/*.cpp`
- 定义宏: `USE_HERMES=0`
- 链接库: HarmonyOS JSVM 库

---

## 🔍 验证切换是否成功

### 1. 编译时验证

编译时会看到日志：

```
-- USE_HERMES is set to: OFF
```

如果看到 `ON`，说明切换失败。

---

### 2. 运行时验证

#### 方法 1: 查看启动日志

```bash
hdc shell hilog | grep "Using.*Instance"
```

**期望输出**:
```
[INFO] Using JSVMInstance  ✅ 正确
```

**错误输出**:
```
[INFO] Using HermesInstance  ❌ 仍在使用 Hermes
```

---

#### 方法 2: 测试 jsvmInitOptions

在 `RNInstance.ts` 中配置：

```typescript
const rnInstance = new RNInstance({
  jsvmInitOptions: ['--expose-gc']
});
```

然后在 JavaScript 中测试：

```javascript
// 如果 JSVM 生效，gc 函数应该可用
if (typeof gc === 'function') {
  console.log('JSVM is active! gc() is available');
  gc();
} else {
  console.log('Still using Hermes or gc not exposed');
}
```

---

#### 方法 3: 检查引擎特有 API

```javascript
// Hermes 特有
if (global.HermesInternal) {
  console.log('Using Hermes');  // ❌ 不应该出现
}

// JSVM 可以暴露其他特性
if (typeof gc === 'function') {
  console.log('Using JSVM with --expose-gc');  // ✅ 应该出现
}
```

---

## 🛠️ 重新编译步骤

### 1. 清理构建缓存

```bash
cd packages/tester/harmony
hvigor clean
```

---

### 2. 重新编译

```bash
hvigor assembleHap --mode module -p module=entry@default -p product=default
```

或在 DevEco Studio 中：
- **Build → Clean Project**
- **Build → Rebuild Project**

---

### 3. 重新安装应用

```bash
hdc install -r entry-default-signed.hap
```

---

## ⚠️ 注意事项

### 1. 完全重新编译

**必须清理缓存后重新编译**，否则可能仍使用旧的 Hermes 库。

```bash
# ❌ 错误：直接编译可能不生效
hvigor assembleHap

# ✅ 正确：先清理再编译
hvigor clean && hvigor assembleHap
```

---

### 2. SO 库变化

切换引擎后，打包的 SO 库会变化：

#### Hermes 模式
```
libs/arm64-v8a/
├── libhermes.so        ✅ 包含
├── libjsvm.so          ❌ 不包含
└── librnoh_core.so
```

#### JSVM 模式
```
libs/arm64-v8a/
├── libhermes.so        ❌ 不包含
├── libjsvm.so          ✅ 包含 (HarmonyOS 系统库)
└── librnoh_core.so
```

**注意**: JSVM 是 HarmonyOS 系统自带的，不需要打包。

---

### 3. Bundle 兼容性

Hermes 和 JSVM 使用相同的 JavaScript Bundle（`.js` 文件），**无需重新打包 Bundle**。

但如果使用了 Hermes 字节码（`.hbc` 文件），则**必须改用普通 JS Bundle**。

---

### 4. 性能差异

- **Hermes**: 启动更快，内存更小，适合生产环境
- **JSVM**: 调试更方便，配置更灵活，适合开发环境

根据需求选择合适的引擎。

---

## 📁 相关文件清单

| 文件 | 修改内容 | 影响 |
|------|---------|------|
| `CMakeLists.txt:15-18` | `USE_HERMES OFF` | 编译时切换引擎 |
| `RNOHAppNapiBridge.cpp:341-351` | 条件编译代码 | 创建不同的 JSEngine |
| `RNOH/CMakeLists.txt:42-52` | 条件编译配置 | 包含不同的源文件 |
| `JSVMInstance.cpp` | JSVM 实现 | 运行时使用的引擎 |

---

## 🎯 总结

### 修改内容

✅ 修改 `CMakeLists.txt` 第 16 行: `set(USE_HERMES OFF)`

### 效果

- ❌ **不再使用**: Hermes JavaScript 引擎
- ✅ **现在使用**: JSVM (HarmonyOS 原生 JS 引擎)
- ✅ **支持功能**: `jsvmInitOptions` 配置生效
- ✅ **可用配置**: `--expose-gc`, `--max-old-space-size` 等

### 下一步

1. 清理构建缓存: `hvigor clean`
2. 重新编译: `hvigor assembleHap`
3. 重新安装应用
4. 查看日志验证: `hdc shell hilog | grep "Using.*Instance"`
5. 测试 `jsvmInitOptions` 是否生效

---

## 更新日志

- **2026-01-15**: 切换到 JSVM 引擎，启用 jsvmInitOptions 支持

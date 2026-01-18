# 从 `handleMutation` 开始：JS → UI 线程传递 mutations 的高性能低延迟方案

本文基于当前实现自 `MountingManagerCAPI::handleMutation` 向上追踪到 transaction 产生与跨线程投递路径，分析现有瓶颈并提出低延迟、高吞吐的 mutations 传递与执行方案。

## 1. 现状链路（从 `handleMutation` 往上）

### 1.1 `MountingManagerCAPI` 的处理顺序（UI/Main 线程）

在 `MountingManagerCAPI::didMount` 中：

1. 先把 mutations 转发给 ArkTS 架构的 `MountingManager`（用于 ArkTS 侧 UI 应用/同步）。
2. 再逐条 `handleMutation`，把 CAPI 组件对应的变更应用到 `ComponentInstance` 树。
3. 最后 `finalizeMutationUpdates`，对涉及的 `ComponentInstance` 做一次 `finalizeUpdates` 聚合提交。

代码位置：
- `packages/tester/harmony/react_native_openharmony/src/main/cpp/RNOH/MountingManagerCAPI.cpp:57`
- `packages/tester/harmony/react_native_openharmony/src/main/cpp/RNOH/MountingManagerCAPI.cpp:192`

### 1.2 JS 侧 transaction 进入 UI/Main 的方式

mutations 的“跨线程传递”并不是直接从 JS runtime 推给 UI，而是：

1. Fabric 在 commit 后由 `MountingCoordinator` 产生 `MountingTransaction`（包含 `ShadowViewMutationList`）。
2. `SchedulerDelegate::schedulerShouldRenderTransactions` / `performTransaction` 通过 `TelemetryController::pullTransaction` 拉取 transaction。
3. `SchedulerDelegate::performOnMainThread` 负责把 mount 的三个阶段投递到 MAIN：
   - `doMount(transaction.getMutations())`
   - `didMount(…)`（当前实现对 Create 做切片并投递多次）

代码位置：
- `packages/tester/harmony/react_native_openharmony/src/main/cpp/RNOH/SchedulerDelegate.h:95`
- `packages/tester/harmony/react_native_openharmony/src/main/cpp/RNOH/SchedulerDelegate.cpp:173`

## 2. 现有实现的性能瓶颈（延迟与抖动来源）

### 2.1 拷贝放大（Copy Amplification）

`SchedulerDelegate::performTransaction` 的 didMount 阶段存在多轮拷贝/重组：

- `auto allMutations = transaction.getMutations();` 这里会拷贝一个 `ShadowViewMutationList`（因为返回的是 `const&`，但这里用 `auto` 接收）。
- 再分别 push 到 `sliceableMutations` / `otherMutations`。
- 再把 `sliceableMutations` 分片构造成 `slicesOfMutations`（每片又是一个 list 拷贝）。
- 最后每个 slice 通过 lambda capture 再拷贝一次进入 `performOnMainThread`。

这些拷贝会带来：
- `ShadowViewMutation` 内部成员的拷贝（含 `shared_ptr` 引用计数抖动）。
- `vector/list` 扩容与内存分配。
- 额外 CPU cache miss，导致 tail latency 变差。

代码位置：
- `packages/tester/harmony/react_native_openharmony/src/main/cpp/RNOH/SchedulerDelegate.cpp:191`

额外的“隐藏拷贝”：
- `RNInstanceFactory` 给 `MountingManagerArkTS` 的 `TriggerUICallback` lambda 以 **按值**接收 `ShadowViewMutationList`，会造成一次额外拷贝。

代码位置：
- `packages/tester/harmony/react_native_openharmony/src/main/cpp/RNInstanceFactory.h:197`

### 2.2 投递放大（Dispatch Amplification）

Create 按 70 切片后，每片都 `runTask(MAIN, …)` 一次：
- 小任务数量多 → MAIN 线程任务队列拥塞、锁竞争、调度开销增加。
- 更容易引发“突发拥塞”，导致可见卡顿或输入响应延迟。

代码位置：
- `packages/tester/harmony/react_native_openharmony/src/main/cpp/RNOH/SchedulerDelegate.cpp:218`

### 2.3 ArkTS/NAPI 转换开销（GC 与对象创建）

ArkTS 路径会把每条 mutation 转成 NAPI object/array（`MutationsToNapiConverter::convert`），其开销主要是：
- 每条 mutation 多次创建 JS 对象与属性。
- 对 `rawProps`/`folly::dynamic` 的转换与序列化成本。
- 触发 ArkTS/JS 侧 GC 压力（延迟波动）。

代码位置：
- `packages/tester/harmony/react_native_openharmony/src/main/cpp/RNOH/MutationsToNapiConverter.cpp:21`

## 3. 目标与约束

目标（延迟优先）：
- 减少跨线程调度次数（从“每 slice 一个任务” → “每 transaction 一个 flush 任务”）。
- 把拷贝次数降到“每 transaction 1 次（必要时）”，并避免二次切片拷贝。
- UI/Main 线程能尽快开始处理（小延迟启动），同时避免一次性占满一帧（可控预算）。

约束（正确性）：
- 保持 mutations 原有顺序（同一 transaction 内严格顺序）。
- 不允许跨 transaction 乱序（同一 SurfaceId 需顺序）。
- `clearPreallocatedViews` 的调用时机不能被破坏（仍需在 transaction 收尾时执行）。

## 4. 方案 A：Queue + 单次 flush + UI 内按预算切片（推荐）

### 4.1 核心思想

把“切片与预算控制”从 `SchedulerDelegate`（生产者线程）移动到 UI/Main（消费者线程）内部：

- 生产者线程只做一次必要的数据封装（尽量 0/1 次拷贝）。
- 把 payload 入队，并保证 MAIN 线程最多只有一个 flush 任务在路上（避免投递风暴）。
- MAIN 线程 flush 时按预算（时间/条数）处理一部分，超预算就续投递下一次 flush，直到清空队列。

这样可以同时做到：
- 低延迟：transaction 到达 MAIN 后立刻开始处理，不必等很多 slice 排队。
- 高吞吐：减少任务数、减少拷贝、减少分配。

### 4.2 数据结构建议

定义 `TransactionPayload`（仅示意）：
- `SurfaceId surfaceId`
- `ShadowViewMutationList mutations`（或 `shared_ptr<…>` 指向持久化拷贝）
- `bool needsClearPreallocatedViews`
- 其它：telemetry 时间戳/marker 信息（可选）

队列：
- 单 producer 可用 SPSC ring buffer；若存在多来源 producer（保守），用 MPSC（或加锁队列 + 批量 drain）。

投递抑制：
- `std::atomic<bool> flushPosted`（CAS）保证 MAIN 线程同时最多只有一个 flush 在执行/排队。

### 4.3 线程流程（伪代码）

Producer（Scheduler/JS 侧）：

1. 构造 payload（尽量只拷贝一次 mutations）。
2. `queue.push(payload)`
3. `if (!flushPosted.exchange(true)) taskExecutor->runTask(MAIN, flush)`

Consumer（MAIN/UI 侧 flush）：

1. `flushPosted.store(false)`
2. while（预算未超 && queue 非空）：
   - 取出 payload
   - 对 payload.mutations 逐条执行（或分段执行）
   - 必要时 `reportMount` / `clearPreallocatedViews`
3. 如果 queue 仍非空：再次置 `flushPosted` 并续投递 flush

### 4.4 关键正确性点

- 生命周期：不要把 `transaction` 引用跨线程捕获；必须拷贝/持有 mutations 的独立所有权。
- 顺序：同一 SurfaceId 的 payload 入队需保持顺序（必要时每 surface 一个队列或在 payload 中携带 transaction number 做校验）。
- 收尾：`clearPreallocatedViews()` 最好在“一个 transaction 完整处理完毕”后执行一次（与现有语义对齐）。

## 5. 方案 B：关键事务同步路径（可选，延迟极低但可能阻塞 JS）

对少量“必须马上可见”的 UI 变更（如 Modal show/hide），允许走同步路径：
- Producer 线程使用 `runSyncTask(MAIN, …)` 直接让 MAIN 立刻处理关键 mutations。
- 需做白名单/阈值：例如仅允许小数量 mutations、仅特定组件/场景使用，否则会阻塞 JS 线程带来副作用。

该思路与 `DirectMountingManager` 的设计一致：其在 ShadowNode 创建阶段就通过同步 MAIN 任务创建 `ComponentInstance`，以跳过 Create mutations 的后续路径。

代码位置（Direct mounting 说明）：
- `packages/tester/harmony/react_native_openharmony/src/main/cpp/RNOH/DirectMountingManager.h:22`

## 6. ArkTS 侧配套（否则 MAIN 线程仍可能被 NAPI 转换拖慢）

### 6.1 立刻可做的 quick win

- 将 `RNInstanceFactory` 中 `TriggerUICallback` lambda 的参数从按值改为按引用（避免额外拷贝）。
  - 位置：`packages/tester/harmony/react_native_openharmony/src/main/cpp/RNInstanceFactory.h:197`

### 6.2 中长期：二进制化 mutations 协议

把“mutations → JS object graph”的路径改为“mutations → ArrayBuffer（二进制编码）”：
- C++ 侧构造一个 `ArrayBuffer`/`TypedArray`（或 N-API external buffer），写入紧凑结构体数组（type/tag/parentTag/index/layout/flags…）。
- ArkTS 侧按固定 schema 解码并直接 apply，避免大量对象创建与属性 set。

收益：
- 显著降低 GC 压力与对象创建成本。
- tail latency 更稳定（抖动更小）。

## 7. 建议的实施顺序（分阶段）

1. Quick wins：去掉不必要的按值拷贝（例如 `RNInstanceFactory` 的 mutations 参数）。
2. 主线落地：引入“队列 + 单次 flush + UI 内预算切片”，替换 `SchedulerDelegate` 的“多 slice 多投递”。
3. 深度优化：ArkTS 侧 mutations 二进制协议，逐步替换 `MutationsToNapiConverter` 的对象构造路径。

## 8. 相关文件索引

- `packages/tester/harmony/react_native_openharmony/src/main/cpp/RNOH/MountingManagerCAPI.cpp`
- `packages/tester/harmony/react_native_openharmony/src/main/cpp/RNOH/SchedulerDelegate.cpp`
- `packages/tester/harmony/react_native_openharmony/src/main/cpp/RNOH/SchedulerDelegate.h`
- `packages/tester/harmony/react_native_openharmony/src/main/cpp/RNOH/MutationsToNapiConverter.cpp`
- `packages/tester/harmony/react_native_openharmony/src/main/cpp/RNInstanceFactory.h`

## RNOH 中 libuv 使用方式与 handle 失效条件分析

### 1. 背景：RNOH 中 libuv 的角色

RNOH 在鸿蒙适配层通过 **TaskExecutor → EventLoopTaskRunner → NapiTaskRunner** 使用 libuv 来做跨线程任务调度：

- **uv_loop_t**
  - 对于 JS 线程：通过 NAPI 拿到 JS runtime 自带的 libuv loop：
    - [NapiTaskRunner::getLoop](file:///Users/jackpan/Proj/Code/RN77DirectBinding/packages/tester/harmony/react_native_openharmony/src/main/cpp/RNOH/TaskExecutor/NapiTaskRunner.cpp#L64-L67)
      ```cpp
      uv_loop_t* NapiTaskRunner::getLoop(napi_env env) const {
        uv_loop_t* loop = nullptr;
        napi_get_uv_event_loop(env, &loop);
        return loop;
      }
      ```
  - 对于其他线程（如 worker）：可以使用自建的 [uv::EventLoop](file:///Users/jackpan/Proj/Code/RN77DirectBinding/packages/tester/harmony/react_native_openharmony/src/main/cpp/RNOH/TaskExecutor/uv/EventLoop.cpp#L13-L32)，内部调用 `uv_loop_init` / `uv_run`。

- **TaskExecutor**（统一调度入口）
  - 构造时为 MAIN 线程创建 NapiTaskRunner，为 JS 线程创建 ThreadTaskRunner：
    - [TaskExecutor::TaskExecutor](file:///Users/jackpan/Proj/Code/RN77DirectBinding/packages/tester/harmony/react_native_openharmony/src/main/cpp/RNOH/TaskExecutor/TaskExecutor.cpp#L19-L32)
      ```cpp
      auto mainTaskRunner = std::make_shared<NapiTaskRunner>("RNOH_MAIN", mainEnv);
      auto jsTaskRunner   = std::make_shared<ThreadTaskRunner>("RNOH_JS");
      m_taskRunners = { mainTaskRunner, jsTaskRunner, nullptr, std::move(workerTaskRunner) };
      ```
  - 对外提供 `runTask / runSyncTask / runDelayedTask` 等 API，内部会路由到对应的 TaskRunner，并最终通过 libuv 实现异步回调。

- **EventLoopTaskRunner**（libuv 封装的核心）
  - 构造时接收一个 `uv_loop_t*`，并创建 `uv::Async` 作为唤醒器：
    - [EventLoopTaskRunner::EventLoopTaskRunner](file:///Users/jackpan/Proj/Code/RN77DirectBinding/packages/tester/harmony/react_native_openharmony/src/main/cpp/RNOH/TaskExecutor/EventLoopTaskRunner.cpp#L15-L23)
      ```cpp
      EventLoopTaskRunner::EventLoopTaskRunner(std::string name,
                                               uv_loop_t* loop,
                                               ExceptionHandler exceptionHandler)
          : m_name(name),
            m_loop(loop),
            m_asyncHandle(std::make_unique<uv::Async>(m_loop, [this] { this->executeTask(); })),
            m_exceptionHandler(std::move(exceptionHandler)) {}
      ```
  - `runAsyncTask` 会把任务塞进队列，然后调用 `m_asyncHandle->send()`：
      ```cpp
      void EventLoopTaskRunner::runAsyncTask(Task&& task) {
        {
          std::lock_guard<std::mutex> lock(m_mutex);
          m_asyncTaskQueue.push(std::move(task));
          m_asyncHandle->send();  // → uv_async_send
        }
      }
      ```

- **uv::Async 封装**
  - [uv::Async](file:///Users/jackpan/Proj/Code/RN77DirectBinding/packages/tester/harmony/react_native_openharmony/src/main/cpp/RNOH/TaskExecutor/uv/Async.cpp)
    ```cpp
    Async::Async(uv_loop_t* loop, Callback callback)
        : m_handle(new uv_async_t), m_callback(std::move(callback)) {
      m_handle->data = this;
      uv_async_init(loop, m_handle, [](uv_async_t* handle) {
        auto asyncHandle = static_cast<Async*>(handle->data);
        asyncHandle->m_callback();  // → EventLoopTaskRunner::executeTask()
      });
    }

    Async::~Async() noexcept {
      uv_close(reinterpret_cast<uv_handle_t*>(m_handle), [](uv_handle_t* handle) {
        delete reinterpret_cast<uv_async_t*>(handle);
      });
    }

    void Async::send() {
      uv_async_send(m_handle);
    }
    ```

**小结**：在 RNOH 中，libuv 的 async handle 被嵌在 `EventLoopTaskRunner` 内，用来唤醒 `uv_loop` 所在的线程，执行 `executeTask()` 从队列中取出一个任务并执行。

---

### 2. EventLoopTaskRunner 的清理逻辑与 handle 失效点

`EventLoopTaskRunner` 提供了一个关键方法 `cleanup()`，用于在析构前正确关闭 libuv handle、清空任务队列：

- [EventLoopTaskRunner::cleanup](file:///Users/jackpan/Proj/Code/RN77DirectBinding/packages/tester/harmony/react_native_openharmony/src/main/cpp/RNOH/TaskExecutor/EventLoopTaskRunner.cpp#L153-L168)

```cpp
void EventLoopTaskRunner::cleanup() {
  if (cleanedUp) {
    return;
  }
  runSyncTask([this] {
    std::lock_guard<std::mutex> queueLock(m_mutex);
    m_running = false;
    m_asyncHandle.reset();  // ⚠ 这里触发 uv::Async 析构 → uv_close(m_handle)
    RNOH_ASSERT_MSG(
        m_syncTaskQueue.empty(),
        "Task runner was destroyed while there were pending sync tasks");
    m_asyncTaskQueue = {};
    m_timerByTaskId.clear();
  });
  cleanedUp = true;
}
```

关键点：

1. `cleanup()` 通过 `runSyncTask` 确保**清理逻辑在对应 loop 的线程上执行**（即 `uv_run` 所在线程）。
2. 清理内部把 `m_running` 置为 `false`，并调用 `m_asyncHandle.reset()`：
   - `reset()` 会触发 `uv::Async` 的析构；
   - 析构中调用 `uv_close(m_handle, ...)`，libuv handle 进入 closing → closed 状态，之后不再有效。
3. `cleanedUp` 置为 true，后续如果误再调用 `cleanup()` 会直接返回。

`NapiTaskRunner`（用于 MAIN/JS 环境）在析构时必须先调用 `cleanup()`：

```cpp
NapiTaskRunner::~NapiTaskRunner() {
  DLOG(INFO) << "NapiTaskRunner(" << m_name << ")::~NapiTaskRunner()";
  cleanup();
}
```

这意味着：

- **在 `cleanup()` 之前**：
  - `m_asyncHandle` 持有一个有效的 `uv_async_t`；
  - 任何 `runAsyncTask` / `runSyncTask` 最终都会触发 `uv_async_send`，并在 loop 下一轮调度中执行 `executeTask()`。

- **在 `cleanup()` 执行之后**：
  - `m_asyncHandle` 已经 `reset()`，底层 `uv_async_t` 已被 `uv_close`；
  - 即便你还保留着指向这个 TaskRunner 的 smart_ptr，再调用 `runAsyncTask`，`m_asyncHandle` 也已经是空的；
  - 更底层来看，即便你还握着旧的 `uv_async_t*` 去 `uv_async_send`，该 handle 也已关闭，不会再有合法的回调行为。

因此，从 RNOH 的封装语义来看：

> **一旦 `EventLoopTaskRunner::cleanup()` 被调用，对应的 libuv async handle 就“正式失效”，不应该再有任何 send/调度依赖它。**

---

### 3. RNInstance 生命周期与 TaskExecutor / libuv 的关系

在 RNInstance 侧，libuv 并不是直接暴露出来，而是通过 `TaskExecutor` 使用：

- `RNInstanceInternal` 持有 `TaskExecutor::Shared m_taskExecutor`：
  - [RNInstanceInternal.h#L224-L226](file:///Users/jackpan/Proj/Code/RN77DirectBinding/packages/tester/harmony/react_native_openharmony/src/main/cpp/RNOH/RNInstanceInternal.h#L224-L226)
  - 所有“在 MAIN 线程 / JS 线程执行任务”的需求，都会通过 `m_taskExecutor->runTask(...)` 或 `runSyncTask(...)` 实现。

- `TaskExecutor` 构造时创建 **NapiTaskRunner（MAIN）** 和 **ThreadTaskRunner（JS）**：

  ```cpp
  TaskExecutor::TaskExecutor(napi_env mainEnv,
                            std::unique_ptr<AbstractTaskRunner> workerTaskRunner) {
    auto mainTaskRunner = std::make_shared<NapiTaskRunner>("RNOH_MAIN", mainEnv);
    auto jsTaskRunner   = std::make_shared<ThreadTaskRunner>("RNOH_JS");
    m_taskRunners = { mainTaskRunner, jsTaskRunner, nullptr, std::move(workerTaskRunner) };
  }
  ```

- `TaskExecutor` 析构时的策略：

  ```cpp
  TaskExecutor::~TaskExecutor() noexcept {
    DLOG(INFO) << "TaskExecutor::~TaskExecutor()";
    std::thread cleanupThread(
        [](std::array<AbstractTaskRunner::Shared, 4> taskRunners) {},
        std::move(m_taskRunners));
    cleanupThread.detach();
  }
  ```

  这里通过起一个后台线程来“托管”这些 TaskRunner 的生命周期（lambda 虽然为空，但 captured 的 `taskRunners` 会在这个线程中析构）。

  - 当 `NapiTaskRunner` 在这个后台线程中析构时，会调用 `cleanup()`；
  - `cleanup()` 需要依赖 libuv 的 `runSyncTask`（通过 `uv_async_send`）在对应 loop 线程执行真正的清理；
  - 如果此时 JS runtime 的 uv loop 已经停止（例如 RNInstance 退出流程中 JS 侧先停机），那么这一步就可能“发了 send 但没有真正调度任务”。

这也解释了你观测到的现象：

> 在 RNInstance 析构阶段，libuv 的 send 调用后，常无法拉起 libuv 的 task。

原因往往是：

1. RNInstance 的销毁顺序里，JS runtime / NAPI 环境已经先释放或停止 uv loop；
2. 随后 C++ 侧的 `TaskExecutor` / `NapiTaskRunner` 在析构里尝试通过 `runSyncTask` 做“最后的清理”，内部调用 `uv_async_send`；
3. 但此时 loop 已经不再进入 `uv_run` 的下一个迭代，所以 async 回调永远不会执行，看起来就像“send 不生效”。

---

### 4. libuv 层面：send 何时不再触发任务调度

脱离 RNOH 封装，从 libuv 本身来看，`uv_async_send` 可能“看起来失效”的典型情况包括：

1. **对应的 uv_async_t handle 已经 `uv_close` 过**
   - `uv_close` 之后 handle 进入 closing → closed 状态；
   - 再调用 `uv_async_send` 是未定义行为，正常情况下不会再收到回调。
   - 在 RNOH 中，这恰好对应 `m_asyncHandle.reset()` 导致的 `uv::Async` 析构。

2. **`uv_loop_t` 已经停止或销毁**
   - 如果 loop 不再被 `uv_run(loop, mode)` 驱动，即使 `uv_async_send` 返回 0，其效果也只是“设置了标志”，但**没有事件循环来消费它**。
   - 在 node/NAPI 场景下，一旦 JS runtime 进入销毁流程，这种情况就很常见。

3. **长时间的同步阻塞**
   - 如果 loop 线程正在执行一段长时间的同步代码（无论是 JS 还是 C++），在这段时间内 send 发出的信号会被延迟，直到 loop 返回到事件分发阶段。
   - 从调用方看，就会感觉 send 之后“很久才调度”。

4. **多次 send 被合并（coalescing）**
   - libuv 对同一个 async handle 的多次 `uv_async_send` 可能只触发一次回调；
   - RNOH 通过在 `executeTask()` 尾部检查队列是否为空，不为空则再次 `send()`，来主动拉完队列，而不是依赖“send 次数 == 回调次数”。

---

### 5. 对 RNInstance 析构阶段的实践建议

结合以上分析，针对“RNInstance 析构时 send 不生效”的问题，有几个实践建议：

1. **尽量避免在 RNInstance 析构末期再依赖 TaskExecutor/uv 调度**
   - 当开始调用 `RNInstanceInternal::markSelfAboutToDestroyed()` 或 ArkTS 侧已经开始释放对应对象时，应视为“事件循环随时可能停机”的信号。
   - 在这个阶段应尽量避免：
     - `m_taskExecutor->runAsyncTask(TaskThread::MAIN, ...)`
     - `m_taskExecutor->runSyncTask(TaskThread::MAIN, ...)`
   - 这些逻辑如有必要，建议前移到生命周期更早的“关闭阶段”（如 surface 停止、业务层 onDestroy 回调）执行。

2. **与 JS runtime 的销毁顺序保持一致**
   - 确保 `TaskExecutor` / `NapiTaskRunner` 的 cleanup 不依赖一个已经停止的 uv loop：
     - 理想顺序：
       1. 业务层停止 RN 页面 → 通知 RNInstance 做清理（还在运行状态）；
       2. RNInstance/TaskExecutor 完成所有必要的调度工作；
       3. JS runtime / NAPI env 进入销毁流程（停止 uv loop）。

3. **调试时可以埋点确认 send / 回调 时序**
   - 在 `uv::Async::send()` 上加日志：
     - 打印 `uv_async_send` 返回值；
   - 在 `NapiTaskRunner::executeTask()` 入口加日志：
     - 观察在析构阶段是否还会被调用。
   - 在 JS runtime 停机与 RNInstance 析构两个阶段之间加 marker，以确认哪个先发生。

---

### 6. 总结

- **在 RNOH 中，libuv handle 的正式失效点是 `EventLoopTaskRunner::cleanup()` 调用完成**：
  - `m_running = false`，`m_asyncHandle.reset()` → `uv_close(m_handle)`；
  - 之后不应再有依赖该 TaskRunner 的 `send` / 调度行为。
- **在 RNInstance 析构阶段 send 不生效，多数是因为 JS runtime 的 uv loop 已经不再运行**：
  - 即使 `uv_async_send` 返回成功，loop 已经不再进入事件处理阶段，回调自然不会触发。
- 要可靠地利用 libuv 做调度，关键在于：
  - 在 RNInstance 生命周期的“活跃期”完成所有依赖调度的清理任务；
  - 避免在 JS loop 已经停机之后再去调用基于 libuv 的 TaskExecutor 接口。

/**
 * Copyright (c) 2024 Huawei Technologies Co., Ltd.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include "DirectNodeManager.h"
#include <cxxreact/SystraceSection.h>
#include <glog/logging.h>
#include <react/renderer/components/view/ViewProps.h>
#include "DirectNodeLayoutHelper.h"

namespace rnoh {

DirectNodeManager::DirectNodeManager(
    ComponentInstanceFactory::Shared factory,
    ComponentInstanceRegistry::Shared registry,
    TaskExecutor::Shared taskExecutor,
    DisplayMetricsManager::Shared displayMetricsManager,
    UITicker::Shared uiTicker)
    : m_opQueue(std::make_shared<DirectNodeOpQueue>()),
      m_factory(std::move(factory)),
      m_registry(std::move(registry)),
      m_taskExecutor(std::move(taskExecutor)),
      m_displayMetricsManager(std::move(displayMetricsManager)),
      m_uiTicker(std::move(uiTicker)) {
  // 🔥 Direct Binding 状态日志
  DLOG(INFO) << "[DirectBinding] DirectNodeManager created, enabled="
            << (m_enabled ? "TRUE" : "FALSE");
}

DirectNodeManager::~DirectNodeManager() {
  // 停止异步处理
  stopAsyncProcessing();
}

// ========== 异步预创建实现（v3.11）==========

void DirectNodeManager::pushCreate(
    facebook::react::Tag tag,
    facebook::react::SurfaceId surfaceId,
    const std::string& componentName,
    facebook::react::ComponentHandle componentHandle,
    facebook::react::Props::Shared props,
    facebook::react::State::Shared state,
    facebook::react::SharedEventEmitter eventEmitter) {
  // 将操作入队
  m_opQueue->pushCreate(
      tag,
      surfaceId,
      componentName,
      componentHandle,
      std::move(props),
      std::move(state),
      std::move(eventEmitter));

  // 🔥 关键优化：启动异步处理
  // 当第一个 CREATE 操作入队时，订阅 UITicker
  // UITicker 会在主线程的帧间空闲时间消费队列中的 CREATE 操作
  startAsyncProcessing();
}

void DirectNodeManager::startAsyncProcessing() {
  // 防止重复订阅
  if (m_isProcessing.exchange(true)) {
    return;
  }

  if (!m_uiTicker) {
    m_isProcessing = false;
    return;
  }

  std::lock_guard<std::mutex> lock(m_uiTickerMutex);
  if (m_unsubscribeUITicker != nullptr) {
    m_isProcessing = false;
    return;
  }

  DLOG(INFO) << "DirectNodeManager: Starting async processing via UITicker";

  m_unsubscribeUITicker =
      m_uiTicker->subscribe([weakSelf = weak_from_this(),
                             weakTaskExecutor = std::weak_ptr<TaskExecutor>(
                                 m_taskExecutor)](auto recentVSyncTimestamp) {
        auto taskExecutor = weakTaskExecutor.lock();
        if (taskExecutor == nullptr) {
          return;
        }
        // 在主线程执行
        taskExecutor->runTask(
            TaskThread::MAIN, [weakSelf, recentVSyncTimestamp] {
              auto self = weakSelf.lock();
              if (self == nullptr) {
                return;
              }
              self->onUITick(recentVSyncTimestamp);
            });
      });
}

void DirectNodeManager::stopAsyncProcessing() {
  std::lock_guard<std::mutex> lock(m_uiTickerMutex);
  if (m_unsubscribeUITicker != nullptr) {
    m_unsubscribeUITicker();
    m_unsubscribeUITicker = nullptr;
  }
  m_isProcessing = false;
}

void DirectNodeManager::onUITick(UITicker::Timestamp recentVSyncTimestamp) {
  facebook::react::SystraceSection s("DirectNodeManager::onUITick");

  // 检查队列是否还有 CREATE 操作
  if (!m_opQueue->hasCreateOperations()) {
    // 没有更多 CREATE 操作，停止异步处理
    stopAsyncProcessing();

    int asyncCreated = m_asyncCreatedCount.exchange(0);
    if (asyncCreated > 0) {
      DLOG(INFO) << "DirectNodeManager: Async created " << asyncCreated
                 << " components before flush";
    }
    return;
  }

  int processedThisTick = 0;

  // 🔥 v3.14 优化：移除固定 BATCH_SIZE 限制，完全由帧时间控制
  // 持续处理直到帧时间不足或队列为空
  while (true) {
    // 检查是否应该暂停（帧时间不足）
    if (shouldPauseToAvoidBlockingMainThread(recentVSyncTimestamp)) {
      break;
    }

    // 批量取出操作（每次取 BATCH_SIZE 个，减少锁竞争）
    auto batch = m_opQueue->popFrontCreateBatch(BATCH_SIZE);
    if (batch.empty()) {
      break; // 队列已空
    }

    // 处理本批次操作
    size_t i = 0;
    for (i = 0; i < batch.size(); ++i) {
      // 每处理几个节点后检查一次帧时间（避免过度检查的开销）
      if (i > 0 && (i % 10 == 0)) {
        if (shouldPauseToAvoidBlockingMainThread(recentVSyncTimestamp)) {
          // 将未处理的操作放回队列头部
          std::vector<DirectNodeOp> remaining(batch.begin() + i, batch.end());
          m_opQueue->pushBackCreateBatch(remaining);
          goto exit_loop; // 跳出外层循环
        }
      }

      // 🔥 使用轻量创建（不做布局计算，延迟到 flush 阶段）
      if (createNodeLightweight(batch[i])) {
        // 将操作加入待布局队列
        std::lock_guard<std::mutex> lock(m_pendingLayoutMutex);
        m_pendingLayoutOps.push_back(batch[i]);
      }

      processedThisTick++;
      m_asyncCreatedCount++;
    }
  }

exit_loop:
  // 记录帧使用情况并更新动态帧预算
  recordFrameUsage(recentVSyncTimestamp);
  updateAdaptiveFrameBudget();

  if (processedThisTick > 0) {
    DLOG(INFO) << "DirectNodeManager::onUITick: Created " << processedThisTick
               << " components this tick (unlimited mode)";
  }
}

bool DirectNodeManager::shouldPauseToAvoidBlockingMainThread(
    UITicker::Timestamp recentVSyncTimestamp) {
  // 动态 VSync × 80% 预算：占用 VSync 周期的 80%，留 20% 给渲染/合成
  auto now = std::chrono::steady_clock::now();
  auto timeUsed = now - recentVSyncTimestamp;

  // 从 UITicker 获取实际 VSync 周期
  std::chrono::nanoseconds frameDuration;
  auto maybePeriodNs = m_uiTicker->getPeriodNs();
  if (maybePeriodNs.has_value()) {
    frameDuration = std::chrono::nanoseconds(maybePeriodNs.value());
  } else {
    // 降级：假设 60 FPS
    frameDuration = std::chrono::nanoseconds(1000000000 / 60);
  }

  // 预创建预算 = VSync 周期 × 80%
  auto budgetNs = static_cast<int64_t>(
      frameDuration.count() * PRECREATE_BUDGET_RATIO);
  auto targetTime = std::chrono::nanoseconds(budgetNs);

  return timeUsed >= targetTime;
}

void DirectNodeManager::recordFrameUsage(
    UITicker::Timestamp recentVSyncTimestamp) {
  // 🔥 从 UITicker 获取实际的 VSync 周期
  std::chrono::nanoseconds FRAME_DURATION;
  auto maybePeriodNs = m_uiTicker->getPeriodNs();

  if (maybePeriodNs.has_value()) {
    FRAME_DURATION = std::chrono::nanoseconds(maybePeriodNs.value());
  } else {
    // 降级方案：假设 60 FPS
    FRAME_DURATION = std::chrono::nanoseconds(1000000000 / 60);
  }

  auto timeUsed = std::chrono::steady_clock::now() - recentVSyncTimestamp;
  float usageRatio =
      static_cast<float>(timeUsed.count()) / FRAME_DURATION.count();

  std::lock_guard<std::mutex> lock(m_frameBudgetMutex);

  // 记录最近的帧使用率（保持固定大小的历史记录）
  m_recentFrameUsage.push_back(usageRatio);
  if (m_recentFrameUsage.size() > FRAME_USAGE_HISTORY_SIZE) {
    m_recentFrameUsage.pop_front();
  }
}

void DirectNodeManager::updateAdaptiveFrameBudget() {
  std::lock_guard<std::mutex> lock(m_frameBudgetMutex);

  // 需要至少3帧的数据才能进行调整
  if (m_recentFrameUsage.size() < 3) {
    return;
  }

  // 计算平均帧使用率
  float avgUsage = 0.0f;
  for (float usage : m_recentFrameUsage) {
    avgUsage += usage;
  }
  avgUsage /= m_recentFrameUsage.size();

  // 🔥 v3.18 优化：由于使用固定 4ms 预算，此动态调整主要用于监控
  // 如果整体帧时间压力大，可以通过日志提醒
  if (avgUsage > 0.95f) {
    DLOG(WARNING) << "DirectNodeManager: Frame pressure detected! Avg usage: "
                  << (avgUsage * 100) << "%, consider reducing workload";
  } else if (avgUsage < 0.5f) {
    DLOG(INFO) << "DirectNodeManager: Frame usage low (" << (avgUsage * 100)
               << "%), 4ms budget is sufficient";
  }
}

void DirectNodeManager::scheduleFlush(facebook::react::SurfaceId surfaceId) {
  // 🔥 合并优化：如果已有 flush 在排队，跳过重复调度
  // 动画期间 JS 每帧都调 scheduleFlush，但只需一次 flush 处理所有积累的操作
  bool expected = false;
  if (!m_flushScheduled.compare_exchange_strong(
          expected, true, std::memory_order_acq_rel)) {
    return; // 已有 flush 在排队，本次操作会被那次 flush 一并处理
  }

  auto weakSelf = weak_from_this();

  m_taskExecutor->runTask(TaskThread::MAIN, [weakSelf, surfaceId]() {
    if (auto self = weakSelf.lock()) {
      // 先重置标记，允许 flush 期间新产生的操作触发下一次调度
      self->m_flushScheduled.store(false, std::memory_order_release);
      facebook::react::SystraceSection s(
          "DirectNodeManager::scheduledFlush", "surfaceId", surfaceId);
      self->flushOperations();
    }
  });
}

float DirectNodeManager::getPointScaleFactor() const {
  // 🔥 缓存优化：scale 在设备运行期间不会变化，只需查询一次
  if (m_cachedScaleFactor > 0.0f) {
    return m_cachedScaleFactor;
  }

  if (m_displayMetricsManager) {
    try {
      auto displayMetrics = m_displayMetricsManager->getDisplayMetrics();
      float scale = displayMetrics.windowPhysicalPixels.scale;

      DLOG(INFO) << "[DirectBinding Scale] getPointScaleFactor: raw scale="
                << scale << " (first query, will be cached)";

      if (scale > 0 && scale <= 10.0f) {
        m_cachedScaleFactor = scale;
        return scale;
      } else if (scale > 10.0f) {
        DLOG(WARNING)
            << "DirectNodeManager::getPointScaleFactor: scale value seems too large ("
            << scale << "), might be densityDPI. Using default 3.5";
        m_cachedScaleFactor = 3.5f;
        return 3.5f;
      }
    } catch (const std::exception& e) {
      DLOG(ERROR) << "[DirectBinding Scale] exception: " << e.what();
    }
  } else {
    DLOG(WARNING) << "[DirectBinding Scale] m_displayMetricsManager is null";
  }

  // 降级方案：使用默认估算值（不缓存，以便下次重试）
  const float defaultScale = 1.0f;
  DLOG(INFO) << "[DirectBinding Scale] using default scale=" << defaultScale;
  return defaultScale;
}

float DirectNodeManager::getScreenWidth() const {
  if (m_displayMetricsManager) {
    try {
      auto displayMetrics = m_displayMetricsManager->getDisplayMetrics();
      float width = displayMetrics.windowPhysicalPixels.width;
      float scale = displayMetrics.windowPhysicalPixels.scale;
      if (width > 0 && scale > 0) {
        // 防护：如果 scale 异常大，使用默认值
        float safeScale = (scale <= 10.0f) ? scale : 3.5f;
        // 转换为逻辑像素 (vp)
        return width / safeScale;
      }
    } catch (const std::exception& e) {
      // 静默处理获取失败的情况
    }
  }

  // 返回 0 表示未知，调用方应该使用其他方式获取
  return 0.0f;
}

float DirectNodeManager::getScreenHeight() const {
  if (m_displayMetricsManager) {
    try {
      auto displayMetrics = m_displayMetricsManager->getDisplayMetrics();
      float height = displayMetrics.windowPhysicalPixels.height;
      float scale = displayMetrics.windowPhysicalPixels.scale;
      if (height > 0 && scale > 0) {
        // 防护：如果 scale 异常大，使用默认值
        float safeScale = (scale <= 10.0f) ? scale : 3.5f;
        // 转换为逻辑像素 (vp)
        return height / safeScale;
      }
    } catch (const std::exception& e) {
      // 静默处理获取失败的情况
    }
  }

  // 返回 0 表示未知，调用方应该使用其他方式获取
  return 0.0f;
}

void DirectNodeManager::flushOperations() {
  facebook::react::SystraceSection s("DirectNodeManager::flushOperations");

  DLOG(INFO) << "[MeasureBoundary] flushOperations ENTER, thread="
            << (m_taskExecutor->isOnTaskThread(TaskThread::MAIN) ? "MAIN" : "NOT_MAIN");

  // 确保在主线程执行
  if (!m_taskExecutor->isOnTaskThread(TaskThread::MAIN)) {
    DLOG(ERROR)
        << "DirectNodeManager::flushOperations must be called on main thread";
    return;
  }

  // 停止异步处理（如果还在运行）
  stopAsyncProcessing();

  // 获取异步创建的统计数据
  int asyncCreated = m_asyncCreatedCount.exchange(0);

  // 🔥 先处理待布局队列（预创建节点的延迟布局）
  std::vector<DirectNodeOp> pendingLayouts;
  {
    std::lock_guard<std::mutex> lock(m_pendingLayoutMutex);
    pendingLayouts = std::move(m_pendingLayoutOps);
    m_pendingLayoutOps.clear();
  }

  // 对预创建的节点执行布局计算
  for (const auto& op : pendingLayouts) {
    applyLayoutToNode(op);
  }

  auto operations = m_opQueue->flush();

  // 🔥 去重优化：对同一 tag 的多个 UPDATE_PROPS，只保留最后一个
  // 动画期间 JS 层以 60fps 产生 prop 更新，但 UI 层以 ~30fps 消费，
  // 导致队列中积累同一 tag 的多个 UPDATE_PROPS，只有最后一个有效。
  std::unordered_map<facebook::react::Tag, size_t> lastUpdatePropsIndex;
  int dedupSkipped = 0;
  int remainingCreates = 0;
  for (size_t i = 0; i < operations.size(); i++) {
    const auto opType = operations[i].type;
    if (opType == DirectNodeOpType::UPDATE_PROPS) {
      lastUpdatePropsIndex[operations[i].tag] = i;
    } else if (opType == DirectNodeOpType::CREATE) {
      remainingCreates++;
    }
  }

  if (asyncCreated > 0 || remainingCreates > 0) {
    DLOG(INFO) << "DirectNodeManager::flushOperations: "
              << "asyncCreated=" << asyncCreated
              << ", pendingLayouts=" << pendingLayouts.size()
              << ", remainingCreates=" << remainingCreates << ", hitRate="
              << (asyncCreated > 0
                      ? (asyncCreated * 100 / (asyncCreated + remainingCreates))
                      : 0)
              << "%";
  }

  for (size_t i = 0; i < operations.size(); i++) {
    const auto& op = operations[i];
    // 跳过非最后一个的 UPDATE_PROPS（会被后续同 tag 的更新覆盖）
    if (op.type == DirectNodeOpType::UPDATE_PROPS) {
      auto it = lastUpdatePropsIndex.find(op.tag);
      if (it != lastUpdatePropsIndex.end() && it->second != i) {
        dedupSkipped++;
        continue;
      }
    }
    handleOperation(op);
  }

  if (dedupSkipped > 0) {
    DLOG(INFO) << "[DirectNodeManager::flushOperations] dedup: skipped "
               << dedupSkipped << " redundant UPDATE_PROPS operations";
  }

  DLOG(INFO) << "[MeasureBoundary] flushOperations EXIT";
}

void DirectNodeManager::handleOperation(const DirectNodeOp& op) {
  switch (op.type) {
    case DirectNodeOpType::CREATE:
      DLOG(INFO) << "[DirectNodeManager::handleOperation] op=CREATE"
                 << ", componentName=" << op.componentName << ", tag=" << op.tag;
      createNode(op);
      break;
    case DirectNodeOpType::UPDATE_PROPS:
      DLOG(INFO) << "[DirectNodeManager::handleOperation] op=UPDATE_PROPS"
                 << ", tag=" << op.tag;
      updateProps(op);
      break;
    case DirectNodeOpType::UPDATE_STATE:
      DLOG(INFO) << "[DirectNodeManager::handleOperation] op=UPDATE_STATE"
                 << ", tag=" << op.tag;
      updateState(op);
      break;
    case DirectNodeOpType::APPEND_CHILD:
      DLOG(INFO) << "[DirectNodeManager::handleOperation] op=APPEND_CHILD"
                 << ", parentTag=" << op.parentTag << ", childTag=" << op.tag;
      appendChild(op);
      break;
    case DirectNodeOpType::INSERT_CHILD:
      DLOG(INFO) << "[DirectNodeManager::handleOperation] op=INSERT_CHILD"
                 << ", parentTag=" << op.parentTag << ", childTag=" << op.tag
                 << ", index=" << op.index;
      insertChild(op);
      break;
    case DirectNodeOpType::REMOVE_CHILD:
      DLOG(INFO) << "[DirectNodeManager::handleOperation] op=REMOVE_CHILD"
                 << ", parentTag=" << op.parentTag << ", childTag=" << op.tag;
      removeChild(op);
      break;
    case DirectNodeOpType::DELETE:
      DLOG(INFO) << "[DirectNodeManager::handleOperation] op=DELETE"
                 << ", tag=" << op.tag;
      deleteNode(op);
      break;
  }
}

// ========== createNode 辅助函数 ==========

void DirectNodeManager::applyPropsAndStateToInstance(
    ComponentInstance::Shared componentInstance,
    const DirectNodeOp& op) {
  // 🔥 优化：移除 logPropsInfo（ostringstream + dynamic_pointer_cast 开销）
  if (op.props) {
    componentInstance->setProps(op.props);
  }
  if (op.state) {
    componentInstance->setState(op.state);
  }
  if (op.eventEmitter) {
    componentInstance->setEventEmitter(op.eventEmitter);
  }
}

void DirectNodeManager::calculateAndApplyLayout(
    ComponentInstance::Shared componentInstance,
    const DirectNodeOp& op,
    const facebook::react::ViewProps& viewProps,
    bool isScrollView) {
  DLOG(INFO) << "[DirectBinding Layout] === START tag=" << op.tag
            << " component=" << op.componentName << " ===";

  const auto& yogaStyle = viewProps.yogaStyle;
  auto& arkNode = componentInstance->getLocalRootArkUINode();

  // ========== 第1步：分析尺寸来源 ==========
  // 检查 width 和 height 的定义方式
  auto widthDim = yogaStyle.dimension(facebook::yoga::Dimension::Width);
  auto heightDim = yogaStyle.dimension(facebook::yoga::Dimension::Height);

  bool hasExplicitWidth = widthDim.unit() == facebook::yoga::Unit::Point &&
      widthDim.value().isDefined() && widthDim.value().unwrap() > 0;
  bool hasExplicitHeight = heightDim.unit() == facebook::yoga::Unit::Point &&
      heightDim.value().isDefined() && heightDim.value().unwrap() > 0;
  // 检查定位类型
  bool isAbsolutePosition =
      (yogaStyle.positionType() == facebook::yoga::PositionType::Absolute);

  // ========== 第2步：根据尺寸来源选择布局策略 ==========
  // 🔥 优化：仅 Absolute + ExplicitSize 需显式设置，
  //    百分比/flex/auto 由 CustomNode onCustomMeasure 处理

  // 情况1：绝对定位
  if (isAbsolutePosition) {
    DLOG(INFO) << "[DirectBinding Layout] tag=" << op.tag
              << " -> BRANCH: Absolute Position";

    // 计算布局
    facebook::react::Size parentSize = {0, 0};
    auto rootInstance = m_registry->findByTag(op.surfaceId);
    if (rootInstance) {
      parentSize = rootInstance->getLayoutMetrics().frame.size;
      DLOG(INFO) << "[DirectBinding Layout] tag=" << op.tag
                << " | Got parentSize from rootInstance (surfaceId="
                << op.surfaceId << "): " << parentSize.width << "x"
                << parentSize.height;
    } else {
      DLOG(WARNING) << "[DirectBinding Layout] tag=" << op.tag
                   << " | rootInstance not found for surfaceId=" << op.surfaceId
                   << ", parentSize will be 0x0";
    }

    auto layoutMetrics =
        DirectNodeLayoutHelper::calculateLayoutMetrics(viewProps, parentSize);
    const float scaleFactor = getPointScaleFactor();

    // 设置 setLayout（触发 onLayoutChanged -> setLayoutRect）
    facebook::react::LayoutMetrics sizeMetrics = layoutMetrics;
    sizeMetrics.pointScaleFactor = scaleFactor;
    componentInstance->setLayout(sizeMetrics);

    DLOG(INFO) << "[DirectBinding Layout] tag=" << op.tag
              << " | Calling setLayout: size=" << layoutMetrics.frame.size.width
              << "x" << layoutMetrics.frame.size.height << ", origin=("
              << layoutMetrics.frame.origin.x << ","
              << layoutMetrics.frame.origin.y << ")";
  }
  // 情况2：有明确的固定尺寸 - 只设置尺寸，不设置位置
  // 注意：不能用 setLayoutRect，因为它会强制设置位置为 (0,0)
  // 这会覆盖父容器的 justifyContent/alignItems 居中效果
  // 同样，也不能调用 setLayout()，因为它内部会调用 onLayoutChanged ->
  // setLayoutRect
  else if (hasExplicitWidth && hasExplicitHeight) {
    DLOG(INFO) << "[DirectBinding Layout] tag=" << op.tag
              << " -> BRANCH: Explicit Size"
              << " (width=" << widthDim.value().unwrap()
              << ", height=" << heightDim.value().unwrap() << ")";

    float width = widthDim.value().unwrap();
    float height = heightDim.value().unwrap();

    // 只设置尺寸，让父容器的布局属性决定位置
    arkNode.setSize({width, height});
    // Update internal m_layoutMetrics so borderRadius/transform resolve
    // correctly (they depend on non-zero size). Cannot call setLayout()
    // because it triggers onLayoutChanged -> setLayoutRect -> position (0,0).
    componentInstance->updateLayoutMetricsSizeOnly(
        {width, height}, getPointScaleFactor());

    DLOG(INFO) << "[DirectBinding Layout] tag=" << op.tag
              << " setSize+updateMetrics: " << width << "x" << height;
  }
  // 情况3-5（百分比/flex/auto）：CustomNode 通过 onCustomMeasure 处理，跳过

  // ========== 第3步：应用通用布局属性 ==========
  // ScrollView 与 View 的差异处理：
  // - ScrollNode 不是 FlexNode，不能设置 flexDirection/alignItems 等容器属性
  // - ScrollView 的 padding 由 JS 层 contentContainerStyle（独立 View）处理
  // - ScrollNode 默认裁剪内容，不需要 setClip(false)
  try {
    // margin — 对 ScrollView 和 View 均适用
    DirectNodeLayoutHelper::applyMarginToNode(arkNode, viewProps);

    if (isScrollView) {
      // ScrollView 特殊处理：
      // 1. 跳过 padding — RN ScrollView 的 padding 由 JS contentContainer View 处理
      // 2. 跳过 flex 容器属性 — ScrollNode 不是 FlexNode
      // 3. flex 子项属性 — 保留（ScrollView 作为父容器的子节点）
      DirectNodeLayoutHelper::applyFlexItemPropertiesToNode(
          arkNode, viewProps);

      DLOG(INFO) << "[DirectBinding Layout] tag=" << op.tag
                << " ScrollView: applied margin + flexItem"
                << " (skipped padding/flexContainer/clip)";
    } else {
      // 🔥 跳过 applyPaddingToNode — CustomNode padding 由 Flex 算法处理
      // 🔥 跳过 applyFlexItemPropertiesToNode — isCustomNode=true 直接 early return
      DirectNodeLayoutHelper::applyFlexContainerPropertiesToNode(
          arkNode, viewProps, /*isCustomNode=*/true);

      if (viewProps.yogaStyle.overflow() != facebook::yoga::Overflow::Scroll) {
        arkNode.setClip(false);
      }
    }
  } catch (const std::exception& e) {
    DLOG(ERROR) << "[DirectBinding Layout] tag=" << op.tag
               << " EXCEPTION: " << e.what();
  }
}

// ========== createNode 主函数 ==========

void DirectNodeManager::createNode(const DirectNodeOp& op) {
  facebook::react::SystraceSection s(
      "DirectNodeManager::createNode", "componentName", op.componentName);

  // 检查是否已存在
  if (m_registry->findByTag(op.tag) != nullptr) {
    return;
  }

  // 直接创建 ComponentInstance
  auto componentInstance =
      m_factory->create(op.tag, op.componentHandle, op.componentName,
                        /*isDirectBinding=*/true);

  if (componentInstance == nullptr) {
    DLOG(ERROR) << "DirectNodeManager: failed to create ComponentInstance for "
               << op.componentName << ", tag=" << op.tag;
    return;
  }

  // 注册到 Registry
  m_registry->insert(componentInstance);

  // 设置属性和状态
  applyPropsAndStateToInstance(componentInstance, op);

  // O1+O2: 仅做一次 ViewProps cast，同时预计算 isScrollView
  if (op.props) {
    auto viewProps =
        std::dynamic_pointer_cast<const facebook::react::ViewProps>(op.props);
    if (viewProps) {
      bool isScrollView = (op.componentName == "ScrollView");
      calculateAndApplyLayout(componentInstance, op, *viewProps, isScrollView);
    }
  }

  // 完成创建
  componentInstance->finalizeUpdates();
}

// ========== 🔥 轻量创建优化（v3.13）==========

bool DirectNodeManager::createNodeLightweight(const DirectNodeOp& op) {
  facebook::react::SystraceSection s(
      "DirectNodeManager::createNodeLightweight",
      "componentName",
      op.componentName);

  // 检查是否已存在
  if (m_registry->findByTag(op.tag) != nullptr) {
    return false;
  }

  // 直接创建 ComponentInstance
  auto componentInstance =
      m_factory->create(op.tag, op.componentHandle, op.componentName,
                        /*isDirectBinding=*/true);

  if (componentInstance == nullptr) {
    DLOG(ERROR) << "DirectNodeManager: failed to create ComponentInstance for "
               << op.componentName << ", tag=" << op.tag;
    return false;
  }

  // 注册到 Registry
  m_registry->insert(componentInstance);

  // 🔥 P2 优化：预创建阶段仅做 factory->create + registry->insert
  // setProps/setState/setEventEmitter 推迟到 flush 阶段的 applyLayoutToNode，
  // 确保属性设置发生在父子关系建立之后，避免孤儿节点竞态问题。
  // 每个节点预创建耗时从 ~700μs 降低到 ~150μs

  return true;
}

void DirectNodeManager::applyLayoutToNode(const DirectNodeOp& op) {
  facebook::react::SystraceSection s(
      "DirectNodeManager::applyLayoutToNode", "tag", op.tag);

  auto componentInstance = m_registry->findByTag(op.tag);
  if (componentInstance == nullptr) {
    return;
  }

  // 🔥 P2: 预创建节点的 props/state/eventEmitter 在此统一设置
  // 此时已在 flush 阶段，父子关系即将或已经建立，避免孤儿节点竞态。
  applyPropsAndStateToInstance(componentInstance, op);

  // O1+O2: 仅做一次 ViewProps cast，同时预计算 isScrollView
  if (op.props) {
    auto viewProps =
        std::dynamic_pointer_cast<const facebook::react::ViewProps>(op.props);
    if (viewProps) {
      bool isScrollView = (op.componentName == "ScrollView");
      calculateAndApplyLayout(componentInstance, op, *viewProps, isScrollView);
    }
  }

  componentInstance->finalizeUpdates();
}

void DirectNodeManager::updateProps(const DirectNodeOp& op) {
  facebook::react::SystraceSection s(
      "DirectNodeManager::updateProps", "tag", op.tag);

  auto componentInstance = m_registry->findByTag(op.tag);
  if (componentInstance == nullptr) {
    DLOG(WARNING) << "[DirectNodeManager::updateProps] Component not found, tag="
                 << op.tag;
    return;
  }

  DLOG(INFO) << "[DirectNodeManager::updateProps] componentName="
             << componentInstance->getComponentName() << ", tag=" << op.tag;

  if (op.props) {
    // 保存旧的 Props 用于比较
    auto oldProps = componentInstance->getProps();

    // 更新 Props
    DLOG(INFO) << "[MeasureDiag] updateProps tag=" << op.tag
              << " name=" << componentInstance->getComponentName()
              << " BEGIN";
    componentInstance->setProps(op.props);
    DLOG(INFO) << "[MeasureDiag] updateProps tag=" << op.tag
              << " setProps DONE, starting layout apply";

    // 🔥 重新计算和应用布局（如果是 ViewProps）
    auto viewProps =
        std::dynamic_pointer_cast<const facebook::react::ViewProps>(op.props);
    if (viewProps) {
      // [Animation fast path] 动画场景子树隔离优化：
      // 如果只有非布局属性变化（opacity、transform、backgroundColor 等），
      // yogaStyle 不变 → 跳过昂贵的布局重计算。
      // 视觉属性已在 setProps() 中应用到 ArkUI 节点。
      auto oldViewProps =
          std::dynamic_pointer_cast<const facebook::react::ViewProps>(oldProps);
      if (oldViewProps && oldViewProps->yogaStyle == viewProps->yogaStyle) {
        DLOG(INFO) << "[MeasureDiag] tag=" << op.tag
                  << " non-layout props only, skipping layout recalculation";
        componentInstance->finalizeUpdates();
        return;
      }
      try {
        auto& arkNode = componentInstance->getLocalRootArkUINode();

        // 1. 重新应用布局属性
        bool isScrollView =
            (componentInstance->getComponentName() == "ScrollView");
        DLOG(INFO) << "[MeasureDiag] tag=" << op.tag << " applyMargin";
        DirectNodeLayoutHelper::applyMarginToNode(arkNode, *viewProps);

        if (isScrollView) {
          DLOG(INFO) << "[MeasureDiag] tag=" << op.tag
                    << " applyFlexItem(ScrollView)";
          DirectNodeLayoutHelper::applyFlexItemPropertiesToNode(
              arkNode, *viewProps);
        } else {
          DLOG(INFO) << "[MeasureDiag] tag=" << op.tag
                    << " applyFlexContainer(CustomNode)";
          // 🔥 跳过 applyPaddingToNode — CustomNode padding 由 Flex 算法处理
          // 🔥 跳过 applyFlexItemPropertiesToNode — isCustomNode=true 直接 early return
          DirectNodeLayoutHelper::applyFlexContainerPropertiesToNode(
              arkNode, *viewProps, /*isCustomNode=*/true);
        }

        // 2. 重新计算尺寸和位置
        facebook::react::Size parentSize = {0, 0};

        // 🔥 通过 parent 指针直接获取父容器尺寸（O(1)）
        auto parent = componentInstance->getParent().lock();
        if (parent) {
          parentSize = parent->getLayoutMetrics().frame.size;
        }

        auto layoutMetrics = DirectNodeLayoutHelper::calculateLayoutMetrics(
            *viewProps, parentSize);

        // 3. 检查是否是绝对定位
        auto& yogaStyle = viewProps->yogaStyle;
        bool isAbsolutePosition =
            (yogaStyle.positionType() ==
             facebook::yoga::PositionType::Absolute);

        if (isAbsolutePosition) {
          DLOG(INFO) << "[MeasureDiag] tag=" << op.tag
                    << " ABSOLUTE: setLayout+setSize+setOffset";
          const float realScaleFactor = getPointScaleFactor();

          facebook::react::LayoutMetrics sizeMetrics = layoutMetrics;
          sizeMetrics.frame.origin = {0, 0};
          sizeMetrics.pointScaleFactor = realScaleFactor;
          componentInstance->setLayout(sizeMetrics);

          arkNode.setSize(
              {.width = static_cast<float>(layoutMetrics.frame.size.width),
               .height = static_cast<float>(layoutMetrics.frame.size.height)});

          arkNode.setOffset(
              static_cast<float>(layoutMetrics.frame.origin.x),
              static_cast<float>(layoutMetrics.frame.origin.y));
        } else {
          // RELATIVE: 使用 setLayout → onLayoutChanged → setSize
          // 注意：setLayoutRect(NODE_LAYOUT_RECT) 与 FlexNode 的 Flex 引擎冲突：
          //   - Flex 引擎会在下一个 vsync 覆盖 LAYOUT_RECT 的尺寸
          //   - LAYOUT_RECT 的节点从 Flex 空间计算中退出，导致兄弟位置错误
          // 因此对 FlexNode 相对定位子节点，必须使用 setSize 路径
          DLOG(INFO) << "[MeasureDiag] tag=" << op.tag
                    << " RELATIVE: setLayout size=[" 
                    << layoutMetrics.frame.size.width << ","
                    << layoutMetrics.frame.size.height << "]";
          facebook::react::LayoutMetrics sizeOnlyMetrics;
          sizeOnlyMetrics.frame.origin = {0, 0};
          sizeOnlyMetrics.frame.size = layoutMetrics.frame.size;
          sizeOnlyMetrics.displayType = facebook::react::DisplayType::Flex;
          sizeOnlyMetrics.pointScaleFactor = getPointScaleFactor();
          componentInstance->setLayout(sizeOnlyMetrics);
        }
      } catch (const std::exception&) {
        // 静默处理布局更新失败
      }
    }

    componentInstance->finalizeUpdates();
  }
}

void DirectNodeManager::updateState(const DirectNodeOp& op) {
  facebook::react::SystraceSection s(
      "DirectNodeManager::updateState", "tag", op.tag);

  auto componentInstance = m_registry->findByTag(op.tag);
  if (componentInstance == nullptr) {
    DLOG(WARNING) << "[DirectNodeManager::updateState] Component not found, tag="
                 << op.tag;
    return;
  }

  DLOG(INFO) << "[DirectNodeManager::updateState] componentName="
             << componentInstance->getComponentName() << ", tag=" << op.tag;

  if (op.state) {
    componentInstance->setState(op.state);
    componentInstance->finalizeUpdates();
  }
}

void DirectNodeManager::appendChild(const DirectNodeOp& op) {
  facebook::react::SystraceSection s(
      "DirectNodeManager::appendChild",
      "parentTag",
      op.parentTag,
      "childTag",
      op.tag);

  auto parentInstance = m_registry->findByTag(op.parentTag);
  auto childInstance = m_registry->findByTag(op.tag);

  if (parentInstance == nullptr) {
    DLOG(WARNING)
        << "[DirectNodeManager::appendChild] Parent not found, parentTag="
        << op.parentTag;
    return;
  }
  if (childInstance == nullptr) {
    DLOG(WARNING)
        << "[DirectNodeManager::appendChild] Child not found, childTag="
        << op.tag;
    return;
  }

  // 🔥 打印父子组件信息
  DLOG(INFO) << "[DirectNodeManager::appendChild] parent="
            << parentInstance->getComponentName() << "(tag=" << op.parentTag
            << ")"
            << ", child=" << childInstance->getComponentName()
            << "(tag=" << op.tag << ")";

  // Skip if the child is already a child of this parent.
  // During re-renders, React clones ShadowNodes and rebuilds children via
  // appendChild calls. But the native ComponentInstance tree already has
  // these children from the initial render. Without this guard, children
  // get duplicated, corrupting layout and causing white-screen.
  auto& existingChildren = parentInstance->getChildren();
  for (const auto& existing : existingChildren) {
    if (existing.get() == childInstance.get()) {
      DLOG(INFO) << "[DirectNodeManager::appendChild] SKIPPED duplicate: child tag="
                << op.tag << " already in parent tag=" << op.parentTag;
      return;
    }
  }

  // 建立 ArkUI 父子关系
  parentInstance->insertChild(
      childInstance, parentInstance->getChildren().size());
  parentInstance->finalizeUpdates();

  // 🔥 新增：如果子节点使用了百分比尺寸，且在创建时父容器尺寸为
  // 0，现在重新计算布局
  auto parentSize = parentInstance->getLayoutMetrics().frame.size;
  if (parentSize.width > 0 && parentSize.height > 0) {
    // 检查子节点是否需要重新计算
    auto& childArkNode = childInstance->getLocalRootArkUINode();
    auto childLayoutMetrics = childInstance->getLayoutMetrics();

    // 如果子节点当前尺寸超过父容器，说明可能是异常默认值，需要重新计算
    bool needsRecalculation =
        (childLayoutMetrics.frame.size.width > parentSize.width ||
         childLayoutMetrics.frame.size.height > parentSize.height);

    if (needsRecalculation) {
      // 更新子节点的 layoutMetrics，使用真实的父容器尺寸
      facebook::react::LayoutMetrics updatedMetrics = childLayoutMetrics;
      const float realScaleFactor = getPointScaleFactor();
      updatedMetrics.pointScaleFactor = realScaleFactor;
      childInstance->setLayout(updatedMetrics);
    }
  }
}

void DirectNodeManager::insertChild(const DirectNodeOp& op) {
  facebook::react::SystraceSection s(
      "DirectNodeManager::insertChild",
      "parentTag",
      op.parentTag,
      "childTag",
      op.tag,
      "index",
      op.index);

  auto parentInstance = m_registry->findByTag(op.parentTag);
  auto childInstance = m_registry->findByTag(op.tag);

  if (parentInstance == nullptr || childInstance == nullptr) {
    DLOG(WARNING)
        << "[DirectNodeManager::insertChild] Component not found, parentTag="
        << op.parentTag << ", childTag=" << op.tag;
    return;
  }

  // 🔥 打印父子组件信息
  DLOG(INFO) << "[DirectNodeManager::insertChild] parent="
            << parentInstance->getComponentName() << "(tag=" << op.parentTag
            << ")"
            << ", child=" << childInstance->getComponentName()
            << "(tag=" << op.tag << ")"
            << ", index=" << op.index;

  parentInstance->insertChild(childInstance, op.index);
  parentInstance->finalizeUpdates();
}

void DirectNodeManager::removeChild(const DirectNodeOp& op) {
  facebook::react::SystraceSection s(
      "DirectNodeManager::removeChild",
      "parentTag",
      op.parentTag,
      "childTag",
      op.tag);

  auto parentInstance = m_registry->findByTag(op.parentTag);
  auto childInstance = m_registry->findByTag(op.tag);

  if (parentInstance == nullptr || childInstance == nullptr) {
    DLOG(WARNING)
        << "[DirectNodeManager::removeChild] Component not found, parentTag="
        << op.parentTag << ", childTag=" << op.tag;
    return;
  }

  // 🔥 打印父子组件信息
  DLOG(INFO) << "[DirectNodeManager::removeChild] parent="
            << parentInstance->getComponentName() << "(tag=" << op.parentTag
            << ")"
            << ", child=" << childInstance->getComponentName()
            << "(tag=" << op.tag << ")";

  parentInstance->removeChild(childInstance);
  parentInstance->finalizeUpdates();
}

void DirectNodeManager::deleteNode(const DirectNodeOp& op) {
  facebook::react::SystraceSection s(
      "DirectNodeManager::deleteNode", "tag", op.tag);

  // 🔥 在删除前获取组件名
  auto componentInstance = m_registry->findByTag(op.tag);
  if (componentInstance) {
    DLOG(INFO) << "[DirectNodeManager::deleteNode] componentName="
              << componentInstance->getComponentName() << ", tag=" << op.tag;
  } else {
    DLOG(WARNING) << "[DirectNodeManager::deleteNode] Component not found, tag="
                 << op.tag;
  }

  m_registry->deleteByTag(op.tag);
}

// 🔥 静态辅助函数：后序遍历收集后代节点 tag（避免 std::function 堆分配开销）
static void collectDescendantTags(
    ComponentInstance::Shared inst,
    std::vector<facebook::react::Tag>& out) {
  if (!inst) return;
  for (const auto& c : inst->getChildren()) {
    collectDescendantTags(c, out);
  }
  out.push_back(inst->getTag());
}

void DirectNodeManager::removeStaleRootChildren(
    facebook::react::SurfaceId surfaceId,
    const std::unordered_set<facebook::react::Tag>& newChildTags) {
  // 读取当前原生树的直接子节点
  auto rootInstance = m_registry->findByTag(surfaceId);
  if (!rootInstance) {
    return;
  }

  const auto& existingChildren = rootInstance->getChildren();

  // 找出不在新集合中的旧子节点
  std::vector<ComponentInstance::Shared> staleChildren;
  for (const auto& child : existingChildren) {
    if (newChildTags.count(child->getTag()) == 0) {
      staleChildren.push_back(child);
    }
  }

  if (staleChildren.empty()) {
    return;
  }

  DLOG(INFO) << "[DirectNodeManager] removeStaleRootChildren: surfaceId="
            << surfaceId << ", existing=" << existingChildren.size()
            << ", newConcrete=" << newChildTags.size()
            << ", stale=" << staleChildren.size();

  for (const auto& staleChild : staleChildren) {
    DLOG(INFO) << "[DirectNodeManager] Stale child: tag="
              << staleChild->getTag()
              << " name=" << staleChild->getComponentName();

    // 1. 从根节点移除（分离 ArkUI 节点树）
    m_opQueue->pushRemoveChild(surfaceId, staleChild->getTag());

    // 2. 后序收集后代节点 tag
    std::vector<facebook::react::Tag> tagsToDelete;
    collectDescendantTags(staleChild, tagsToDelete);

    // 3. 队列化删除（后序 = 先删叶子再删父亲）
    for (auto tag : tagsToDelete) {
      m_opQueue->pushDelete(tag);
    }

    DLOG(INFO) << "[DirectNodeManager] Queued delete for "
              << tagsToDelete.size() << " nodes in stale subtree";
  }
}

void DirectNodeManager::removeStaleChildrenAtAllLevels(
    const std::unordered_map<facebook::react::Tag,
        std::unordered_set<facebook::react::Tag>>& expectedChildrenByParent) {
  for (const auto& [parentTag, expectedChildren] : expectedChildrenByParent) {
    auto parentInstance = m_registry->findByTag(parentTag);
    if (!parentInstance) {
      continue;
    }

    const auto& existingChildren = parentInstance->getChildren();
    std::vector<ComponentInstance::Shared> staleChildren;
    for (const auto& child : existingChildren) {
      if (expectedChildren.count(child->getTag()) == 0) {
        staleChildren.push_back(child);
      }
    }

    if (staleChildren.empty()) {
      continue;
    }

    DLOG(INFO) << "[DirectNodeManager] removeStaleChildren: parentTag="
              << parentTag
              << ", existing=" << existingChildren.size()
              << ", expected=" << expectedChildren.size()
              << ", stale=" << staleChildren.size();

    for (const auto& staleChild : staleChildren) {
      DLOG(INFO) << "[DirectNodeManager] Stale child: tag="
                << staleChild->getTag()
                << " name=" << staleChild->getComponentName()
                << " in parent=" << parentTag;

      // 1. 从父节点移除（分离 ArkUI 节点树）
      m_opQueue->pushRemoveChild(parentTag, staleChild->getTag());

      // 2. 后序收集后代节点 tag
      std::vector<facebook::react::Tag> tagsToDelete;
      collectDescendantTags(staleChild, tagsToDelete);

      // 3. 队列化删除（后序 = 先删叶子再删父亲）
      for (auto tag : tagsToDelete) {
        m_opQueue->pushDelete(tag);
      }

      DLOG(INFO) << "[DirectNodeManager] Queued delete for "
                << tagsToDelete.size() << " nodes in stale subtree";
    }
  }
}

// ========== 横竖屏变化处理实现 ==========

void DirectNodeManager::onConstraintsChanged(
    facebook::react::SurfaceId surfaceId,
    float minWidth,
    float minHeight,
    float maxWidth,
    float maxHeight,
    float viewportOffsetX,
    float viewportOffsetY,
    float pixelRatio,
    bool isRTL) {
  facebook::react::SystraceSection s(
      "DirectNodeManager::onConstraintsChanged",
      "surfaceId",
      surfaceId,
      "maxWidth",
      maxWidth,
      "maxHeight",
      maxHeight);

  DLOG(INFO) << "[DirectBinding] onConstraintsChanged called:"
            << " surfaceId=" << surfaceId << " size=" << maxWidth << "x"
            << maxHeight << " pixelRatio=" << pixelRatio
            << " isRTL=" << (isRTL ? "true" : "false");

  // 保存约束信息
  LayoutConstraintsInfo& constraints = m_layoutConstraints[surfaceId];

  // 检查约束是否真正变化
  bool constraintsChanged = constraints.maxWidth != maxWidth ||
      constraints.maxHeight != maxHeight ||
      constraints.pixelRatio != pixelRatio || constraints.isRTL != isRTL;

  if (!constraintsChanged) {
    DLOG(INFO)
        << "[DirectBinding] onConstraintsChanged: constraints unchanged, skipping";
    return;
  }

  // 更新保存的约束
  constraints.minWidth = minWidth;
  constraints.minHeight = minHeight;
  constraints.maxWidth = maxWidth;
  constraints.maxHeight = maxHeight;
  constraints.viewportOffsetX = viewportOffsetX;
  constraints.viewportOffsetY = viewportOffsetY;
  constraints.pixelRatio = pixelRatio;
  constraints.isRTL = isRTL;

  // 1. 更新根节点约束 - ArkUI 会自动触发子树重新布局
  updateRootNodeConstraints(surfaceId, maxWidth, maxHeight);

  // 2. 在下一帧同步布局信息到 ComponentInstance
  // 使用 TaskExecutor 延迟执行，确保 ArkUI 布局完成后再同步
  auto weakSelf = weak_from_this();
  m_taskExecutor->runTask(
      TaskThread::MAIN, [weakSelf, surfaceId, pixelRatio]() {
        auto self = weakSelf.lock();
        if (self == nullptr) {
          return;
        }
        self->syncLayoutMetricsFromArkUI(surfaceId, pixelRatio);

        // 方案 A：约束变化后重新注入 selfIdealSize
        // 横竖屏切换等场景下容器尺寸改变，需要重新设置
        self->setSelfIdealSizeForContainers(surfaceId);
      });
}

void DirectNodeManager::updateRootNodeConstraints(
    facebook::react::SurfaceId surfaceId,
    float maxWidth,
    float maxHeight) {
  facebook::react::SystraceSection s(
      "DirectNodeManager::updateRootNodeConstraints");

  // 查找根节点
  auto rootInstance = m_registry->findByTag(surfaceId);
  if (rootInstance == nullptr) {
    DLOG(WARNING)
        << "[DirectBinding] updateRootNodeConstraints: root not found, surfaceId="
        << surfaceId;
    return;
  }

  DLOG(INFO) << "[DirectBinding] updateRootNodeConstraints:"
            << " surfaceId=" << surfaceId << " newSize=" << maxWidth << "x"
            << maxHeight;

  try {
    auto& arkNode = rootInstance->getLocalRootArkUINode();

    DLOG(INFO) << "[DirectBinding] Root info: tag=" << rootInstance->getTag()
              << " children=" << rootInstance->getChildren().size();

    // 更新根节点尺寸
    arkNode.setSize({maxWidth, maxHeight});

    // 标记节点为 dirty，触发 ArkUI 对子树的重新布局计算
    // 这会让 ArkUI 自动对 StackNode 的子节点（包括 CustomNode）进行重布局
    arkNode.markDirty();

    // 更新 layoutMetrics
    facebook::react::LayoutMetrics rootMetrics =
        rootInstance->getLayoutMetrics();
    rootMetrics.frame.size = {maxWidth, maxHeight};
    rootMetrics.pointScaleFactor = getPointScaleFactor();
    rootInstance->setLayout(rootMetrics);

    DLOG(INFO)
        << "[DirectBinding] Root node constraints updated successfully, markDirty called";
  } catch (const std::exception& e) {
    DLOG(ERROR) << "[DirectBinding] updateRootNodeConstraints exception: "
               << e.what();
  }
}

// 🔥 静态辅助函数：递归计算节点数量（避免 std::function 堆分配开销）
static size_t countNodesRecursive(ComponentInstance::Shared instance) {
  if (!instance) return 0;
  size_t count = 1;
  for (const auto& child : instance->getChildren()) {
    count += countNodesRecursive(child);
  }
  return count;
}

void DirectNodeManager::syncLayoutRecursive(
    ComponentInstance::Shared instance,
    float pixelRatio) {
  if (!instance) return;
  syncSingleNodeLayout(instance, pixelRatio);
  for (const auto& child : instance->getChildren()) {
    syncLayoutRecursive(child, pixelRatio);
  }
}

void DirectNodeManager::syncLayoutMetricsFromArkUI(
    facebook::react::SurfaceId surfaceId,
    float pixelRatio) {
  facebook::react::SystraceSection s(
      "DirectNodeManager::syncLayoutMetricsFromArkUI");

  DLOG(INFO) << "[DirectBinding] syncLayoutMetricsFromArkUI:"
            << " surfaceId=" << surfaceId << " pixelRatio=" << pixelRatio;

  // 遍历 Registry 中所有属于此 Surface 的组件
  // 注意：ComponentInstanceRegistry 可能没有直接的遍历接口
  // 这里采用从根节点递归遍历子树的方式

  auto rootInstance = m_registry->findByTag(surfaceId);
  if (rootInstance == nullptr) {
    DLOG(WARNING)
        << "[DirectBinding] syncLayoutMetricsFromArkUI: root not found";
    return;
  }

  // 递归同步所有子节点的布局信息
  syncLayoutRecursive(rootInstance, pixelRatio);

  DLOG(INFO) << "[DirectBinding] syncLayoutMetricsFromArkUI completed";
}

void DirectNodeManager::syncSingleNodeLayout(
    ComponentInstance::Shared componentInstance,
    float pixelRatio) {
  if (componentInstance == nullptr) {
    return;
  }

  try {
    // 从 ArkUI 节点获取当前布局信息
    // 注意：ArkUINode 需要提供获取布局的接口
    // 这里先使用现有的 layoutMetrics，实际实现需要从 ArkUI 获取

    auto currentMetrics = componentInstance->getLayoutMetrics();

    // 尝试从 ArkUI 获取实际布局（如果有对应接口）
    // 目前 ArkUINode 可能没有直接的获取布局 API
    // 作为替代方案，我们可以：
    // 1. 依赖 ArkUI 的 onAreaChange 回调
    // 2. 或者手动触发 onLayout 事件

    // 更新 pointScaleFactor
    if (currentMetrics.pointScaleFactor != pixelRatio) {
      currentMetrics.pointScaleFactor = pixelRatio;
      componentInstance->setLayout(currentMetrics);

      DLOG(INFO) << "[DirectBinding] Updated layout for tag="
                << componentInstance->getTag()
                << " size=" << currentMetrics.frame.size.width << "x"
                << currentMetrics.frame.size.height
                << " pixelRatio=" << pixelRatio;
    }

    // TODO: 触发 onLayout 事件
    // 在 Direct Binding 模式下，onLayout 事件需要手动触发
    // 但 ComponentInstance 基类没有直接暴露 EventEmitter
    // 需要通过 CppComponentInstance 的具体实现来触发
    // 这部分功能待后续完善，目前先确保布局同步正常工作

  } catch (const std::exception& e) {
    DLOG(ERROR) << "[DirectBinding] syncSingleNodeLayout exception for tag="
               << componentInstance->getTag() << ": " << e.what();
  }
}

// ========== 方案 A：selfIdealSize 注入 ==========

void DirectNodeManager::setSelfIdealSizeForContainers(
    facebook::react::SurfaceId surfaceId) {
  auto rootInstance = m_registry->findByTag(surfaceId);
  if (!rootInstance) {
    DLOG(WARNING) << "[MeasureBoundary] root instance not found for surfaceId="
                 << surfaceId;
    return;
  }

  int setCount = 0;
  int skipCount = 0;
  int totalVisited = 0;
  int pendingCount = 0;  // 尺寸为0，加入待重试列表
  int alreadySetCount = 0;  // 已设置过的节点

  // 获取已设置集合和待设置集合的引用
  auto& setNodes = m_selfIdealSizeSetNodes[surfaceId];
  auto& pendingNodes = m_pendingSelfIdealSizeNodes[surfaceId];

  // 获取根节点的详细信息
  auto rootMetrics = rootInstance->getLayoutMetrics();
  auto rootChildren = rootInstance->getChildren().size();

  DLOG(INFO) << "[MeasureBoundary] setSelfIdealSizeForContainers START, surfaceId="
            << surfaceId << " rootTag=" << rootInstance->getTag()
            << " rootName=" << rootInstance->getComponentName()
            << " rootSize=" << rootMetrics.frame.size.width << "x" << rootMetrics.frame.size.height
            << " rootChildren=" << rootChildren
            << " retryCount=" << m_selfIdealSizeRetryCount
            << "/" << MAX_SELFIDEALSIZE_RETRY
            << " pendingNodes=" << pendingNodes.size()
            << " setNodes=" << setNodes.size();

  // 递归设置所有容器节点的 selfIdealSize
  std::function<void(ComponentInstance::Shared, int)> setIdealSize;
  setIdealSize = [&](ComponentInstance::Shared instance, int depth) {
    if (!instance) return;

    totalVisited++;
    auto tag = instance->getTag();
    auto metrics = instance->getLayoutMetrics();
    auto size = metrics.frame.size;
    auto childrenCount = instance->getChildren().size();

    // 检查是否已经设置过
    if (setNodes.count(tag) > 0) {
      alreadySetCount++;
      // 已设置过，只递归处理子节点
      for (const auto& child : instance->getChildren()) {
        setIdealSize(child, depth + 1);
      }
      return;
    }

    // 只对有子节点的容器且尺寸已确定的节点设置
    if (childrenCount > 0 && size.width > 0 && size.height > 0) {
      try {
        auto& arkNode = instance->getLocalRootArkUINode();
        // 显式设置 NODE_WIDTH/NODE_HEIGHT → ArkUI 内部设置 selfIdealSize
        // 尺寸值与当前一致，不改变视觉效果
        // 但让 IsNeedRequestParentMeasure() 在收到 BY_CHILD_REQUEST 时返回 false
        arkNode.setSize(size);
        setCount++;
        setNodes.insert(tag);  // 记录已设置
        pendingNodes.erase(tag);  // 从待设置中移除
        DLOG(INFO) << "[MeasureBoundary] SET tag=" << tag
                  << " name=" << instance->getComponentName()
                  << " size=" << size.width << "x" << size.height
                  << " children=" << childrenCount << " depth=" << depth;
      } catch (const std::exception& e) {
        DLOG(WARNING) << "[MeasureBoundary] FAILED tag=" << tag
                     << " name=" << instance->getComponentName()
                     << " error=" << e.what();
      }
    } else if (childrenCount > 0 && (size.width <= 0 || size.height <= 0)) {
      // 有子节点但尺寸为0，加入待重试列表
      pendingCount++;
      pendingNodes.insert(tag);
      skipCount++;
      DLOG(INFO) << "[MeasureBoundary] PENDING tag=" << tag
                << " name=" << instance->getComponentName()
                << " size=" << size.width << "x" << size.height
                << " children=" << childrenCount << " depth=" << depth
                << " (will retry later)";
    } else {
      skipCount++;
      DLOG(INFO) << "[MeasureBoundary] SKIP tag=" << tag
                << " name=" << instance->getComponentName()
                << " reason=no_children depth=" << depth;
    }

    for (const auto& child : instance->getChildren()) {
      setIdealSize(child, depth + 1);
    }
  };

  setIdealSize(rootInstance, 0);

  DLOG(INFO) << "[MeasureBoundary] setSelfIdealSizeForContainers DONE, surfaceId="
            << surfaceId << " setCount=" << setCount
            << " alreadySet=" << alreadySetCount
            << " pending=" << pendingCount
            << " skipCount=" << skipCount
            << " totalVisited=" << totalVisited
            << " totalSetNodes=" << setNodes.size()
            << " totalPendingNodes=" << pendingNodes.size();

  // 检查是否需要重试
  if (pendingNodes.size() > 0 && m_selfIdealSizeRetryCount < MAX_SELFIDEALSIZE_RETRY) {
    m_selfIdealSizeRetryCount++;
    DLOG(INFO) << "[MeasureBoundary] Scheduling retry " << m_selfIdealSizeRetryCount
              << "/" << MAX_SELFIDEALSIZE_RETRY
              << " for " << pendingNodes.size() << " pending nodes";

    // 延迟 2000ms 后重试 - 使用异步线程 sleep 然后调度到主线程
    auto weakSelf = weak_from_this();
    std::thread([weakSelf, surfaceId]() {
      std::this_thread::sleep_for(std::chrono::milliseconds(2000));
      auto self = weakSelf.lock();
      if (!self) return;
      self->m_taskExecutor->runTask(TaskThread::MAIN, [self, surfaceId]() {
        DLOG(INFO) << "[MeasureBoundary] Retry task running after 2000ms";
        self->setSelfIdealSizeForContainers(surfaceId);
      });
    }).detach();
  } else if (pendingNodes.size() > 0) {
    DLOG(WARNING) << "[MeasureBoundary] Max retry reached, " << pendingNodes.size()
                 << " nodes still pending";
  } else {
    DLOG(INFO) << "[MeasureBoundary] All container nodes processed successfully!";
  }
}

void DirectNodeManager::checkAndRunSelfIdealSizeInjection() {
  DLOG(INFO) << "[MeasureBoundary] checkAndRunSelfIdealSizeInjection ENTER, m_layoutConstraints.size="
            << m_layoutConstraints.size();

  // 获取当前所有 surface 的节点数量
  for (auto& [surfaceId, _] : m_layoutConstraints) {
    auto rootInstance = m_registry->findByTag(surfaceId);
    DLOG(INFO) << "[MeasureBoundary] Checking surfaceId=" << surfaceId
              << " rootInstance=" << (rootInstance ? "valid" : "null");
    if (!rootInstance) {
      DLOG(WARNING) << "[MeasureBoundary] Root instance not found for surfaceId=" << surfaceId;
      continue;
    }

    // 计算当前节点总数（递归遍历）
    size_t currentNodeCount = countNodesRecursive(rootInstance);

    // 获取上一次的节点数量
    size_t lastCount = 0;
    auto it = m_lastNodeCount.find(surfaceId);
    if (it != m_lastNodeCount.end()) {
      lastCount = it->second;
    }

    // 获取当前的稳定计数
    int currentStableCount = 0;
    auto stableIt = m_stableFlushCount.find(surfaceId);
    if (stableIt != m_stableFlushCount.end()) {
      currentStableCount = stableIt->second;
    }

    // 计算节点数量变化
    size_t change = (currentNodeCount > lastCount) ? (currentNodeCount - lastCount) : (lastCount - currentNodeCount);

    DLOG(INFO) << "[MeasureBoundary] Stability check: surfaceId=" << surfaceId
              << " currentCount=" << currentNodeCount << " lastCount=" << lastCount
              << " change=" << change << " threshold=" << NODE_COUNT_CHANGE_THRESHOLD
              << " stableCount=" << currentStableCount << "/" << STABLE_FLUSH_THRESHOLD;

    // 更新节点数量记录
    m_lastNodeCount[surfaceId] = currentNodeCount;

    // 检查是否稳定
    if (change <= NODE_COUNT_CHANGE_THRESHOLD) {
      // 节点变化小于阈值，增加稳定计数
      m_stableFlushCount[surfaceId]++;
      DLOG(INFO) << "[MeasureBoundary] Stable flush count incremented: " << m_stableFlushCount[surfaceId]
                << "/" << STABLE_FLUSH_THRESHOLD;

      // 达到稳定阈值，执行 selfIdealSize 注入
      if (m_stableFlushCount[surfaceId] >= STABLE_FLUSH_THRESHOLD) {
        DLOG(INFO) << "[MeasureBoundary] Component tree stable, running selfIdealSize injection NOW!";
        m_selfIdealSizeInitialized = true;

        // 延迟到下一帧执行：确保当前帧所有布局计算完毕
        auto weakSelf = weak_from_this();
        m_taskExecutor->runTask(TaskThread::MAIN, [weakSelf]() {
          auto self = weakSelf.lock();
          if (!self) {
            DLOG(ERROR) << "[MeasureBoundary] Self is null in delayed task!";
            return;
          }
          DLOG(INFO) << "[MeasureBoundary] Delayed task running, constraints count="
                    << self->m_layoutConstraints.size();
          for (auto& [sid, _] : self->m_layoutConstraints) {
            self->setSelfIdealSizeForContainers(sid);
          }
        });
      }
    } else {
      // 节点变化较大，重置稳定计数
      m_stableFlushCount[surfaceId] = 0;
      DLOG(INFO) << "[MeasureBoundary] Node count changed significantly (change=" << change
                << ">threshold=" << NODE_COUNT_CHANGE_THRESHOLD << "), reset stable count";
    }
  }

  DLOG(INFO) << "[MeasureBoundary] checkAndRunSelfIdealSizeInjection EXIT";
}

} // namespace rnoh

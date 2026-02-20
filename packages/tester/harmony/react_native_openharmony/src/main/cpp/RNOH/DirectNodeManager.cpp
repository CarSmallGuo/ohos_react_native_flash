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
#include <react/renderer/graphics/Color.h>
#include <iomanip>
#include <sstream>
// #include <thread>  // 不再使用延迟重试
// #include <chrono>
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
  LOG(INFO) << "[DirectBinding] DirectNodeManager created, enabled="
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

      LOG(INFO) << "[DirectBinding Scale] getPointScaleFactor: raw scale="
                << scale << " (first query, will be cached)";

      if (scale > 0 && scale <= 10.0f) {
        m_cachedScaleFactor = scale;
        return scale;
      } else if (scale > 10.0f) {
        LOG(WARNING)
            << "DirectNodeManager::getPointScaleFactor: scale value seems too large ("
            << scale << "), might be densityDPI. Using default 3.5";
        m_cachedScaleFactor = 3.5f;
        return 3.5f;
      }
    } catch (const std::exception& e) {
      LOG(ERROR) << "[DirectBinding Scale] exception: " << e.what();
    }
  } else {
    LOG(WARNING) << "[DirectBinding Scale] m_displayMetricsManager is null";
  }

  // 降级方案：使用默认估算值（不缓存，以便下次重试）
  const float defaultScale = 1.0f;
  LOG(INFO) << "[DirectBinding Scale] using default scale=" << defaultScale;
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

  LOG(INFO) << "[MeasureBoundary] flushOperations ENTER, thread="
            << (m_taskExecutor->isOnTaskThread(TaskThread::MAIN) ? "MAIN" : "NOT_MAIN");

  // 确保在主线程执行
  if (!m_taskExecutor->isOnTaskThread(TaskThread::MAIN)) {
    LOG(ERROR)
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
  // 前面的更新会被后面的覆盖，是纯粹的浪费。
  std::unordered_map<facebook::react::Tag, size_t> lastUpdatePropsIndex;
  int dedupSkipped = 0;
  for (size_t i = 0; i < operations.size(); i++) {
    if (operations[i].type == DirectNodeOpType::UPDATE_PROPS) {
      lastUpdatePropsIndex[operations[i].tag] = i;
    }
  }

  // 统计剩余的 CREATE 操作数量
  int remainingCreates = 0;
  for (const auto& op : operations) {
    if (op.type == DirectNodeOpType::CREATE) {
      remainingCreates++;
    }
  }

  if (asyncCreated > 0 || remainingCreates > 0) {
    LOG(INFO) << "DirectNodeManager::flushOperations: "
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

  // 方案 A：初始布局完成后，为容器节点注入 selfIdealSize
  // 使 ArkUI 的 IsNeedRequestParentMeasure() 在收到 BY_CHILD_REQUEST 时返回 false，
  // 阻止子节点动画引起的脏标记向上传播到根节点
  //
  // 【已优化】改为在 CppComponentInstance::onLayoutChanged 中动态设置
  // 当节点实际获得尺寸时立即设置 selfIdealSize，更及时有效
  // 保留原有代码但不执行，以备后续需要
  /*
  LOG(INFO) << "[MeasureBoundary] flushOperations: m_selfIdealSizeInitialized="
            << m_selfIdealSizeInitialized;
  if (!m_selfIdealSizeInitialized) {
    LOG(INFO) << "[MeasureBoundary] flushOperations: calling checkAndRunSelfIdealSizeInjection";
    checkAndRunSelfIdealSizeInjection();
  } else {
    LOG(INFO) << "[MeasureBoundary] flushOperations: already initialized, skipping";
  }
  */

  LOG(INFO) << "[MeasureBoundary] flushOperations EXIT";
}

void DirectNodeManager::handleOperation(const DirectNodeOp& op) {
  // 🔥 统一日志：打印所有操作的基本信息
  std::string opTypeName;
  switch (op.type) {
    case DirectNodeOpType::CREATE:
      opTypeName = "CREATE";
      DLOG(INFO) << "[DirectNodeManager::handleOperation] op=" << opTypeName
                 << ", componentName=" << op.componentName << ", tag=" << op.tag;
      createNode(op);
      break;
    case DirectNodeOpType::UPDATE_PROPS:
      opTypeName = "UPDATE_PROPS";
      DLOG(INFO) << "[DirectNodeManager::handleOperation] op=" << opTypeName
                 << ", tag=" << op.tag;
      updateProps(op);
      break;
    case DirectNodeOpType::UPDATE_STATE:
      opTypeName = "UPDATE_STATE";
      DLOG(INFO) << "[DirectNodeManager::handleOperation] op=" << opTypeName
                 << ", tag=" << op.tag;
      updateState(op);
      break;
    case DirectNodeOpType::APPEND_CHILD:
      opTypeName = "APPEND_CHILD";
      DLOG(INFO) << "[DirectNodeManager::handleOperation] op=" << opTypeName
                 << ", parentTag=" << op.parentTag << ", childTag=" << op.tag;
      appendChild(op);
      break;
    case DirectNodeOpType::INSERT_CHILD:
      opTypeName = "INSERT_CHILD";
      DLOG(INFO) << "[DirectNodeManager::handleOperation] op=" << opTypeName
                 << ", parentTag=" << op.parentTag << ", childTag=" << op.tag
                 << ", index=" << op.index;
      insertChild(op);
      break;
    case DirectNodeOpType::REMOVE_CHILD:
      opTypeName = "REMOVE_CHILD";
      DLOG(INFO) << "[DirectNodeManager::handleOperation] op=" << opTypeName
                 << ", parentTag=" << op.parentTag << ", childTag=" << op.tag;
      removeChild(op);
      break;
    case DirectNodeOpType::DELETE:
      opTypeName = "DELETE";
      DLOG(INFO) << "[DirectNodeManager::handleOperation] op=" << opTypeName
                 << ", tag=" << op.tag;
      deleteNode(op);
      break;
  }
}

// ========== createNode 辅助函数 ==========

void DirectNodeManager::logPropsInfo(
    facebook::react::Tag tag,
    const std::string& componentName,
    const facebook::react::ViewProps& viewProps) {
  const auto& yogaStyle = viewProps.yogaStyle;

  // 获取 width 信息
  auto widthDim = yogaStyle.dimension(facebook::yoga::Dimension::Width);
  auto widthUnit = widthDim.unit();
  bool widthDefined = widthDim.value().isDefined();
  float widthValue = widthDefined ? widthDim.value().unwrap() : 0.0f;

  // 获取 height 信息
  auto heightDim = yogaStyle.dimension(facebook::yoga::Dimension::Height);
  auto heightUnit = heightDim.unit();
  bool heightDefined = heightDim.value().isDefined();
  float heightValue = heightDefined ? heightDim.value().unwrap() : 0.0f;

  // 获取 flex 信息
  auto flexGrow = yogaStyle.flexGrow();
  auto flex = yogaStyle.flex();
  bool hasFlexGrow = flexGrow.isDefined() && flexGrow.unwrap() > 0;
  bool hasFlex = flex.isDefined() && flex.unwrap() > 0;

  // 获取背景颜色
  std::string bgColorStr = "none";
  if (viewProps.backgroundColor) {
    uint32_t colorValue = *viewProps.backgroundColor;
    // 提取 ARGB 分量
    uint8_t alpha = (colorValue >> 24) & 0xFF;
    uint8_t red = (colorValue >> 16) & 0xFF;
    uint8_t green = (colorValue >> 8) & 0xFF;
    uint8_t blue = colorValue & 0xFF;

    // 格式化为可读字符串
    std::ostringstream oss;
    oss << "rgba(" << static_cast<int>(red) << "," << static_cast<int>(green)
        << "," << static_cast<int>(blue) << "," << static_cast<int>(alpha)
        << ") [0x" << std::hex << std::setfill('0') << std::setw(8)
        << colorValue << "]";
    bgColorStr = oss.str();
  }

  // Unit 枚举: Undefined=0, Point=1, Percent=2, Auto=3
  LOG(INFO) << "[DirectBinding Props] tag=" << tag
            << " component=" << componentName << " | bgColor=" << bgColorStr
            << " | width: unit=" << static_cast<int>(widthUnit)
            << " defined=" << (widthDefined ? "Y" : "N")
            << " value=" << widthValue
            << " | height: unit=" << static_cast<int>(heightUnit)
            << " defined=" << (heightDefined ? "Y" : "N")
            << " value=" << heightValue
            << " | flex=" << (hasFlex ? flex.unwrap() : 0)
            << " flexGrow=" << (hasFlexGrow ? flexGrow.unwrap() : 0);
}

void DirectNodeManager::applyPropsAndStateToInstance(
    ComponentInstance::Shared componentInstance,
    const DirectNodeOp& op) {
  if (op.props) {
    auto viewProps =
        std::dynamic_pointer_cast<const facebook::react::ViewProps>(op.props);
    if (viewProps) {
      logPropsInfo(op.tag, op.componentName, *viewProps);
    }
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
    const DirectNodeOp& op) {
  if (!op.props) {
    return;
  }

  auto viewProps =
      std::dynamic_pointer_cast<const facebook::react::ViewProps>(op.props);
  if (!viewProps) {
    return;
  }

  LOG(INFO) << "[DirectBinding Layout] === START tag=" << op.tag
            << " component=" << op.componentName << " ===";

  const auto& yogaStyle = viewProps->yogaStyle;
  auto& arkNode = componentInstance->getLocalRootArkUINode();

  // ========== 第1步：分析尺寸来源 ==========
  // 检查 width 和 height 的定义方式
  auto widthDim = yogaStyle.dimension(facebook::yoga::Dimension::Width);
  auto heightDim = yogaStyle.dimension(facebook::yoga::Dimension::Height);

  bool hasExplicitWidth = widthDim.unit() == facebook::yoga::Unit::Point &&
      widthDim.value().isDefined() && widthDim.value().unwrap() > 0;
  bool hasExplicitHeight = heightDim.unit() == facebook::yoga::Unit::Point &&
      heightDim.value().isDefined() && heightDim.value().unwrap() > 0;
  bool hasPercentWidth = widthDim.unit() == facebook::yoga::Unit::Percent;
  bool hasPercentHeight = heightDim.unit() == facebook::yoga::Unit::Percent;

  // 检查 flex 属性
  auto flexGrow = yogaStyle.flexGrow();
  auto flex = yogaStyle.flex();
  bool hasFlexGrow = flexGrow.isDefined() && flexGrow.unwrap() > 0;
  bool hasFlex = flex.isDefined() && flex.unwrap() > 0;

  // 检查定位类型
  bool isAbsolutePosition =
      (yogaStyle.positionType() == facebook::yoga::PositionType::Absolute);

  LOG(INFO) << "[DirectBinding Layout] tag=" << op.tag
            << " | width: unit=" << (int)widthDim.unit()
            << " isDefined=" << widthDim.value().isDefined() << " value="
            << (widthDim.value().isDefined() ? widthDim.value().unwrap()
                                             : -999.0f)
            << " explicit=" << (hasExplicitWidth ? "Y" : "N")
            << " percent=" << (hasPercentWidth ? "Y" : "N")
            << " | height: unit=" << (int)heightDim.unit()
            << " isDefined=" << heightDim.value().isDefined() << " value="
            << (heightDim.value().isDefined() ? heightDim.value().unwrap()
                                              : -999.0f)
            << " explicit=" << (hasExplicitHeight ? "Y" : "N")
            << " percent=" << (hasPercentHeight ? "Y" : "N")
            << " | flex=" << (hasFlex ? flex.unwrap() : 0)
            << " flexGrow=" << (hasFlexGrow ? flexGrow.unwrap() : 0)
            << " | absolute=" << (isAbsolutePosition ? "Y" : "N");

  // ========== 第2步：根据尺寸来源选择布局策略 ==========

  // 情况1：绝对定位 - 需要设置具体的尺寸和位置
  if (isAbsolutePosition) {
    LOG(INFO) << "[DirectBinding Layout] tag=" << op.tag
              << " -> BRANCH: Absolute Position";

    // 计算布局
    facebook::react::Size parentSize = {0, 0};
    auto rootInstance = m_registry->findByTag(op.surfaceId);
    if (rootInstance) {
      parentSize = rootInstance->getLayoutMetrics().frame.size;
      LOG(INFO) << "[DirectBinding Layout] tag=" << op.tag
                << " | Got parentSize from rootInstance (surfaceId="
                << op.surfaceId << "): " << parentSize.width << "x"
                << parentSize.height;
    } else {
      LOG(WARNING) << "[DirectBinding Layout] tag=" << op.tag
                   << " | rootInstance not found for surfaceId=" << op.surfaceId
                   << ", parentSize will be 0x0";
    }

    auto layoutMetrics =
        DirectNodeLayoutHelper::calculateLayoutMetrics(*viewProps, parentSize);
    const float scaleFactor = getPointScaleFactor();

    // 设置 setLayout（触发 onLayoutChanged -> setLayoutRect）
    facebook::react::LayoutMetrics sizeMetrics = layoutMetrics;
    sizeMetrics.pointScaleFactor = scaleFactor;
    componentInstance->setLayout(sizeMetrics);

    LOG(INFO) << "[DirectBinding Layout] tag=" << op.tag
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
    LOG(INFO) << "[DirectBinding Layout] tag=" << op.tag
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

    LOG(INFO) << "[DirectBinding Layout] tag=" << op.tag
              << " setSize+updateMetrics: " << width << "x" << height;
  }
  // 情况3：百分比尺寸 - 设置 NODE_WIDTH_PERCENT / NODE_HEIGHT_PERCENT
  // 同时处理混合场景：百分比宽+显式高 或 百分比高+显式宽
  else if (hasPercentWidth || hasPercentHeight) {
    LOG(INFO) << "[DirectBinding Layout] tag=" << op.tag
              << " -> BRANCH: Percent Size";

    if (hasPercentWidth) {
      float percentValue = widthDim.value().unwrap();
      // ArkUI NODE_WIDTH_PERCENT expects 0-1 range (0.3 = 30%),
      // but Yoga stores percent as 30 for 30%. Divide by 100.
      arkNode.setWidthPercent(percentValue / 100.0f);
      LOG(INFO) << "[DirectBinding Layout] tag=" << op.tag
                << " setWidthPercent=" << percentValue << "% -> " << (percentValue / 100.0f);
    } else if (hasExplicitWidth) {
      // 混合场景：高度是百分比，宽度是显式固定值
      float width = widthDim.value().unwrap();
      arkNode.setWidth(width);
      LOG(INFO) << "[DirectBinding Layout] tag=" << op.tag
                << " setWidth=" << width << " (explicit, mixed with percent height)";
    }
    if (hasPercentHeight) {
      float percentValue = heightDim.value().unwrap();
      arkNode.setHeightPercent(percentValue / 100.0f);
      LOG(INFO) << "[DirectBinding Layout] tag=" << op.tag
                << " setHeightPercent=" << percentValue << "% -> " << (percentValue / 100.0f);
    } else if (hasExplicitHeight) {
      // 混合场景：宽度是百分比，高度是显式固定值
      float height = heightDim.value().unwrap();
      arkNode.setHeight(height);
      LOG(INFO) << "[DirectBinding Layout] tag=" << op.tag
                << " setHeight=" << height << " (explicit, mixed with percent width)";
    }
  }
  // 情况4：flex 布局 - 按维度分别处理
  // flex/flexGrow 只影响主轴，如果交叉轴有显式尺寸应保留
  else if (hasFlex || hasFlexGrow) {
    LOG(INFO) << "[DirectBinding Layout] tag=" << op.tag
              << " -> BRANCH: Flex layout";

    float flexValue = hasFlex ? flex.unwrap() : flexGrow.unwrap();
    arkNode.setFlexGrow(flexValue);

    // 宽度：有显式值用显式值，否则不设置（让 flexGrow 自动分配）
    if (hasExplicitWidth) {
      float width = widthDim.value().unwrap();
      arkNode.setWidth(width);
      LOG(INFO) << "[DirectBinding Layout] tag=" << op.tag
                << " setWidth=" << width << " (explicit)";
    }
    // 高度：有显式值用显式值，否则不设置（让父容器 alignItems 决定）
    if (hasExplicitHeight) {
      float height = heightDim.value().unwrap();
      arkNode.setHeight(height);
      LOG(INFO) << "[DirectBinding Layout] tag=" << op.tag
                << " setHeight=" << height << " (explicit)";
    }

    LOG(INFO) << "[DirectBinding Layout] tag=" << op.tag
              << " setFlexGrow=" << flexValue
              << " explicitW=" << (hasExplicitWidth ? "Y" : "N")
              << " explicitH=" << (hasExplicitHeight ? "Y" : "N");
  }
  // 情况5：无尺寸定义（自动尺寸）- 不设置尺寸，让 ArkUI 根据内容自动计算
  else {
    LOG(INFO) << "[DirectBinding Layout] tag=" << op.tag
              << " -> BRANCH: Auto Size (content-based)";

    // 不设置任何尺寸属性，让 ArkUI Flex 布局根据内容自动计算
    // 这样组件会根据其内容（如 Text）自动调整大小
    LOG(INFO) << "[DirectBinding Layout] tag=" << op.tag
              << " no explicit size set, using content-based sizing";
  }

  // ========== 第3步：应用通用布局属性 ==========
  // ScrollView 与 View 的差异处理：
  // - ScrollNode 不是 FlexNode，不能设置 flexDirection/alignItems 等容器属性
  // - ScrollView 的 padding 由 JS 层 contentContainerStyle（独立 View）处理
  // - ScrollNode 默认裁剪内容，不需要 setClip(false)
  bool isScrollView = (op.componentName == "ScrollView");

  try {
    // margin — 对 ScrollView 和 View 均适用
    DirectNodeLayoutHelper::applyMarginToNode(arkNode, *viewProps);

    if (isScrollView) {
      // ScrollView 特殊处理：
      // 1. 跳过 padding — RN ScrollView 的 padding 由 JS contentContainer View 处理
      // 2. 跳过 flex 容器属性 — ScrollNode 不是 FlexNode
      // 3. flex 子项属性 — 保留（ScrollView 作为父容器的子节点）
      DirectNodeLayoutHelper::applyFlexItemPropertiesToNode(
          arkNode, *viewProps);
      // 4. clip — ScrollNode 默认裁剪内容，不调用 setClip(false)

      LOG(INFO) << "[DirectBinding Layout] tag=" << op.tag
                << " ScrollView: applied margin + flexItem"
                << " (skipped padding/flexContainer/clip)";
    } else {
      // View 原有逻辑
      DirectNodeLayoutHelper::applyPaddingToNode(arkNode, *viewProps);
      // [方案变更] 传入 isCustomNode=true，跳过对 CustomNode 无效的 ArkUI Flex 属性
      DirectNodeLayoutHelper::applyFlexItemPropertiesToNode(
          arkNode, *viewProps, /*isCustomNode=*/true);
      DirectNodeLayoutHelper::applyFlexContainerPropertiesToNode(
          arkNode, *viewProps, /*isCustomNode=*/true);

      if (viewProps->yogaStyle.overflow() != facebook::yoga::Overflow::Scroll) {
        arkNode.setClip(false);
      }
    }

    LOG(INFO) << "[DirectBinding Layout] tag=" << op.tag
              << " applied margin/padding/flexLayout";
    LOG(INFO) << "[DirectBinding Layout] === END tag=" << op.tag << " ===";
  } catch (const std::exception& e) {
    LOG(ERROR) << "[DirectBinding Layout] tag=" << op.tag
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
    LOG(ERROR) << "DirectNodeManager: failed to create ComponentInstance for "
               << op.componentName << ", tag=" << op.tag;
    return;
  }

  // 注册到 Registry
  m_registry->insert(componentInstance);

  // 设置属性和状态
  applyPropsAndStateToInstance(componentInstance, op);

  // 使用 DirectNodeLayoutHelper 计算和应用布局
  calculateAndApplyLayout(componentInstance, op);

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
    LOG(ERROR) << "DirectNodeManager: failed to create ComponentInstance for "
               << op.componentName << ", tag=" << op.tag;
    return false;
  }

  // 注册到 Registry
  m_registry->insert(componentInstance);

  // 设置属性和状态（轻量操作）
  if (op.props) {
    componentInstance->setProps(op.props);
  }
  if (op.state) {
    componentInstance->setState(op.state);
  }
  if (op.eventEmitter) {
    componentInstance->setEventEmitter(op.eventEmitter);
  }

  // 🔥 注意：不执行布局计算，延迟到 flush 阶段
  // 这样每个节点的预创建耗时从 ~700μs 降低到 ~250μs

  return true;
}

void DirectNodeManager::applyLayoutToNode(const DirectNodeOp& op) {
  facebook::react::SystraceSection s(
      "DirectNodeManager::applyLayoutToNode", "tag", op.tag);

  auto componentInstance = m_registry->findByTag(op.tag);
  if (componentInstance == nullptr) {
    return;
  }

  // 🔥 v3.19 修复：复用 calculateAndApplyLayout 的逻辑
  // 之前的实现使用了不同的布局处理代码，导致异步创建的节点
  // 在有明确尺寸（如 width: 200, height: 200）时没有正确调用 setSize
  // 而是错误地调用了 componentInstance->setLayout()，导致尺寸没有生效
  calculateAndApplyLayout(componentInstance, op);

  componentInstance->finalizeUpdates();
}

void DirectNodeManager::updateProps(const DirectNodeOp& op) {
  facebook::react::SystraceSection s(
      "DirectNodeManager::updateProps", "tag", op.tag);

  auto componentInstance = m_registry->findByTag(op.tag);
  if (componentInstance == nullptr) {
    LOG(WARNING) << "[DirectNodeManager::updateProps] Component not found, tag="
                 << op.tag;
    return;
  }

  DLOG(INFO) << "[DirectNodeManager::updateProps] componentName="
             << componentInstance->getComponentName() << ", tag=" << op.tag;

  if (op.props) {
    // 保存旧的 Props 用于比较
    auto oldProps = componentInstance->getProps();

    // 更新 Props
    LOG(INFO) << "[MeasureDiag] updateProps tag=" << op.tag
              << " name=" << componentInstance->getComponentName()
              << " BEGIN";
    componentInstance->setProps(op.props);
    LOG(INFO) << "[MeasureDiag] updateProps tag=" << op.tag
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
        LOG(INFO) << "[MeasureDiag] tag=" << op.tag
                  << " non-layout props only, skipping layout recalculation";
        componentInstance->finalizeUpdates();
        return;
      }
      try {
        auto& arkNode = componentInstance->getLocalRootArkUINode();

        // 1. 重新应用布局属性
        bool isScrollView =
            (componentInstance->getComponentName() == "ScrollView");
        LOG(INFO) << "[MeasureDiag] tag=" << op.tag << " applyMargin";
        DirectNodeLayoutHelper::applyMarginToNode(arkNode, *viewProps);

        if (isScrollView) {
          LOG(INFO) << "[MeasureDiag] tag=" << op.tag
                    << " applyFlexItem(ScrollView)";
          DirectNodeLayoutHelper::applyFlexItemPropertiesToNode(
              arkNode, *viewProps);
        } else {
          LOG(INFO) << "[MeasureDiag] tag=" << op.tag
                    << " applyPadding+FlexItem+FlexContainer";
          DirectNodeLayoutHelper::applyPaddingToNode(arkNode, *viewProps);
          // [方案变更] 传入 isCustomNode=true，跳过对 CustomNode 无效的 ArkUI Flex 属性
          DirectNodeLayoutHelper::applyFlexItemPropertiesToNode(
              arkNode, *viewProps, /*isCustomNode=*/true);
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
          LOG(INFO) << "[MeasureDiag] tag=" << op.tag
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
          LOG(INFO) << "[MeasureDiag] tag=" << op.tag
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

    // [Animation fix] 子节点布局属性变更后，通知父容器重新测量+布局。
    // 父 CustomNode 的 selfIdealSize 会阻断脏传播，因此必须显式 markDirty。
    // 这确保当绿色 box 的 width 通过 JS 动画变化时，
    // 父容器会重新计算 flex 布局，橙色 box（flex:1）能正确调整尺寸。
    // auto parent = componentInstance->getParent().lock();
    // if (parent) {
    //   try {
    //     auto& parentArkNode = parent->getLocalRootArkUINode();
    //     parentArkNode.markDirty();
    //     LOG(INFO) << "[MeasureDiag] tag=" << op.tag
    //               << " marked parent (tag=" << parent->getTag()
    //               << ") as dirty for re-measure";
    //   } catch (const std::exception& e) {
    //     LOG(WARNING) << "[MeasureDiag] tag=" << op.tag
    //                  << " failed to markDirty parent: " << e.what();
    //   }
    // }

    componentInstance->finalizeUpdates();
  }
}

void DirectNodeManager::updateState(const DirectNodeOp& op) {
  facebook::react::SystraceSection s(
      "DirectNodeManager::updateState", "tag", op.tag);

  auto componentInstance = m_registry->findByTag(op.tag);
  if (componentInstance == nullptr) {
    LOG(WARNING) << "[DirectNodeManager::updateState] Component not found, tag="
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
    LOG(WARNING)
        << "[DirectNodeManager::appendChild] Parent not found, parentTag="
        << op.parentTag;
    return;
  }
  if (childInstance == nullptr) {
    LOG(WARNING)
        << "[DirectNodeManager::appendChild] Child not found, childTag="
        << op.tag;
    return;
  }

  // 🔥 打印父子组件信息
  LOG(INFO) << "[DirectNodeManager::appendChild] parent="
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
      LOG(INFO) << "[DirectNodeManager::appendChild] SKIPPED duplicate: child tag="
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
    LOG(WARNING)
        << "[DirectNodeManager::insertChild] Component not found, parentTag="
        << op.parentTag << ", childTag=" << op.tag;
    return;
  }

  // 🔥 打印父子组件信息
  LOG(INFO) << "[DirectNodeManager::insertChild] parent="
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
    LOG(WARNING)
        << "[DirectNodeManager::removeChild] Component not found, parentTag="
        << op.parentTag << ", childTag=" << op.tag;
    return;
  }

  // 🔥 打印父子组件信息
  LOG(INFO) << "[DirectNodeManager::removeChild] parent="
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
    LOG(INFO) << "[DirectNodeManager::deleteNode] componentName="
              << componentInstance->getComponentName() << ", tag=" << op.tag;
  } else {
    LOG(WARNING) << "[DirectNodeManager::deleteNode] Component not found, tag="
                 << op.tag;
  }

  m_registry->deleteByTag(op.tag);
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

  LOG(INFO) << "[DirectNodeManager] removeStaleRootChildren: surfaceId="
            << surfaceId << ", existing=" << existingChildren.size()
            << ", newConcrete=" << newChildTags.size()
            << ", stale=" << staleChildren.size();

  for (const auto& staleChild : staleChildren) {
    LOG(INFO) << "[DirectNodeManager] Stale child: tag="
              << staleChild->getTag()
              << " name=" << staleChild->getComponentName();

    // 1. 从根节点移除（分离 ArkUI 节点树）
    m_opQueue->pushRemoveChild(surfaceId, staleChild->getTag());

    // 2. 递归收集所有后代节点的 tag（后序遍历：孩子先于父亲）
    std::vector<facebook::react::Tag> tagsToDelete;
    std::function<void(ComponentInstance::Shared)> collectAll;
    collectAll = [&](ComponentInstance::Shared inst) {
      if (!inst) {
        return;
      }
      for (const auto& c : inst->getChildren()) {
        collectAll(c);
      }
      tagsToDelete.push_back(inst->getTag());
    };
    collectAll(staleChild);

    // 3. 队列化删除（后序 = 先删叶子再删父亲）
    for (auto tag : tagsToDelete) {
      m_opQueue->pushDelete(tag);
    }

    LOG(INFO) << "[DirectNodeManager] Queued delete for "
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

    LOG(INFO) << "[DirectNodeManager] removeStaleChildren: parentTag="
              << parentTag
              << ", existing=" << existingChildren.size()
              << ", expected=" << expectedChildren.size()
              << ", stale=" << staleChildren.size();

    for (const auto& staleChild : staleChildren) {
      LOG(INFO) << "[DirectNodeManager] Stale child: tag="
                << staleChild->getTag()
                << " name=" << staleChild->getComponentName()
                << " in parent=" << parentTag;

      // 1. 从父节点移除（分离 ArkUI 节点树）
      m_opQueue->pushRemoveChild(parentTag, staleChild->getTag());

      // 2. 递归收集所有后代节点的 tag（后序遍历：孩子先于父亲）
      std::vector<facebook::react::Tag> tagsToDelete;
      std::function<void(ComponentInstance::Shared)> collectAll;
      collectAll = [&](ComponentInstance::Shared inst) {
        if (!inst) {
          return;
        }
        for (const auto& c : inst->getChildren()) {
          collectAll(c);
        }
        tagsToDelete.push_back(inst->getTag());
      };
      collectAll(staleChild);

      // 3. 队列化删除（后序 = 先删叶子再删父亲）
      for (auto tag : tagsToDelete) {
        m_opQueue->pushDelete(tag);
      }

      LOG(INFO) << "[DirectNodeManager] Queued delete for "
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

  LOG(INFO) << "[DirectBinding] onConstraintsChanged called:"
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
    LOG(INFO)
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
    LOG(WARNING)
        << "[DirectBinding] updateRootNodeConstraints: root not found, surfaceId="
        << surfaceId;
    return;
  }

  LOG(INFO) << "[DirectBinding] updateRootNodeConstraints:"
            << " surfaceId=" << surfaceId << " newSize=" << maxWidth << "x"
            << maxHeight;

  // 辅助函数：获取背景色的 RGBA 字符串
  auto getBackgroundColorString =
      [](const ComponentInstance::Shared& instance) -> std::string {
    auto props = instance->getProps();
    if (!props) {
      return "no_props";
    }
    auto viewProps =
        std::dynamic_pointer_cast<const facebook::react::ViewProps>(props);
    if (!viewProps) {
      return "not_view_props";
    }
    auto bgColor = viewProps->backgroundColor;
    if (!bgColor) {
      return "undefined";
    }
    uint8_t r = facebook::react::redFromColor(bgColor);
    uint8_t g = facebook::react::greenFromColor(bgColor);
    uint8_t b = facebook::react::blueFromColor(bgColor);
    uint8_t a = facebook::react::alphaFromColor(bgColor);
    std::ostringstream oss;
    oss << "rgba(" << (int)r << "," << (int)g << "," << (int)b << "," << (int)a
        << ")";
    return oss.str();
  };

  try {
    auto& arkNode = rootInstance->getLocalRootArkUINode();

    // ========== 调试日志：打印节点信息 ==========
    LOG(INFO) << "[DirectBinding] DEBUG - Root Node Info:"
              << " tag=" << rootInstance->getTag()
              << " componentName=" << rootInstance->getComponentName()
              << " uniqueId=" << arkNode.getUniqueId()
              << " backgroundColor=" << getBackgroundColorString(rootInstance);

    // 打印当前节点的 layoutMetrics
    auto currentMetrics = rootInstance->getLayoutMetrics();
    LOG(INFO) << "[DirectBinding] DEBUG - Root Node Layout:"
              << " origin=(" << currentMetrics.frame.origin.x << ", "
              << currentMetrics.frame.origin.y << ")"
              << " size=(" << currentMetrics.frame.size.width << "x"
              << currentMetrics.frame.size.height << ")"
              << " pointScaleFactor=" << currentMetrics.pointScaleFactor;

    // 打印子节点信息
    const auto& children = rootInstance->getChildren();
    LOG(INFO) << "[DirectBinding] DEBUG - Root has " << children.size()
              << " children";
    for (size_t i = 0; i < children.size() && i < 5; ++i) { // 最多打印5个子节点
      auto child = children[i];
      if (child) {
        auto childMetrics = child->getLayoutMetrics();
        LOG(INFO) << "[DirectBinding] DEBUG - Child[" << i << "]:"
                  << " tag=" << child->getTag()
                  << " componentName=" << child->getComponentName()
                  << " origin=(" << childMetrics.frame.origin.x << ", "
                  << childMetrics.frame.origin.y << ")"
                  << " size=(" << childMetrics.frame.size.width << "x"
                  << childMetrics.frame.size.height << ")"
                  << " backgroundColor=" << getBackgroundColorString(child);

        // 尝试获取子节点的 ArkUINode 并打印其 UniqueId
        try {
          auto& childArkNode = child->getLocalRootArkUINode();
          LOG(INFO) << "[DirectBinding] DEBUG - Child[" << i
                    << "] uniqueId=" << childArkNode.getUniqueId();
        } catch (...) {
          LOG(INFO) << "[DirectBinding] DEBUG - Child[" << i
                    << "] has no ArkUINode";
        }

        // 递归打印子节点的子节点（仅第一层）
        const auto& grandChildren = child->getChildren();
        if (!grandChildren.empty()) {
          LOG(INFO) << "[DirectBinding] DEBUG - Child[" << i << "] has "
                    << grandChildren.size() << " grandchildren";
          for (size_t j = 0; j < grandChildren.size() && j < 3;
               ++j) { // 最多打印3个孙节点
            auto grandChild = grandChildren[j];
            if (grandChild) {
              auto grandChildMetrics = grandChild->getLayoutMetrics();
              LOG(INFO) << "[DirectBinding] DEBUG - GrandChild[" << i << "]["
                        << j << "]:"
                        << " tag=" << grandChild->getTag()
                        << " componentName=" << grandChild->getComponentName()
                        << " origin=(" << grandChildMetrics.frame.origin.x
                        << ", " << grandChildMetrics.frame.origin.y << ")"
                        << " size=(" << grandChildMetrics.frame.size.width
                        << "x" << grandChildMetrics.frame.size.height << ")"
                        << " backgroundColor="
                        << getBackgroundColorString(grandChild);
            }
          }
        }
      }
    }

    // 打印父节点信息
    auto parentWeak = rootInstance->getParent();
    auto parent = parentWeak.lock();
    if (parent) {
      LOG(INFO) << "[DirectBinding] DEBUG - Root has parent:"
                << " tag=" << parent->getTag()
                << " componentName=" << parent->getComponentName()
                << " backgroundColor=" << getBackgroundColorString(parent);
    } else {
      LOG(INFO)
          << "[DirectBinding] DEBUG - Root has no parent (as expected for root)";
    }
    // ========== 调试日志结束 ==========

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

    LOG(INFO)
        << "[DirectBinding] Root node constraints updated successfully, markDirty called";
  } catch (const std::exception& e) {
    LOG(ERROR) << "[DirectBinding] updateRootNodeConstraints exception: "
               << e.what();
  }
}

void DirectNodeManager::syncLayoutMetricsFromArkUI(
    facebook::react::SurfaceId surfaceId,
    float pixelRatio) {
  facebook::react::SystraceSection s(
      "DirectNodeManager::syncLayoutMetricsFromArkUI");

  LOG(INFO) << "[DirectBinding] syncLayoutMetricsFromArkUI:"
            << " surfaceId=" << surfaceId << " pixelRatio=" << pixelRatio;

  // 遍历 Registry 中所有属于此 Surface 的组件
  // 注意：ComponentInstanceRegistry 可能没有直接的遍历接口
  // 这里采用从根节点递归遍历子树的方式

  auto rootInstance = m_registry->findByTag(surfaceId);
  if (rootInstance == nullptr) {
    LOG(WARNING)
        << "[DirectBinding] syncLayoutMetricsFromArkUI: root not found";
    return;
  }

  // 递归同步所有子节点的布局信息
  std::function<void(ComponentInstance::Shared)> syncRecursive;
  syncRecursive =
      [this, pixelRatio, &syncRecursive](ComponentInstance::Shared instance) {
        if (instance == nullptr) {
          return;
        }

        // 同步当前节点
        syncSingleNodeLayout(instance, pixelRatio);

        // 递归处理子节点
        for (const auto& child : instance->getChildren()) {
          syncRecursive(child);
        }
      };

  // 从根节点开始递归
  syncRecursive(rootInstance);

  LOG(INFO) << "[DirectBinding] syncLayoutMetricsFromArkUI completed";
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

      LOG(INFO) << "[DirectBinding] Updated layout for tag="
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
    LOG(ERROR) << "[DirectBinding] syncSingleNodeLayout exception for tag="
               << componentInstance->getTag() << ": " << e.what();
  }
}

// ========== 方案 A：selfIdealSize 注入 ==========

void DirectNodeManager::setSelfIdealSizeForContainers(
    facebook::react::SurfaceId surfaceId) {
  auto rootInstance = m_registry->findByTag(surfaceId);
  if (!rootInstance) {
    LOG(WARNING) << "[MeasureBoundary] root instance not found for surfaceId="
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

  LOG(INFO) << "[MeasureBoundary] setSelfIdealSizeForContainers START, surfaceId="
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
    const std::string indent(depth * 2, ' ');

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
        LOG(INFO) << "[MeasureBoundary]" << indent << " SET tag=" << tag
                  << " name=" << instance->getComponentName()
                  << " size=" << size.width << "x" << size.height
                  << " children=" << childrenCount << " depth=" << depth;
      } catch (const std::exception& e) {
        LOG(WARNING) << "[MeasureBoundary]" << indent << " FAILED tag=" << tag
                     << " name=" << instance->getComponentName()
                     << " error=" << e.what();
      }
    } else if (childrenCount > 0 && (size.width <= 0 || size.height <= 0)) {
      // 有子节点但尺寸为0，加入待重试列表
      pendingCount++;
      pendingNodes.insert(tag);
      skipCount++;
      LOG(INFO) << "[MeasureBoundary]" << indent << " PENDING tag=" << tag
                << " name=" << instance->getComponentName()
                << " size=" << size.width << "x" << size.height
                << " children=" << childrenCount << " depth=" << depth
                << " (will retry later)";
    } else {
      skipCount++;
      LOG(INFO) << "[MeasureBoundary]" << indent << " SKIP tag=" << tag
                << " name=" << instance->getComponentName()
                << " reason=no_children depth=" << depth;
    }

    for (const auto& child : instance->getChildren()) {
      setIdealSize(child, depth + 1);
    }
  };

  setIdealSize(rootInstance, 0);

  LOG(INFO) << "[MeasureBoundary] setSelfIdealSizeForContainers DONE, surfaceId="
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
    LOG(INFO) << "[MeasureBoundary] Scheduling retry " << m_selfIdealSizeRetryCount
              << "/" << MAX_SELFIDEALSIZE_RETRY
              << " for " << pendingNodes.size() << " pending nodes";

    // 延迟 2000ms 后重试 - 使用异步线程 sleep 然后调度到主线程
    auto weakSelf = weak_from_this();
    std::thread([weakSelf, surfaceId]() {
      std::this_thread::sleep_for(std::chrono::milliseconds(2000));
      auto self = weakSelf.lock();
      if (!self) return;
      self->m_taskExecutor->runTask(TaskThread::MAIN, [self, surfaceId]() {
        LOG(INFO) << "[MeasureBoundary] Retry task running after 2000ms";
        self->setSelfIdealSizeForContainers(surfaceId);
      });
    }).detach();
  } else if (pendingNodes.size() > 0) {
    LOG(WARNING) << "[MeasureBoundary] Max retry reached, " << pendingNodes.size()
                 << " nodes still pending";
  } else {
    LOG(INFO) << "[MeasureBoundary] All container nodes processed successfully!";
  }
}

void DirectNodeManager::checkAndRunSelfIdealSizeInjection() {
  LOG(INFO) << "[MeasureBoundary] checkAndRunSelfIdealSizeInjection ENTER, m_layoutConstraints.size="
            << m_layoutConstraints.size();

  // 获取当前所有 surface 的节点数量
  for (auto& [surfaceId, _] : m_layoutConstraints) {
    auto rootInstance = m_registry->findByTag(surfaceId);
    LOG(INFO) << "[MeasureBoundary] Checking surfaceId=" << surfaceId
              << " rootInstance=" << (rootInstance ? "valid" : "null");
    if (!rootInstance) {
      LOG(WARNING) << "[MeasureBoundary] Root instance not found for surfaceId=" << surfaceId;
      continue;
    }

    // 计算当前节点总数（递归遍历）
    size_t currentNodeCount = 0;
    std::function<void(ComponentInstance::Shared, int)> countNodes;
    countNodes = [&countNodes, &currentNodeCount](ComponentInstance::Shared instance, int depth) {
      if (!instance) return;
      currentNodeCount++;
      for (const auto& child : instance->getChildren()) {
        countNodes(child, depth + 1);
      }
    };
    countNodes(rootInstance, 0);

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

    LOG(INFO) << "[MeasureBoundary] Stability check: surfaceId=" << surfaceId
              << " currentCount=" << currentNodeCount << " lastCount=" << lastCount
              << " change=" << change << " threshold=" << NODE_COUNT_CHANGE_THRESHOLD
              << " stableCount=" << currentStableCount << "/" << STABLE_FLUSH_THRESHOLD;

    // 更新节点数量记录
    m_lastNodeCount[surfaceId] = currentNodeCount;

    // 检查是否稳定
    if (change <= NODE_COUNT_CHANGE_THRESHOLD) {
      // 节点变化小于阈值，增加稳定计数
      m_stableFlushCount[surfaceId]++;
      LOG(INFO) << "[MeasureBoundary] Stable flush count incremented: " << m_stableFlushCount[surfaceId]
                << "/" << STABLE_FLUSH_THRESHOLD;

      // 达到稳定阈值，执行 selfIdealSize 注入
      if (m_stableFlushCount[surfaceId] >= STABLE_FLUSH_THRESHOLD) {
        LOG(INFO) << "[MeasureBoundary] Component tree stable, running selfIdealSize injection NOW!";
        m_selfIdealSizeInitialized = true;

        // 延迟到下一帧执行：确保当前帧所有布局计算完毕
        auto weakSelf = weak_from_this();
        m_taskExecutor->runTask(TaskThread::MAIN, [weakSelf]() {
          auto self = weakSelf.lock();
          if (!self) {
            LOG(ERROR) << "[MeasureBoundary] Self is null in delayed task!";
            return;
          }
          LOG(INFO) << "[MeasureBoundary] Delayed task running, constraints count="
                    << self->m_layoutConstraints.size();
          for (auto& [sid, _] : self->m_layoutConstraints) {
            self->setSelfIdealSizeForContainers(sid);
          }
        });
      }
    } else {
      // 节点变化较大，重置稳定计数
      m_stableFlushCount[surfaceId] = 0;
      LOG(INFO) << "[MeasureBoundary] Node count changed significantly (change=" << change
                << ">threshold=" << NODE_COUNT_CHANGE_THRESHOLD << "), reset stable count";
    }
  }

  LOG(INFO) << "[MeasureBoundary] checkAndRunSelfIdealSizeInjection EXIT";
}

} // namespace rnoh

/**
 * Copyright (c) 2024 Huawei Technologies Co., Ltd.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include "DirectNodeManager.h"
#include "DirectNodeLayoutHelper.h"
#include <cxxreact/SystraceSection.h>
#include <glog/logging.h>
#include <react/renderer/components/view/ViewProps.h>
#include <react/renderer/graphics/Color.h>
#include <sstream>
#include <iomanip>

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
      tag, surfaceId, componentName, componentHandle,
      std::move(props), std::move(state), std::move(eventEmitter));
  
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
  
  m_unsubscribeUITicker = m_uiTicker->subscribe(
      [weakSelf = weak_from_this(),
       weakTaskExecutor = std::weak_ptr<TaskExecutor>(m_taskExecutor)]
      (auto recentVSyncTimestamp) {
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
      break;  // 队列已空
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
          goto exit_loop;  // 跳出外层循环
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
    DLOG(INFO) << "DirectNodeManager::onUITick: Created " 
               << processedThisTick << " components this tick (unlimited mode)";
  }
}

bool DirectNodeManager::shouldPauseToAvoidBlockingMainThread(
    UITicker::Timestamp recentVSyncTimestamp) {
  // 🔥 v3.18 优化：固定 4ms 预算（120Hz 下约半帧，60Hz 下约 1/4 帧）
  // 这样在高刷新率下能更充分利用帧时间，低刷新率下更保守
  auto timeUsed = std::chrono::steady_clock::now() - recentVSyncTimestamp;
  auto targetTime = std::chrono::nanoseconds(TARGET_FRAME_TIME_NS);
  
  // 如果已经使用超过 4ms，暂停处理，留出时间给其他主线程任务
  return timeUsed >= targetTime;
}

void DirectNodeManager::recordFrameUsage(UITicker::Timestamp recentVSyncTimestamp) {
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
  float usageRatio = static_cast<float>(timeUsed.count()) / FRAME_DURATION.count();
  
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
    DLOG(INFO) << "DirectNodeManager: Frame usage low (" 
               << (avgUsage * 100) << "%), 4ms budget is sufficient";
  }
}

void DirectNodeManager::scheduleFlush(facebook::react::SurfaceId surfaceId) {
  auto weakSelf = weak_from_this();

  m_taskExecutor->runTask(TaskThread::MAIN, [weakSelf, surfaceId]() {
    if (auto self = weakSelf.lock()) {
      facebook::react::SystraceSection s(
          "DirectNodeManager::scheduledFlush", "surfaceId", surfaceId);
      self->flushOperations();
    }
  });
}

float DirectNodeManager::getPointScaleFactor() const {
  if (m_displayMetricsManager) {
    try {
      auto displayMetrics = m_displayMetricsManager->getDisplayMetrics();
      float scale = displayMetrics.windowPhysicalPixels.scale;

      LOG(INFO) << "[DirectBinding Scale] getPointScaleFactor: raw scale=" << scale
                << " windowPhysicalPixels: width=" << displayMetrics.windowPhysicalPixels.width
                << " height=" << displayMetrics.windowPhysicalPixels.height
                << " fontScale=" << displayMetrics.windowPhysicalPixels.fontScale
                << " densityDpi=" << displayMetrics.windowPhysicalPixels.densityDpi;

      // 防护：scale 应该是合理的像素密度比（通常在 1.0 到 10.0 之间）
      // 如果 scale 值异常大（比如 > 10），可能是单位错误，需要修正
      if (scale > 0 && scale <= 10.0f) {
        LOG(INFO) << "[DirectBinding Scale] using scale=" << scale;
        return scale;
      } else if (scale > 10.0f) {
        // 可能是 densityDPI (如 350, 480) 被误用，尝试转换
        // 标准基准密度是 160 DPI
        LOG(WARNING) << "DirectNodeManager::getPointScaleFactor: scale value seems too large ("
                     << scale << "), might be densityDPI. Using default 3.5";
        return 3.5f;  // 使用常见的默认值
      }
    } catch (const std::exception& e) {
      LOG(ERROR) << "[DirectBinding Scale] exception: " << e.what();
    }
  } else {
    LOG(WARNING) << "[DirectBinding Scale] m_displayMetricsManager is null";
  }

  // 降级方案：使用默认估算值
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
              << ", remainingCreates=" << remainingCreates
              << ", hitRate=" << (asyncCreated > 0 ? 
                  (asyncCreated * 100 / (asyncCreated + remainingCreates)) : 0) << "%";
  }

  for (const auto& op : operations) {
    handleOperation(op);
  }
}

void DirectNodeManager::handleOperation(const DirectNodeOp& op) {
  // 🔥 统一日志：打印所有操作的基本信息
  std::string opTypeName;
  switch (op.type) {
    case DirectNodeOpType::CREATE:
      opTypeName = "CREATE";
      LOG(INFO) << "[DirectNodeManager::handleOperation] op=" << opTypeName
                << ", componentName=" << op.componentName
                << ", tag=" << op.tag;
      createNode(op);
      break;
    case DirectNodeOpType::UPDATE_PROPS:
      opTypeName = "UPDATE_PROPS";
      LOG(INFO) << "[DirectNodeManager::handleOperation] op=" << opTypeName
                << ", tag=" << op.tag;
      updateProps(op);
      break;
    case DirectNodeOpType::UPDATE_STATE:
      opTypeName = "UPDATE_STATE";
      LOG(INFO) << "[DirectNodeManager::handleOperation] op=" << opTypeName
                << ", tag=" << op.tag;
      updateState(op);
      break;
    case DirectNodeOpType::APPEND_CHILD:
      opTypeName = "APPEND_CHILD";
      LOG(INFO) << "[DirectNodeManager::handleOperation] op=" << opTypeName
                << ", parentTag=" << op.parentTag
                << ", childTag=" << op.tag;
      appendChild(op);
      break;
    case DirectNodeOpType::INSERT_CHILD:
      opTypeName = "INSERT_CHILD";
      LOG(INFO) << "[DirectNodeManager::handleOperation] op=" << opTypeName
                << ", parentTag=" << op.parentTag
                << ", childTag=" << op.tag
                << ", index=" << op.index;
      insertChild(op);
      break;
    case DirectNodeOpType::REMOVE_CHILD:
      opTypeName = "REMOVE_CHILD";
      LOG(INFO) << "[DirectNodeManager::handleOperation] op=" << opTypeName
                << ", parentTag=" << op.parentTag
                << ", childTag=" << op.tag;
      removeChild(op);
      break;
    case DirectNodeOpType::DELETE:
      opTypeName = "DELETE";
      LOG(INFO) << "[DirectNodeManager::handleOperation] op=" << opTypeName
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
    oss << "rgba(" << static_cast<int>(red) << ","
        << static_cast<int>(green) << ","
        << static_cast<int>(blue) << ","
        << static_cast<int>(alpha) << ") [0x"
        << std::hex << std::setfill('0') << std::setw(8) << colorValue << "]";
    bgColorStr = oss.str();
  }

  // Unit 枚举: Undefined=0, Point=1, Percent=2, Auto=3
  LOG(INFO) << "[DirectBinding Props] tag=" << tag
            << " component=" << componentName
            << " | bgColor=" << bgColorStr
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
    auto viewProps = std::dynamic_pointer_cast<const facebook::react::ViewProps>(op.props);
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

  auto viewProps = std::dynamic_pointer_cast<const facebook::react::ViewProps>(op.props);
  if (!viewProps) {
    return;
  }

  LOG(INFO) << "[DirectBinding Layout] === START tag=" << op.tag << " component=" << op.componentName << " ===";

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
  bool isAbsolutePosition = (yogaStyle.positionType() == facebook::yoga::PositionType::Absolute);

  LOG(INFO) << "[DirectBinding Layout] tag=" << op.tag
            << " | width: explicit=" << (hasExplicitWidth ? "Y" : "N")
            << " percent=" << (hasPercentWidth ? "Y" : "N")
            << " | height: explicit=" << (hasExplicitHeight ? "Y" : "N")
            << " percent=" << (hasPercentHeight ? "Y" : "N")
            << " | flex=" << (hasFlex ? flex.unwrap() : 0)
            << " flexGrow=" << (hasFlexGrow ? flexGrow.unwrap() : 0)
            << " | absolute=" << (isAbsolutePosition ? "Y" : "N");

  // ========== 第2步：根据尺寸来源选择布局策略 ==========

  // 情况1：绝对定位 - 需要设置具体的尺寸和位置
  if (isAbsolutePosition) {
    LOG(INFO) << "[DirectBinding Layout] tag=" << op.tag << " -> BRANCH: Absolute Position";

    // 计算布局
    facebook::react::Size parentSize = {0, 0};
    auto rootInstance = m_registry->findByTag(op.surfaceId);
    if (rootInstance) {
      parentSize = rootInstance->getLayoutMetrics().frame.size;
    }

    auto layoutMetrics = DirectNodeLayoutHelper::calculateLayoutMetrics(*viewProps, parentSize);
    const float scaleFactor = getPointScaleFactor();

    // 设置 setLayout（触发 onLayoutChanged -> setLayoutRect）
    facebook::react::LayoutMetrics sizeMetrics = layoutMetrics;
    sizeMetrics.pointScaleFactor = scaleFactor;
    componentInstance->setLayout(sizeMetrics);

    LOG(INFO) << "[DirectBinding Layout] tag=" << op.tag
              << " setLayout: size=" << layoutMetrics.frame.size.width << "x" << layoutMetrics.frame.size.height
              << " origin=" << layoutMetrics.frame.origin.x << "," << layoutMetrics.frame.origin.y;
  }
  // 情况2：有明确的固定尺寸 - 只设置尺寸，不设置位置
  // 注意：不能用 setLayoutRect，因为它会强制设置位置为 (0,0)
  // 这会覆盖父容器的 justifyContent/alignItems 居中效果
  // 同样，也不能调用 setLayout()，因为它内部会调用 onLayoutChanged -> setLayoutRect
  else if (hasExplicitWidth && hasExplicitHeight) {
    LOG(INFO) << "[DirectBinding Layout] tag=" << op.tag << " -> BRANCH: Explicit Size";

    float width = widthDim.value().unwrap();
    float height = heightDim.value().unwrap();

    // 只设置尺寸，让父容器的布局属性决定位置
    arkNode.setSize({width, height});

    // 注意：这里不能调用 componentInstance->setLayout()
    // 因为 setLayout 会触发 onLayoutChanged -> setLayoutRect，将位置设为 (0,0)
    // 只更新内部的 layoutMetrics 缓存（如果需要的话）

    LOG(INFO) << "[DirectBinding Layout] tag=" << op.tag
              << " setSize: " << width << "x" << height;
  }
  // 情况3：百分比尺寸 - 只设置 NODE_WIDTH_PERCENT / NODE_HEIGHT_PERCENT
  else if (hasPercentWidth || hasPercentHeight) {
    LOG(INFO) << "[DirectBinding Layout] tag=" << op.tag << " -> BRANCH: Percent Size";

    if (hasPercentWidth) {
      float percentValue = widthDim.value().unwrap();
      arkNode.setWidthPercent(percentValue);
      LOG(INFO) << "[DirectBinding Layout] tag=" << op.tag << " setWidthPercent=" << percentValue;
    }
    if (hasPercentHeight) {
      float percentValue = heightDim.value().unwrap();
      arkNode.setHeightPercent(percentValue);
      LOG(INFO) << "[DirectBinding Layout] tag=" << op.tag << " setHeightPercent=" << percentValue;
    }
  }
  // 情况4：flex 布局（无明确尺寸）- 只设置百分比 100%
  else if (hasFlex || hasFlexGrow) {
    LOG(INFO) << "[DirectBinding Layout] tag=" << op.tag << " -> BRANCH: Flex (no explicit size)";

    // 只设置百分比尺寸，让 ArkUI 自动计算
    arkNode.setWidthPercent(1.0f);
    arkNode.setHeightPercent(1.0f);

    float flexValue = hasFlex ? flex.unwrap() : flexGrow.unwrap();
    arkNode.setFlexGrow(flexValue);

    LOG(INFO) << "[DirectBinding Layout] tag=" << op.tag
              << " setWidthPercent=100% setHeightPercent=100% setFlexGrow=" << flexValue;
  }
  // 情况5：无尺寸定义（自动尺寸）- 只设置百分比 100%，让内容撑开
  else {
    LOG(INFO) << "[DirectBinding Layout] tag=" << op.tag << " -> BRANCH: Auto Size (no explicit size)";

    // 无明确尺寸，使用百分比 100% 填满父容器
    arkNode.setWidthPercent(1.0f);
    arkNode.setHeightPercent(1.0f);

    LOG(INFO) << "[DirectBinding Layout] tag=" << op.tag << " setWidthPercent=100% setHeightPercent=100%";
  }

  // ========== 第3步：应用通用布局属性 ==========
  try {
    // 应用 margin 和 padding
    DirectNodeLayoutHelper::applyMarginToNode(arkNode, *viewProps);
    DirectNodeLayoutHelper::applyPaddingToNode(arkNode, *viewProps);

    // 应用 flex 子项属性（flexGrow, flexShrink, flexBasis, alignSelf）
    DirectNodeLayoutHelper::applyFlexItemPropertiesToNode(arkNode, *viewProps);
    // 应用 flex 容器属性（flexDirection, alignItems, justifyContent 等）
    DirectNodeLayoutHelper::applyFlexContainerPropertiesToNode(arkNode, *viewProps);

    // 设置 clip 属性
    if (viewProps->yogaStyle.overflow() != facebook::yoga::Overflow::Scroll) {
      arkNode.setClip(false);
    }

    LOG(INFO) << "[DirectBinding Layout] tag=" << op.tag << " applied margin/padding/flexLayout";
    LOG(INFO) << "[DirectBinding Layout] === END tag=" << op.tag << " ===";
  } catch (const std::exception& e) {
    LOG(ERROR) << "[DirectBinding Layout] tag=" << op.tag << " EXCEPTION: " << e.what();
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
  auto componentInstance = m_factory->create(op.tag, op.componentHandle, op.componentName);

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
      "DirectNodeManager::createNodeLightweight", "componentName", op.componentName);

  // 检查是否已存在
  if (m_registry->findByTag(op.tag) != nullptr) {
    return false;
  }

  // 直接创建 ComponentInstance
  auto componentInstance = m_factory->create(op.tag, op.componentHandle, op.componentName);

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

  // 使用 DirectNodeLayoutHelper 计算和应用布局
  if (!op.props) {
    componentInstance->finalizeUpdates();
    return;
  }
  
  auto viewProps = std::dynamic_pointer_cast<const facebook::react::ViewProps>(op.props);
  if (!viewProps) {
    componentInstance->finalizeUpdates();
    return;
  }
  
  // 计算 LayoutMetrics
  facebook::react::Size parentSize = {0, 0};
  
  // 尝试获取 RootView 的尺寸作为参考
  auto rootInstance = m_registry->findByTag(op.surfaceId);
  if (rootInstance) {
    parentSize = rootInstance->getLayoutMetrics().frame.size;
  }
  
  auto layoutMetrics = DirectNodeLayoutHelper::calculateLayoutMetrics(
      *viewProps, parentSize);
  
  // 检查是否是 flex 容器
  auto& yogaStyle = viewProps->yogaStyle;
  auto flexGrow = yogaStyle.flexGrow();
  auto flex = yogaStyle.flex();
  
  bool hasFlexGrow = flexGrow.isDefined() && flexGrow.unwrap() > 0;
  bool hasFlex = flex.isDefined() && flex.unwrap() > 0;
  bool isFlexContainer = hasFlexGrow || hasFlex;
  bool usePercentSize = false;
  
  if (isFlexContainer && 
      layoutMetrics.frame.size.width == 0 && 
      layoutMetrics.frame.size.height == 0) {
    usePercentSize = true;
  }
  
  bool isAbsolutePosition = (yogaStyle.positionType() == facebook::yoga::PositionType::Absolute);
  
  if (!usePercentSize) {
    if (isAbsolutePosition) {
      const float realScaleFactor = getPointScaleFactor();
      
      facebook::react::LayoutMetrics sizeMetrics = layoutMetrics;
      sizeMetrics.frame.origin = {0, 0};
      sizeMetrics.pointScaleFactor = realScaleFactor;
      
      componentInstance->setLayout(sizeMetrics);
      
      auto& arkNode = componentInstance->getLocalRootArkUINode();
      
      arkNode.setSize({
        .width = static_cast<float>(layoutMetrics.frame.size.width),
        .height = static_cast<float>(layoutMetrics.frame.size.height)
      });
      
      arkNode.setOffset(
        static_cast<float>(layoutMetrics.frame.origin.x),
        static_cast<float>(layoutMetrics.frame.origin.y)
      );
      
      arkNode.setClip(false);
      arkNode.setOpacity(1.0f);
      arkNode.setZIndex(1.0f);
    } else {
      facebook::react::LayoutMetrics sizeOnlyMetrics;
      sizeOnlyMetrics.frame.origin = {0, 0};
      sizeOnlyMetrics.frame.size = layoutMetrics.frame.size;
      sizeOnlyMetrics.displayType = facebook::react::DisplayType::Flex;
      sizeOnlyMetrics.pointScaleFactor = 1.0f;
      componentInstance->setLayout(sizeOnlyMetrics);
    }
  } else {
    // 对于百分比尺寸的节点（flex 容器），需要设置一个合理的布局约束
    // 否则 ArkUI 在计算百分比时可能使用错误的默认最大值
    facebook::react::LayoutMetrics flexMetrics;
    flexMetrics.frame.origin = {0, 0};
    flexMetrics.displayType = facebook::react::DisplayType::Flex;

    const float realScaleFactor = getPointScaleFactor();
    flexMetrics.pointScaleFactor = realScaleFactor;

    // 获取合理的容器尺寸：优先使用父容器尺寸，否则使用屏幕尺寸
    float screenWidth = getScreenWidth();
    float screenHeight = getScreenHeight();
    float containerWidth = parentSize.width > 0 ? parentSize.width : screenWidth;
    float containerHeight = parentSize.height > 0 ? parentSize.height : screenHeight;

    if (containerWidth > 0 && containerHeight > 0) {
      flexMetrics.frame.size = {containerWidth, containerHeight};
      componentInstance->setLayout(flexMetrics);
    }
  }
  
  try {
    auto& arkNode = componentInstance->getLocalRootArkUINode();
    DirectNodeLayoutHelper::applyMarginToNode(arkNode, *viewProps);
    DirectNodeLayoutHelper::applyPaddingToNode(arkNode, *viewProps);
    DirectNodeLayoutHelper::applySizeConstraintsToNode(arkNode, *viewProps, parentSize);
    DirectNodeLayoutHelper::applyFlexItemPropertiesToNode(arkNode, *viewProps);
    DirectNodeLayoutHelper::applyFlexContainerPropertiesToNode(arkNode, *viewProps);

    // CustomNode 默认不注册 onMeasure/onLayout 事件，让 ArkUI 自行计算布局

    if (usePercentSize) {
      arkNode.setWidthPercent(100.0f);
      arkNode.setHeightPercent(100.0f);
      float flexValue = hasFlex ? flex.unwrap() : flexGrow.unwrap();
      arkNode.setFlexGrow(flexValue);
      arkNode.setClip(false);
    }

    if (viewProps->yogaStyle.overflow() != facebook::yoga::Overflow::Scroll) {
      arkNode.setClip(false);
    }
  } catch (const std::exception&) {
    // 静默处理布局属性应用失败
  }

  componentInstance->finalizeUpdates();
}

void DirectNodeManager::updateProps(const DirectNodeOp& op) {
  facebook::react::SystraceSection s(
      "DirectNodeManager::updateProps", "tag", op.tag);

  auto componentInstance = m_registry->findByTag(op.tag);
  if (componentInstance == nullptr) {
    LOG(WARNING) << "[DirectNodeManager::updateProps] Component not found, tag=" << op.tag;
    return;
  }

  // 🔥 打印组件信息
  LOG(INFO) << "[DirectNodeManager::updateProps] componentName=" << componentInstance->getComponentName()
            << ", tag=" << op.tag;

  if (op.props) {
    // 保存旧的 Props 用于比较
    auto oldProps = componentInstance->getProps();
    
    // 更新 Props
    componentInstance->setProps(op.props);
    
    // 🔥 重新计算和应用布局（如果是 ViewProps）
    auto viewProps = std::dynamic_pointer_cast<const facebook::react::ViewProps>(op.props);
    if (viewProps) {
      try {
        auto& arkNode = componentInstance->getLocalRootArkUINode();
        
        // 1. 重新应用布局属性
        DirectNodeLayoutHelper::applyMarginToNode(arkNode, *viewProps);
        DirectNodeLayoutHelper::applyPaddingToNode(arkNode, *viewProps);
        DirectNodeLayoutHelper::applyFlexItemPropertiesToNode(arkNode, *viewProps);
        DirectNodeLayoutHelper::applyFlexContainerPropertiesToNode(arkNode, *viewProps);
        
        // 2. 重新计算尺寸和位置
        facebook::react::Size parentSize = {0, 0};
        
        // 尝试获取父容器尺寸
        auto children = componentInstance->getChildren();
        if (!children.empty()) {
          // 如果有子节点，遍历查找父节点
          for (auto tag = 1; tag <= 1000; tag++) {  // 简化：遍历前1000个tag
            auto potentialParent = m_registry->findByTag(tag);
            if (potentialParent) {
              auto parentChildren = potentialParent->getChildren();
              for (const auto& child : parentChildren) {
                if (child->getTag() == op.tag) {
                  parentSize = potentialParent->getLayoutMetrics().frame.size;
                  break;
                }
              }
              if (parentSize.width > 0) break;
            }
          }
        }
        
        auto layoutMetrics = DirectNodeLayoutHelper::calculateLayoutMetrics(
            *viewProps, parentSize);
        
        // 3. 检查是否是绝对定位
        auto& yogaStyle = viewProps->yogaStyle;
        bool isAbsolutePosition = (yogaStyle.positionType() == facebook::yoga::PositionType::Absolute);
        
        if (isAbsolutePosition) {
          // 绝对定位：使用三步法
          const float realScaleFactor = getPointScaleFactor();
          
          facebook::react::LayoutMetrics sizeMetrics = layoutMetrics;
          sizeMetrics.frame.origin = {0, 0};
          sizeMetrics.pointScaleFactor = realScaleFactor;
          componentInstance->setLayout(sizeMetrics);
          
          arkNode.setSize({
            .width = static_cast<float>(layoutMetrics.frame.size.width),
            .height = static_cast<float>(layoutMetrics.frame.size.height)
          });
          
          arkNode.setOffset(
            static_cast<float>(layoutMetrics.frame.origin.x),
            static_cast<float>(layoutMetrics.frame.origin.y)
          );
        } else {
          // 非绝对定位：只更新尺寸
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
    LOG(WARNING) << "[DirectNodeManager::updateState] Component not found, tag=" << op.tag;
    return;
  }

  // 🔥 打印组件信息
  LOG(INFO) << "[DirectNodeManager::updateState] componentName=" << componentInstance->getComponentName()
            << ", tag=" << op.tag;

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
    LOG(WARNING) << "[DirectNodeManager::appendChild] Parent not found, parentTag=" << op.parentTag;
    return;
  }
  if (childInstance == nullptr) {
    LOG(WARNING) << "[DirectNodeManager::appendChild] Child not found, childTag=" << op.tag;
    return;
  }

  // 🔥 打印父子组件信息
  LOG(INFO) << "[DirectNodeManager::appendChild] parent=" << parentInstance->getComponentName()
            << "(tag=" << op.parentTag << ")"
            << ", child=" << childInstance->getComponentName()
            << "(tag=" << op.tag << ")";

  // 建立 ArkUI 父子关系
  parentInstance->insertChild(childInstance, parentInstance->getChildren().size());
  parentInstance->finalizeUpdates();

  // 🔥 新增：如果子节点使用了百分比尺寸，且在创建时父容器尺寸为 0，现在重新计算布局
  auto parentSize = parentInstance->getLayoutMetrics().frame.size;
  if (parentSize.width > 0 && parentSize.height > 0) {
    // 检查子节点是否需要重新计算
    auto& childArkNode = childInstance->getLocalRootArkUINode();
    auto childLayoutMetrics = childInstance->getLayoutMetrics();
    
    // 如果子节点当前尺寸是默认值（1080x1920）或巨大值，说明可能需要重新计算
    bool needsRecalculation = 
        (childLayoutMetrics.frame.size.width >= 1080.0f && 
         childLayoutMetrics.frame.size.height >= 1920.0f);
    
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
    LOG(WARNING) << "[DirectNodeManager::insertChild] Component not found, parentTag=" << op.parentTag
                 << ", childTag=" << op.tag;
    return;
  }

  // 🔥 打印父子组件信息
  LOG(INFO) << "[DirectNodeManager::insertChild] parent=" << parentInstance->getComponentName()
            << "(tag=" << op.parentTag << ")"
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
    LOG(WARNING) << "[DirectNodeManager::removeChild] Component not found, parentTag=" << op.parentTag
                 << ", childTag=" << op.tag;
    return;
  }

  // 🔥 打印父子组件信息
  LOG(INFO) << "[DirectNodeManager::removeChild] parent=" << parentInstance->getComponentName()
            << "(tag=" << op.parentTag << ")"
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
    LOG(INFO) << "[DirectNodeManager::deleteNode] componentName=" << componentInstance->getComponentName()
              << ", tag=" << op.tag;
  } else {
    LOG(WARNING) << "[DirectNodeManager::deleteNode] Component not found, tag=" << op.tag;
  }

  m_registry->deleteByTag(op.tag);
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
      "surfaceId", surfaceId,
      "maxWidth", maxWidth,
      "maxHeight", maxHeight);

  LOG(INFO) << "[DirectBinding] onConstraintsChanged called:"
            << " surfaceId=" << surfaceId
            << " size=" << maxWidth << "x" << maxHeight
            << " pixelRatio=" << pixelRatio
            << " isRTL=" << (isRTL ? "true" : "false");

  // 保存约束信息
  LayoutConstraintsInfo& constraints = m_layoutConstraints[surfaceId];

  // 检查约束是否真正变化
  bool constraintsChanged =
      constraints.maxWidth != maxWidth ||
      constraints.maxHeight != maxHeight ||
      constraints.pixelRatio != pixelRatio ||
      constraints.isRTL != isRTL;

  if (!constraintsChanged) {
    LOG(INFO) << "[DirectBinding] onConstraintsChanged: constraints unchanged, skipping";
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
  m_taskExecutor->runTask(TaskThread::MAIN, [weakSelf, surfaceId, pixelRatio]() {
    auto self = weakSelf.lock();
    if (self == nullptr) {
      return;
    }
    self->syncLayoutMetricsFromArkUI(surfaceId, pixelRatio);
  });
}

void DirectNodeManager::updateRootNodeConstraints(
    facebook::react::SurfaceId surfaceId,
    float maxWidth,
    float maxHeight) {
  facebook::react::SystraceSection s("DirectNodeManager::updateRootNodeConstraints");

  // 查找根节点
  auto rootInstance = m_registry->findByTag(surfaceId);
  if (rootInstance == nullptr) {
    LOG(WARNING) << "[DirectBinding] updateRootNodeConstraints: root not found, surfaceId=" << surfaceId;
    return;
  }

  LOG(INFO) << "[DirectBinding] updateRootNodeConstraints:"
            << " surfaceId=" << surfaceId
            << " newSize=" << maxWidth << "x" << maxHeight;

  // 辅助函数：获取背景色的 RGBA 字符串
  auto getBackgroundColorString = [](const ComponentInstance::Shared& instance) -> std::string {
    auto props = instance->getProps();
    if (!props) {
      return "no_props";
    }
    auto viewProps = std::dynamic_pointer_cast<const facebook::react::ViewProps>(props);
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
    oss << "rgba(" << (int)r << "," << (int)g << "," << (int)b << "," << (int)a << ")";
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
              << " origin=(" << currentMetrics.frame.origin.x << ", " << currentMetrics.frame.origin.y << ")"
              << " size=(" << currentMetrics.frame.size.width << "x" << currentMetrics.frame.size.height << ")"
              << " pointScaleFactor=" << currentMetrics.pointScaleFactor;

    // 打印子节点信息
    const auto& children = rootInstance->getChildren();
    LOG(INFO) << "[DirectBinding] DEBUG - Root has " << children.size() << " children";
    for (size_t i = 0; i < children.size() && i < 5; ++i) {  // 最多打印5个子节点
      auto child = children[i];
      if (child) {
        auto childMetrics = child->getLayoutMetrics();
        LOG(INFO) << "[DirectBinding] DEBUG - Child[" << i << "]:"
                  << " tag=" << child->getTag()
                  << " componentName=" << child->getComponentName()
                  << " origin=(" << childMetrics.frame.origin.x << ", " << childMetrics.frame.origin.y << ")"
                  << " size=(" << childMetrics.frame.size.width << "x" << childMetrics.frame.size.height << ")"
                  << " backgroundColor=" << getBackgroundColorString(child);

        // 尝试获取子节点的 ArkUINode 并打印其 UniqueId
        try {
          auto& childArkNode = child->getLocalRootArkUINode();
          LOG(INFO) << "[DirectBinding] DEBUG - Child[" << i << "] uniqueId=" << childArkNode.getUniqueId();
        } catch (...) {
          LOG(INFO) << "[DirectBinding] DEBUG - Child[" << i << "] has no ArkUINode";
        }

        // 递归打印子节点的子节点（仅第一层）
        const auto& grandChildren = child->getChildren();
        if (!grandChildren.empty()) {
          LOG(INFO) << "[DirectBinding] DEBUG - Child[" << i << "] has " << grandChildren.size() << " grandchildren";
          for (size_t j = 0; j < grandChildren.size() && j < 3; ++j) {  // 最多打印3个孙节点
            auto grandChild = grandChildren[j];
            if (grandChild) {
              auto grandChildMetrics = grandChild->getLayoutMetrics();
              LOG(INFO) << "[DirectBinding] DEBUG - GrandChild[" << i << "][" << j << "]:"
                        << " tag=" << grandChild->getTag()
                        << " componentName=" << grandChild->getComponentName()
                        << " origin=(" << grandChildMetrics.frame.origin.x << ", " << grandChildMetrics.frame.origin.y << ")"
                        << " size=(" << grandChildMetrics.frame.size.width << "x" << grandChildMetrics.frame.size.height << ")"
                        << " backgroundColor=" << getBackgroundColorString(grandChild);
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
      LOG(INFO) << "[DirectBinding] DEBUG - Root has no parent (as expected for root)";
    }
    // ========== 调试日志结束 ==========

    // 更新根节点尺寸
    arkNode.setSize({maxWidth, maxHeight});

    // 标记节点为 dirty，触发 ArkUI 对子树的重新布局计算
    // 这会让 ArkUI 自动对 StackNode 的子节点（包括 CustomNode）进行重布局
    arkNode.markDirty();

    // 更新 layoutMetrics
    facebook::react::LayoutMetrics rootMetrics = rootInstance->getLayoutMetrics();
    rootMetrics.frame.size = {maxWidth, maxHeight};
    rootMetrics.pointScaleFactor = getPointScaleFactor();
    rootInstance->setLayout(rootMetrics);

    LOG(INFO) << "[DirectBinding] Root node constraints updated successfully, markDirty called";
  } catch (const std::exception& e) {
    LOG(ERROR) << "[DirectBinding] updateRootNodeConstraints exception: " << e.what();
  }
}

void DirectNodeManager::syncLayoutMetricsFromArkUI(
    facebook::react::SurfaceId surfaceId,
    float pixelRatio) {
  facebook::react::SystraceSection s("DirectNodeManager::syncLayoutMetricsFromArkUI");

  LOG(INFO) << "[DirectBinding] syncLayoutMetricsFromArkUI:"
            << " surfaceId=" << surfaceId
            << " pixelRatio=" << pixelRatio;

  // 遍历 Registry 中所有属于此 Surface 的组件
  // 注意：ComponentInstanceRegistry 可能没有直接的遍历接口
  // 这里采用从根节点递归遍历子树的方式

  auto rootInstance = m_registry->findByTag(surfaceId);
  if (rootInstance == nullptr) {
    LOG(WARNING) << "[DirectBinding] syncLayoutMetricsFromArkUI: root not found";
    return;
  }

  // 递归同步所有子节点的布局信息
  std::function<void(ComponentInstance::Shared)> syncRecursive;
  syncRecursive = [this, pixelRatio, &syncRecursive](ComponentInstance::Shared instance) {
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

      LOG(INFO) << "[DirectBinding] Updated layout for tag=" << componentInstance->getTag()
                << " size=" << currentMetrics.frame.size.width << "x" << currentMetrics.frame.size.height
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

} // namespace rnoh

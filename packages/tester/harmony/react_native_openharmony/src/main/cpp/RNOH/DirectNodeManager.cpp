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
  if (op.props) {
    // 打印 props 中的尺寸信息
    auto viewProps = std::dynamic_pointer_cast<const facebook::react::ViewProps>(op.props);
    if (viewProps) {
      const auto& yogaStyle = viewProps->yogaStyle;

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

      // Unit 枚举: Undefined=0, Point=1, Percent=2, Auto=3
      LOG(INFO) << "[DirectBinding Props] tag=" << op.tag
                << " component=" << op.componentName
                << " | width: unit=" << static_cast<int>(widthUnit)
                << " defined=" << (widthDefined ? "Y" : "N")
                << " value=" << widthValue
                << " | height: unit=" << static_cast<int>(heightUnit)
                << " defined=" << (heightDefined ? "Y" : "N")
                << " value=" << heightValue
                << " | flex=" << (hasFlex ? flex.unwrap() : 0)
                << " flexGrow=" << (hasFlexGrow ? flexGrow.unwrap() : 0);
    }

    componentInstance->setProps(op.props);
  }
  if (op.state) {
    componentInstance->setState(op.state);
  }
  if (op.eventEmitter) {
    componentInstance->setEventEmitter(op.eventEmitter);
  }

  // 使用 DirectNodeLayoutHelper 计算和应用布局
  if (op.props) {
    auto viewProps = std::dynamic_pointer_cast<const facebook::react::ViewProps>(op.props);
    if (viewProps) {
      LOG(INFO) << "[DirectBinding Layout] === START tag=" << op.tag << " component=" << op.componentName << " ===";

      // 计算 LayoutMetrics
      facebook::react::Size parentSize = {0, 0};

      // 尝试获取 RootView 的尺寸作为参考
      auto rootInstance = m_registry->findByTag(op.surfaceId);
      if (rootInstance) {
        parentSize = rootInstance->getLayoutMetrics().frame.size;
      }
      LOG(INFO) << "[DirectBinding Layout] tag=" << op.tag << " parentSize=" << parentSize.width << "x" << parentSize.height;

      auto layoutMetrics = DirectNodeLayoutHelper::calculateLayoutMetrics(
          *viewProps, parentSize);
      LOG(INFO) << "[DirectBinding Layout] tag=" << op.tag << " calculatedSize=" << layoutMetrics.frame.size.width << "x" << layoutMetrics.frame.size.height
                << " origin=" << layoutMetrics.frame.origin.x << "," << layoutMetrics.frame.origin.y;

      // 检查是否是 flex 容器
      // 注意：React Native 的 flex: 1 会设置 flex 属性，需要检查多个属性
      auto& yogaStyle = viewProps->yogaStyle;
      auto flexGrow = yogaStyle.flexGrow();
      auto flex = yogaStyle.flex();

      // flex: 1 可能设置的是 flex() 或 flexGrow()
      bool hasFlexGrow = flexGrow.isDefined() && flexGrow.unwrap() > 0;
      bool hasFlex = flex.isDefined() && flex.unwrap() > 0;
      bool isFlexContainer = hasFlexGrow || hasFlex;
      bool usePercentSize = false;

      LOG(INFO) << "[DirectBinding Layout] tag=" << op.tag << " hasFlex=" << (hasFlex ? "Y" : "N")
                << " hasFlexGrow=" << (hasFlexGrow ? "Y" : "N") << " isFlexContainer=" << (isFlexContainer ? "Y" : "N");

      // 如果是 flex 容器且没有明确尺寸，使用百分比尺寸
      if (isFlexContainer &&
          layoutMetrics.frame.size.width == 0 &&
          layoutMetrics.frame.size.height == 0) {
        usePercentSize = true;
        LOG(INFO) << "[DirectBinding Layout] tag=" << op.tag << " -> usePercentSize=TRUE (flex container without explicit size)";
      }

      // 检查是否是绝对定位
      bool isAbsolutePosition = (yogaStyle.positionType() == facebook::yoga::PositionType::Absolute);
      LOG(INFO) << "[DirectBinding Layout] tag=" << op.tag << " isAbsolutePosition=" << (isAbsolutePosition ? "Y" : "N")
                << " usePercentSize=" << (usePercentSize ? "Y" : "N");

      // 对于使用百分比尺寸的节点，不设置固定的 layoutMetrics 尺寸
      // 否则会覆盖百分比设置
      if (!usePercentSize) {
        LOG(INFO) << "[DirectBinding Layout] tag=" << op.tag << " -> BRANCH: !usePercentSize";

        // 对于绝对定位，使用 setLayout(正确的measuredSize) + setSize(vp) + setOffset(vp) 组合
        if (isAbsolutePosition) {
          LOG(INFO) << "[DirectBinding Layout] tag=" << op.tag << " -> BRANCH: isAbsolutePosition";
          // 1. 获取真实的 pointScaleFactor（从系统或使用默认值）
          const float realScaleFactor = getPointScaleFactor();
          auto measuredWidth = static_cast<int32_t>(layoutMetrics.frame.size.width * realScaleFactor + 0.5);
          auto measuredHeight = static_cast<int32_t>(layoutMetrics.frame.size.height * realScaleFactor + 0.5);

          // 创建用于 setLayout 的 LayoutMetrics
          facebook::react::LayoutMetrics sizeMetrics = layoutMetrics;
          sizeMetrics.frame.origin = {0, 0};
          sizeMetrics.pointScaleFactor = realScaleFactor;

          LOG(INFO) << "[DirectBinding Layout] tag=" << op.tag << " setLayout (absolute): size=" << sizeMetrics.frame.size.width << "x" << sizeMetrics.frame.size.height
                    << " scaleFactor=" << realScaleFactor;
          componentInstance->setLayout(sizeMetrics);

          auto& arkNode = componentInstance->getLocalRootArkUINode();

          // 2. 使用 setSize (NODE_WIDTH/NODE_HEIGHT) 设置真实尺寸（vp 单位）
          //    这会覆盖 setLayout 中的 NODE_LAYOUT_RECT 设置的尺寸
          LOG(INFO) << "[DirectBinding Layout] tag=" << op.tag << " setSize: " << layoutMetrics.frame.size.width << "x" << layoutMetrics.frame.size.height;
          arkNode.setSize({
            .width = static_cast<float>(layoutMetrics.frame.size.width),
            .height = static_cast<float>(layoutMetrics.frame.size.height)
          });

          // 3. 使用 setOffset (NODE_OFFSET) 设置绝对位置（vp 单位）
          LOG(INFO) << "[DirectBinding Layout] tag=" << op.tag << " setOffset: " << layoutMetrics.frame.origin.x << "," << layoutMetrics.frame.origin.y;
          arkNode.setOffset(
            static_cast<float>(layoutMetrics.frame.origin.x),
            static_cast<float>(layoutMetrics.frame.origin.y)
          );

          // 4. 绝对定位的节点需要设置为不裁剪
          arkNode.setClip(false);
          arkNode.setOpacity(1.0f);
          arkNode.setZIndex(1.0f);
        } else {
          LOG(INFO) << "[DirectBinding Layout] tag=" << op.tag << " -> BRANCH: non-absolute (normal layout)";
          // 对于非绝对定位的节点，调用 setLayout 但不设置具体位置
          // LayoutMetrics 的 origin 保持为 (0,0)，让 ArkUI 自然布局和 margin 处理位置
          facebook::react::LayoutMetrics sizeOnlyMetrics;
          sizeOnlyMetrics.frame.origin = {0, 0};  // 不设置位置
          sizeOnlyMetrics.frame.size = layoutMetrics.frame.size;
          sizeOnlyMetrics.displayType = facebook::react::DisplayType::Flex;
          sizeOnlyMetrics.pointScaleFactor = 1.0f;
          LOG(INFO) << "[DirectBinding Layout] tag=" << op.tag << " setLayout (normal): size=" << sizeOnlyMetrics.frame.size.width << "x" << sizeOnlyMetrics.frame.size.height;
          componentInstance->setLayout(sizeOnlyMetrics);
        }
      } else {
        LOG(INFO) << "[DirectBinding Layout] tag=" << op.tag << " -> BRANCH: usePercentSize (flex container)";
        // 对于百分比尺寸的节点（flex 容器），需要设置一个合理的布局约束
        // 否则 ArkUI 在计算百分比时可能使用错误的默认最大值
        // 使用父容器尺寸或屏幕尺寸作为约束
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

        LOG(INFO) << "[DirectBinding Layout] tag=" << op.tag << " screenSize=" << screenWidth << "x" << screenHeight
                  << " containerSize=" << containerWidth << "x" << containerHeight;

        // 如果能获取到有效尺寸，设置为布局约束
        // 这样 setWidthPercent(100%) 才能正确计算
        if (containerWidth > 0 && containerHeight > 0) {
          flexMetrics.frame.size = {containerWidth, containerHeight};
          LOG(INFO) << "[DirectBinding Layout] tag=" << op.tag << " setLayout (flex): size=" << flexMetrics.frame.size.width << "x" << flexMetrics.frame.size.height;
          componentInstance->setLayout(flexMetrics);
        } else {
          LOG(INFO) << "[DirectBinding Layout] tag=" << op.tag << " SKIP setLayout (no valid container size)";
        }
        // 如果无法获取有效尺寸，不调用 setLayout，让 ArkUI 尝试自己处理
      }

      // 应用 margin、padding、尺寸约束和 flex 布局属性到 ArkUI 节点
      try {
        auto& arkNode = componentInstance->getLocalRootArkUINode();
        DirectNodeLayoutHelper::applyMarginToNode(arkNode, *viewProps);
        DirectNodeLayoutHelper::applyPaddingToNode(arkNode, *viewProps);
        DirectNodeLayoutHelper::applySizeConstraintsToNode(arkNode, *viewProps, parentSize);
        DirectNodeLayoutHelper::applyFlexLayoutToNode(arkNode, *viewProps);
        LOG(INFO) << "[DirectBinding Layout] tag=" << op.tag << " applied margin/padding/sizeConstraints/flexLayout";

        // CustomNode 默认不注册 onMeasure/onLayout 事件，让 ArkUI 自行计算布局
        // 这样可以让 ArkUI 内部协同处理布局

        // 对于 flex 容器，使用百分比尺寸填满父容器
        if (usePercentSize) {
          arkNode.setWidthPercent(100.0f);
          arkNode.setHeightPercent(100.0f);
          // 使用 flex 或 flexGrow 的值
          float flexValue = hasFlex ? flex.unwrap() : flexGrow.unwrap();
          arkNode.setFlexGrow(flexValue);
          // 确保不裁剪子元素（特别是绝对定位的子元素）
          arkNode.setClip(false);
          LOG(INFO) << "[DirectBinding Layout] tag=" << op.tag << " setWidthPercent=100% setHeightPercent=100% setFlexGrow=" << flexValue;
        }

        // 对于所有容器，确保不裁剪绝对定位的子元素
        if (viewProps->yogaStyle.overflow() != facebook::yoga::Overflow::Scroll) {
          arkNode.setClip(false);
        }
        LOG(INFO) << "[DirectBinding Layout] === END tag=" << op.tag << " ===";
      } catch (const std::exception& e) {
        LOG(ERROR) << "[DirectBinding Layout] tag=" << op.tag << " EXCEPTION: " << e.what();
      }
    }
  }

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
    DirectNodeLayoutHelper::applyFlexLayoutToNode(arkNode, *viewProps);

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
        DirectNodeLayoutHelper::applyFlexLayoutToNode(arkNode, *viewProps);
        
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

} // namespace rnoh

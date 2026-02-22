/**
 * Copyright (c) 2024 Huawei Technologies Co., Ltd.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#pragma once

#include <memory>
#include <atomic>
#include <deque>
#include <unordered_map>
#include <unordered_set>
#include <glog/logging.h>
#include "DirectNodeManagerInterface.h"
#include "DirectNodeOpQueue.h"
#include "ComponentInstance.h"
#include "ComponentInstanceFactory.h"
#include "ComponentInstanceRegistry.h"
#include "TaskExecutor/TaskExecutor.h"
#include "DisplayMetricsManager.h"
#include "UITicker.h"

namespace rnoh {

/**
 * @brief 直接节点管理器
 * 
 * 负责在主线程执行 ComponentInstance 的创建、更新和父子关系建立
 * 绕过 ShadowTree 的 commit/布局/Diff 流程
 * 
 * 性能优化说明（v3.11 - 异步预创建）：
 * - 利用 UITicker 在 JS 渲染循环期间异步消费队列中的 CREATE 操作
 * - 当 JS 线程 push 操作时，UITicker 回调会在主线程并行执行节点创建
 * - 最终 scheduleFlush 时只需处理少量剩余操作
 * - 预期可将首屏渲染时间减少 40-60%
 */
class DirectNodeManager : public DirectNodeManagerInterface,
                          public std::enable_shared_from_this<DirectNodeManager> {
 public:
  using Shared = std::shared_ptr<DirectNodeManager>;
  using Weak = std::weak_ptr<DirectNodeManager>;

  DirectNodeManager(
      ComponentInstanceFactory::Shared factory,
      ComponentInstanceRegistry::Shared registry,
      TaskExecutor::Shared taskExecutor,
      DisplayMetricsManager::Shared displayMetricsManager = nullptr,
      UITicker::Shared uiTicker = nullptr);

  ~DirectNodeManager();

  // ========== 控制 API ==========

  bool isEnabled() const override {
    return m_enabled;
  }
  
  void setEnabled(bool enabled) {
    m_enabled = enabled;
    DLOG(INFO) << "[DirectBinding] setEnabled called, enabled="
               << (enabled ? "TRUE" : "FALSE");
  }

  // 获取操作队列（内部使用）
  DirectNodeOpQueue::Shared getOpQueue() {
    return m_opQueue;
  }

  // 操作入队方法（实现接口）
  void pushCreate(
      facebook::react::Tag tag,
      facebook::react::SurfaceId surfaceId,
      const std::string& componentName,
      facebook::react::ComponentHandle componentHandle,
      facebook::react::Props::Shared props,
      facebook::react::State::Shared state,
      facebook::react::SharedEventEmitter eventEmitter) override;

  void pushUpdateProps(
      facebook::react::Tag tag,
      facebook::react::Props::Shared props) override {
    m_opQueue->pushUpdateProps(tag, std::move(props));
  }

  void pushUpdateState(
      facebook::react::Tag tag,
      facebook::react::State::Shared state) override {
    m_opQueue->pushUpdateState(tag, std::move(state));
  }

  void pushAppendChild(
      facebook::react::Tag parentTag,
      facebook::react::Tag childTag) override {
    m_opQueue->pushAppendChild(parentTag, childTag);
  }

  void pushRemoveChild(
      facebook::react::Tag parentTag,
      facebook::react::Tag childTag) {
    m_opQueue->pushRemoveChild(parentTag, childTag);
  }

  void pushDelete(facebook::react::Tag tag) {
    m_opQueue->pushDelete(tag);
  }

  /**
   * @brief 移除根节点中不在新子节点集合中的旧子节点
   *
   * 页面转场（如 useState 路由）时，React 替换整个组件树，
   * 但 DirectBinding 的 completeRoot 只做 appendChild，不会移除旧子节点。
   * 此方法对比新旧子节点集合，队列化 REMOVE_CHILD + DELETE 操作以清理旧树。
   */
  void removeStaleRootChildren(
      facebook::react::SurfaceId surfaceId,
      const std::unordered_set<facebook::react::Tag>& newChildTags);

  /**
   * @brief 对每个 concrete 父节点 diff 移除旧子节点
   * 遍历 map 中的每个父节点，与原生树的子节点对比，移除不在期望集合中的旧子节点及其子树。
   */
  void removeStaleChildrenAtAllLevels(
      const std::unordered_map<facebook::react::Tag,
          std::unordered_set<facebook::react::Tag>>& expectedChildrenByParent) override;

  // ========== 核心 API（在主线程执行）==========

  /**
   * @brief 刷新队列中的所有操作
   * 必须在主线程调用
   */
  void flushOperations();

  /**
   * @brief 调度 flush 到主线程
   * 可以在任意线程调用
   */
  void scheduleFlush(facebook::react::SurfaceId surfaceId) override;

  /**
   * @brief 预创建请求（兼容接口，当前实现为空操作）
   *
   * 说明：使用新的异步预创建机制，此接口不再需要
   */
  void pushPreallocationRequest(
      facebook::react::Tag tag,
      facebook::react::SurfaceId surfaceId,
      const std::string& componentName,
      facebook::react::ComponentHandle componentHandle) override {
    // No-op: 使用新的 UITicker 异步预创建机制
    (void)tag;
    (void)surfaceId;
    (void)componentName;
    (void)componentHandle;
  }

  // ========== 横竖屏变化处理 API ==========

  /**
   * @brief 约束变化时调用（横竖屏切换、窗口尺寸变化等）
   *
   * Direct Binding 模式下，跳过 ShadowTree commit，让 ArkUI 自己计算布局。
   * 布局完成后通过 onNodeLayoutComplete 回调反向同步到 ComponentInstance。
   */
  void onConstraintsChanged(
      facebook::react::SurfaceId surfaceId,
      float minWidth,
      float minHeight,
      float maxWidth,
      float maxHeight,
      float viewportOffsetX,
      float viewportOffsetY,
      float pixelRatio,
      bool isRTL) override;

 private:
  // 处理单个操作
  void handleOperation(const DirectNodeOp& op);

  // 具体操作实现
  void createNode(const DirectNodeOp& op);

  // createNode 辅助函数
  void applyPropsAndStateToInstance(ComponentInstance::Shared componentInstance,
                                    const DirectNodeOp& op);
  void calculateAndApplyLayout(
      ComponentInstance::Shared componentInstance,
      const DirectNodeOp& op,
      const facebook::react::ViewProps& viewProps,
      bool isScrollView);
  
  /**
   * @brief 轻量创建节点（仅创建 + 注册 + 设置属性，不做布局计算）
   * @return true 如果成功创建，false 如果已存在或创建失败
   * 
   * 优化说明：预创建阶段只做轻量操作，布局计算延迟到 flush 阶段
   * 减少预创建每个节点的耗时约 60%（700μs → 250μs）
   */
  bool createNodeLightweight(const DirectNodeOp& op);
  
  /**
   * @brief 对已创建的节点执行布局计算
   * @param op CREATE 操作（包含 props 和 surfaceId）
   * 
   * 说明：在 flush 阶段调用，此时父子关系已建立，布局计算更准确
   */
  void applyLayoutToNode(const DirectNodeOp& op);
  
  void updateProps(const DirectNodeOp& op);
  void updateState(const DirectNodeOp& op);
  void appendChild(const DirectNodeOp& op);
  void insertChild(const DirectNodeOp& op);
  void removeChild(const DirectNodeOp& op);
  void deleteNode(const DirectNodeOp& op);

  // ========== 方案 A：selfIdealSize 注入 ==========

  /**
   * @brief 为容器节点设置 selfIdealSize 以阻止脏标记向上传播
   *
   * ArkUI 的 IsNeedRequestParentMeasure() 会在节点收到
   * PROPERTY_UPDATE_BY_CHILD_REQUEST 时检查 selfIdealSize：
   * 如果 selfIdealSize 有效（width+height 都已设置），脏标记不向上传播。
   *
   * 此方法在初始布局完成后调用，对所有有子节点且尺寸已确定的容器
   * 显式设置 NODE_WIDTH/NODE_HEIGHT，使 ArkUI 内部的 selfIdealSize 有效，
   * 形成 measure boundary，阻止子节点动画引起的 measure 级联传播到根节点。
   *
   * @param surfaceId Surface ID
   */
  void setSelfIdealSizeForContainers(facebook::react::SurfaceId surfaceId);

  /**
   * @brief 检查组件树稳定性并执行 selfIdealSize 注入
   *
   * 策略：跟踪连续多次 flush 后的节点数量，当节点数变化小于阈值时认为稳定
   * 避免在组件树尚未完全创建时过早执行 selfIdealSize 注入
   */
  void checkAndRunSelfIdealSizeInjection();

  // 获取真实的 pointScaleFactor（带缓存）
  float getPointScaleFactor() const;

  // 获取屏幕尺寸（逻辑像素 vp）
  float getScreenWidth() const;
  float getScreenHeight() const;

  // ========== 异步预创建机制（v3.11）==========
  
  /**
   * @brief 订阅 UITicker 开始异步消费队列
   * 在第一个 CREATE 操作入队时调用
   */
  void startAsyncProcessing();
  
  /**
   * @brief 取消 UITicker 订阅
   */
  void stopAsyncProcessing();
  
  /**
   * @brief UITicker 回调：在帧间空闲时间处理队列中的 CREATE 操作
   * @param recentVSyncTimestamp 最近的 VSYNC 时间戳
   */
  void onUITick(UITicker::Timestamp recentVSyncTimestamp);
  
  /**
   * @brief 判断是否应该暂停处理以避免阻塞主线程
   * @param recentVSyncTimestamp 最近的 VSYNC 时间戳
   * @return true 如果应该暂停（帧时间不足）
   */
  bool shouldPauseToAvoidBlockingMainThread(
      UITicker::Timestamp recentVSyncTimestamp);
  
  /**
   * @brief 更新动态帧预算（基于最近的帧使用情况）
   * 
   * 优化说明：根据最近帧的使用情况动态调整预算，提升性能 5-15%
   * - 如果帧时间充足，增加预算（最多50%）
   * - 如果帧时间紧张，减少预算（最少20%）
   */
  void updateAdaptiveFrameBudget();
  
  /**
   * @brief 记录当前帧的使用情况
   * @param recentVSyncTimestamp VSYNC 时间戳
   */
  void recordFrameUsage(UITicker::Timestamp recentVSyncTimestamp);

  // ========== 横竖屏变化处理内部方法 ==========

  /**
   * @brief 更新根节点约束（让 ArkUI 重新布局）
   * @param surfaceId Surface ID
   * @param maxWidth 最大宽度
   * @param maxHeight 最大高度
   */
  void updateRootNodeConstraints(
      facebook::react::SurfaceId surfaceId,
      float maxWidth,
      float maxHeight);

  /**
   * @brief 遍历所有节点并更新 layoutMetrics
   *
   * 当约束变化时，ArkUI 会自动重新布局。
   * 此方法在布局完成后调用，同步布局信息到 ComponentInstance。
   *
   * @param surfaceId Surface ID
   * @param pixelRatio 像素密度比
   */
  void syncLayoutMetricsFromArkUI(
      facebook::react::SurfaceId surfaceId,
      float pixelRatio);

  /**
   * @brief 对单个节点同步布局信息并触发 onLayout 事件
   * @param componentInstance 组件实例
   * @param pixelRatio 像素密度比
   */
  void syncLayoutRecursive(
      ComponentInstance::Shared instance,
      float pixelRatio);
  void syncSingleNodeLayout(
      ComponentInstance::Shared componentInstance,
      float pixelRatio);

 private:
  // 依赖
  bool m_enabled = true;
  // bool m_enabled = false;
  DirectNodeOpQueue::Shared m_opQueue;
  ComponentInstanceFactory::Shared m_factory;
  ComponentInstanceRegistry::Shared m_registry;
  TaskExecutor::Shared m_taskExecutor;
  DisplayMetricsManager::Shared m_displayMetricsManager;
  mutable float m_cachedScaleFactor{0.0f};  // 缓存 pointScaleFactor，0 表示未初始化
  
  // 异步预创建相关
  UITicker::Shared m_uiTicker;
  std::function<void()> m_unsubscribeUITicker = nullptr;
  std::mutex m_uiTickerMutex;
  std::atomic<bool> m_isProcessing{false};  // 防止重复订阅
  std::atomic<int> m_asyncCreatedCount{0};  // 统计异步创建的数量
  std::atomic<bool> m_flushScheduled{false}; // 合并 scheduleFlush 调度
  
  // 🔥 待布局队列（预创建节点的布局延迟到 flush 阶段执行）
  std::vector<DirectNodeOp> m_pendingLayoutOps;
  std::mutex m_pendingLayoutMutex;

  // 横竖屏变化处理相关
  struct LayoutConstraintsInfo {
    float minWidth = 0;
    float minHeight = 0;
    float maxWidth = 0;
    float maxHeight = 0;
    float viewportOffsetX = 0;
    float viewportOffsetY = 0;
    float pixelRatio = 1.0f;
    bool isRTL = false;
  };
  std::unordered_map<facebook::react::SurfaceId, LayoutConstraintsInfo> m_layoutConstraints;
  
  // 动态帧预算优化（v3.12）
  std::deque<float> m_recentFrameUsage;  // 记录最近5帧的使用率
  // 🔥 v3.18 优化：固定 4ms 目标时间（120Hz 下约半帧）
  static constexpr float PRECREATE_BUDGET_RATIO = 0.80f;  // 占 VSync 周期的 80%，留 20% 给渲染/合成
  float m_adaptiveFrameBudget = 0.25f;   // 动态调整的帧预算（初始25%，作为降级值）
  std::mutex m_frameBudgetMutex;         // 保护帧预算数据
  
  // 配置参数
  static constexpr size_t BATCH_SIZE = 50;  // 批量处理大小（优化：从30增加到50）
  static constexpr size_t FRAME_USAGE_HISTORY_SIZE = 5;  // 帧使用历史记录数量

  // 方案 A：selfIdealSize 注入状态
  bool m_selfIdealSizeInitialized = false;
  
  // 方案 A 优化：跟踪组件树稳定性
  // 使用多次 flush 后的节点数量变化来判断组件树是否基本稳定
  std::unordered_map<facebook::react::SurfaceId, size_t> m_lastNodeCount;
  std::unordered_map<facebook::react::SurfaceId, int> m_stableFlushCount;
  static constexpr int STABLE_FLUSH_THRESHOLD = 3;  // 连续 3 次 flush 节点数变化小于阈值则认为稳定
  static constexpr size_t NODE_COUNT_CHANGE_THRESHOLD = 5;  // 节点数变化阈值
  
  // 方案 A 优化：记录已设置和待设置的节点，支持多次重试
  // key: surfaceId, value: set<tag> 已设置 selfIdealSize 的节点
  std::unordered_map<facebook::react::SurfaceId, std::unordered_set<facebook::react::Tag>> m_selfIdealSizeSetNodes;
  // key: surfaceId, value: set<tag> 尺寸为0待重试的节点
  std::unordered_map<facebook::react::SurfaceId, std::unordered_set<facebook::react::Tag>> m_pendingSelfIdealSizeNodes;
  static constexpr int MAX_SELFIDEALSIZE_RETRY = 10;  // 最大重试次数
  int m_selfIdealSizeRetryCount = 0;
};

} // namespace rnoh

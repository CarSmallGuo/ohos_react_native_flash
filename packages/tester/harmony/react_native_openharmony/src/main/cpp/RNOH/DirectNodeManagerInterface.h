/**
 * Copyright (c) 2024 Huawei Technologies Co., Ltd.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#pragma once

#include <memory>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <react/renderer/core/EventEmitter.h>
#include <react/renderer/core/Props.h>
#include <react/renderer/core/State.h>
#include <react/renderer/core/ReactPrimitives.h>

namespace rnoh {

/**
 * @brief DirectNodeManager 的接口类
 * 用于在 UIManagerBinding 中引用，避免头文件依赖问题
 * 直接暴露操作方法，避免跨库链接问题
 */
class DirectNodeManagerInterface {
 public:
  using Shared = std::shared_ptr<DirectNodeManagerInterface>;
  using Weak = std::weak_ptr<DirectNodeManagerInterface>;

  virtual ~DirectNodeManagerInterface() = default;

  virtual bool isEnabled() const = 0;
  virtual void scheduleFlush(facebook::react::SurfaceId surfaceId) = 0;

  // 操作入队方法（替代直接访问 OpQueue）
  virtual void pushCreate(
      facebook::react::Tag tag,
      facebook::react::SurfaceId surfaceId,
      const std::string& componentName,
      facebook::react::ComponentHandle componentHandle,
      facebook::react::Props::Shared props,
      facebook::react::State::Shared state,
      facebook::react::SharedEventEmitter eventEmitter) = 0;

  virtual void pushUpdateProps(
      facebook::react::Tag tag,
      facebook::react::Props::Shared props) = 0;

  virtual void pushUpdateState(
      facebook::react::Tag tag,
      facebook::react::State::Shared state) = 0;

  virtual void pushAppendChild(
      facebook::react::Tag parentTag,
      facebook::react::Tag childTag) = 0;

  /**
   * @brief 移除根节点中不在新子节点集合中的旧子节点（页面转场支持）
   */
  virtual void removeStaleRootChildren(
      facebook::react::SurfaceId surfaceId,
      const std::unordered_set<facebook::react::Tag>& newChildTags) = 0;

  /**
   * @brief 对每个 concrete 父节点 diff 移除旧子节点（全层级页面转场支持）
   *
   * completeRoot 的 addConcreteChildren 只做 pushAppendChild（有去重），
   * 但不会移除不再出现在新 ShadowNode 树中的旧子节点。
   * 此方法接受每个 concrete 父节点的期望子节点集合，与原生树 diff 后
   * 队列化 REMOVE_CHILD + DELETE 清理旧子树。
   */
  virtual void removeStaleChildrenAtAllLevels(
      const std::unordered_map<facebook::react::Tag,
          std::unordered_set<facebook::react::Tag>>& expectedChildrenByParent) = 0;

  // ========== 预创建优化 API（v3.6）==========

  /**
   * @brief 推送预创建请求（从 UIManagerBinding 调用）
   * @note 在 JS 线程调用，会异步处理
   */
  virtual void pushPreallocationRequest(
      facebook::react::Tag tag,
      facebook::react::SurfaceId surfaceId,
      const std::string& componentName,
      facebook::react::ComponentHandle componentHandle) = 0;

  // ========== 横竖屏变化处理 API ==========

  /**
   * @brief 约束变化时调用（横竖屏切换、窗口尺寸变化等）
   *
   * Direct Binding 模式下，跳过 ShadowTree commit，让 ArkUI 自己计算布局。
   * 布局完成后通过回调反向同步到 ComponentInstance。
   *
   * @param surfaceId Surface ID
   * @param minWidth 最小宽度
   * @param minHeight 最小高度
   * @param maxWidth 最大宽度
   * @param maxHeight 最大高度
   * @param viewportOffsetX 视口偏移 X
   * @param viewportOffsetY 视口偏移 Y
   * @param pixelRatio 像素密度比
   * @param isRTL 是否从右到左布局
   */
  virtual void onConstraintsChanged(
      facebook::react::SurfaceId surfaceId,
      float minWidth,
      float minHeight,
      float maxWidth,
      float maxHeight,
      float viewportOffsetX,
      float viewportOffsetY,
      float pixelRatio,
      bool isRTL) = 0;
};

} // namespace rnoh


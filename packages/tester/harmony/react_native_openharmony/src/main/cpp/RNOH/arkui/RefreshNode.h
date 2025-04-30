/**
 * Copyright (c) 2024 Huawei Technologies Co., Ltd.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE-MIT file in the root directory of this source tree.
 */

#pragma once
#include "ArkUINode.h"
#include "NativeNodeApi.h"

/**
 * @Deprecated: use rnoh::RefreshNodeDelegate.
 * Deprecated when preparing the 0.77 for release.
 */
class RefreshNodeDelegate {
 public:
  virtual ~RefreshNodeDelegate() = default;
  virtual void onRefresh(){};

  enum class RefreshStatus {
    REFRESH_STATUS_INACTIVE = 0,
    REFRESH_STATUS_DRAG = 1,
    REFRESH_STATUS_OVERDRAG = 2,
    REFRESH_STATUS_REFRESH = 3,
    REFRESH_STATUS_DONE = 4,
  };
  virtual void onRefreshStateChanged(RefreshStatus state){};
};

/**
 * @api
 */
namespace rnoh {
class RefreshNodeDelegate {
 public:
  virtual ~RefreshNodeDelegate() = default;
  virtual void onRefresh(){};

  enum class RefreshStatus {
    REFRESH_STATUS_INACTIVE = 0,
    REFRESH_STATUS_DRAG = 1,
    REFRESH_STATUS_OVERDRAG = 2,
    REFRESH_STATUS_REFRESH = 3,
    REFRESH_STATUS_DONE = 4,
  };
  virtual void onRefreshStateChanged(RefreshStatus state){};
};

class RefreshNode : public ArkUINode {
 protected:
  RefreshNodeDelegate* m_refreshNodeDelegate;
  static constexpr float REFRESH_NODE_SIZE = 29;

 public:
  RefreshNode();
  ~RefreshNode();

  void insertChild(ArkUINode& child, std::size_t index);
  void removeChild(ArkUINode& child);
  void onNodeEvent(ArkUI_NodeEventType eventType, EventArgs& eventArgs);
  RefreshNode& setNativeRefreshing(bool isRefreshing);
  RefreshNode& setRefreshNodeDelegate(RefreshNodeDelegate* refreshNodeDelegate);
  RefreshNode& setRefreshContent(ArkUINode& refreshContent);
  RefreshNode& setRefreshPullDownRatio(float pullDownRatio);
  /**
   * @deprecated: use setRefreshPullDownRatio. Deprecated when preparing the
   * 0.77 branch for release.
   */
  RefreshNode& setRefreshPullDownRation(float pullDownRatio) {
    return setRefreshPullDownRatio(pullDownRatio);
  };
};
} // namespace rnoh
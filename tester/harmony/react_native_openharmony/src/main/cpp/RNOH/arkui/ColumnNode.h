/**
 * Copyright (c) 2024 Huawei Technologies Co., Ltd.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE-MIT file in the root directory of this source tree.
 */

#pragma once

#include "ArkUINode.h"

namespace rnoh {
class ColumnNodeDelegate {
 public:
  virtual ~ColumnNodeDelegate() = default;
  /**
   * @deprecated ColumnNode no longer listens for the NODE_ON_CLICK event.
   * If required, you can use getArkUINodeHandle() to register the NODE_ON_CLICK event
   * and handle the event callback manually.
   */
  virtual void onClick(){};
};

class ColumnNode : public ArkUINode {
 protected:
  ColumnNodeDelegate* m_columnNodeDelegate;

 public:
  ColumnNode();

  ArkUI_NodeHandle getChildAt(std::size_t index);
  void insertChild(ArkUINode& child, std::size_t index);
  void removeChild(ArkUINode& child);
  /**
   * @deprecated do not use it.
   */
  void onClick() {};
  void setColumnNodeDelegate(ColumnNodeDelegate* columnNodeDelegate);
};

} // namespace rnoh


/**
 * Copyright (c) 2024 Huawei Technologies Co., Ltd.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#pragma once

#include <atomic>
#include <memory>
#include "RNOH/RNInstance.h"

namespace rnoh {
class WeakRNInstance {
 public:
  explicit WeakRNInstance(const std::shared_ptr<RNInstance>& instance);

  std::shared_ptr<RNInstance> lock() const;
  bool expired() const;
  long use_count() const;

  void markAboutToBeDestroyed();
  bool isAboutToBeDestroyed() const;

  void reset();

 private:
  std::weak_ptr<RNInstance> m_weakSelf;
  std::atomic<bool> m_isAboutToBeDestroyed{false};
};
} // namespace rnoh
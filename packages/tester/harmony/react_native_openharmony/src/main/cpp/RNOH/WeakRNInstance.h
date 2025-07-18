
/**
 * Copyright (c) 2024 Huawei Technologies Co., Ltd.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#pragma once

#include <atomic>
#include <memory>

namespace rnoh {

class RNInstance;

class WeakRNInstance {
 public:
  WeakRNInstance() = default;

  explicit WeakRNInstance(const std::shared_ptr<RNInstance>& instance)
      : m_inner(std::make_shared<WeakRNInstanceInner>()) {
    m_inner->weak = instance;
  }

  std::shared_ptr<RNInstance> lock() const {
    if (!m_inner || m_inner->isAboutToBeDestroyed.load())
      return nullptr;
    return m_inner->weak.lock();
  }

  bool expired() const {
    return !m_inner || m_inner->weak.expired();
  }

  void markAboutToBeDestroyed() {
    if (m_inner)
      m_inner->isAboutToBeDestroyed.store(true);
  }

  bool isAboutToBeDestroyed() const {
    return m_inner && m_inner->isAboutToBeDestroyed.load();
  }

  void reset() {
    m_inner.reset();
  }

  long use_count() const {
    return m_inner ? m_inner->weak.use_count() : 0;
  }

 private:
  struct WeakRNInstanceInner {
    std::weak_ptr<RNInstance> weak;
    std::atomic<bool> isAboutToBeDestroyed{false};
  };

  std::shared_ptr<WeakRNInstanceInner> m_inner;
};
} // namespace rnoh
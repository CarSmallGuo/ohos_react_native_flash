
/**
 * Copyright (c) 2024 Huawei Technologies Co., Ltd.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include "RNOH/WeakRNInstance.h"

name rnoh {
  WeakRNInstance::WeakRNInstance(const std::shared_ptr<RNInstance>& instance)
      : m_weakSelf(instance) {}

  std::shared_ptr<RNInstance> WeakRNInstance::lock() const {
    if (m_isAboutToBeDestroyed.load(std::memory_order_acquire)) {
      return nullptr;
    }
    return m_weakSelf.lock();
  }

  bool WeakRNInstance::expired() const {
    return m_weakSelf.expired();
  }

  long WeakRNInstance::use_count() const {
    return m_weakSelf.use_count();
  }

  void WeakRNInstance::markAboutToBeDestroyed() {
    m_isAboutToBeDestroyed.store(true, std::memory_order_release);
  }

  bool WeakRNInstance::isAboutToBeDestroyed() const {
    return m_isAboutToBeDestroyed.load(std::memory_order_acquire);
  }

  void WeakRNInstance::reset() {
    m_weakSelf.reset();
    m_isAboutToBeDestroyed.store(false, std::memory_order_release);
  }
} // namespace rnoh
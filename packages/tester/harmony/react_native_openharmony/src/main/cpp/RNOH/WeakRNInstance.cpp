
/**
 * Copyright (c) 2024 Huawei Technologies Co., Ltd.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include "RNOH/WeakRNInstance.h"

name rnoh {
  WeakRNInstance::WeakRNInstance(const std::shared_ptr<RNInstance>& instance)
      : weak_self(instance) {}

  std::shared_ptr<RNInstance> WeakRNInstance::lock() const {
    if (aboutToBeDestroyed_.load(std::memory_order_acquire)) {
      return nullptr;
    }
    return weak_self.lock();
  }

  bool WeakRNInstance::expired() const {
    return weak_self.expired();
  }

  long WeakRNInstance::use_count() const {
    return weak_self.use_count();
  }

  void WeakRNInstance::markAboutToBeDestroyed() {
    aboutToBeDestroyed_.store(true, std::memory_order_release);
  }

  bool WeakRNInstance::isAboutToBeDestroyed() const {
    return aboutToBeDestroyed_.load(std::memory_order_acquire);
  }

  void WeakRNInstance::reset() {
    weak_self.reset();
    aboutToBeDestroyed_.store(false, std::memory_order_release);
  }
} // namespace rnoh
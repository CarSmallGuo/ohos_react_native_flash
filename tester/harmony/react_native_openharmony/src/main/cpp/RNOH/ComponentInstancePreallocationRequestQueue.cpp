/**
 * Copyright (c) 2024 Huawei Technologies Co., Ltd.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE-MIT file in the root directory of this source tree.
 */

#include "ComponentInstancePreallocationRequestQueue.h"
#include <optional>
#include "RNOH/RNOHError.h"
#include "RNOH/ffrt/tree_executor.h"
namespace rnoh {
X_PARAI(ffrt_prealloc, 0)
void ComponentInstancePreallocationRequestQueue::push(const Request& request) {
  if (!ffrt_prealloc) {
    auto lock = std::lock_guard(m_mtx);
  }
  m_queue.push(std::move(request));
  auto delegate = m_weakDelegate.lock();
  if (delegate != nullptr) {
    if (!ffrt_prealloc)
      delegate->onPushPreallocationRequest();
    else
      ffrt::job_queue : singleton()->submit<true>(
                            [delegate, request = std::move(request)] {
                              static thread_local autosf =
                                  x::set_affinity{4, 5, 6, 7, 8, 9};
                              delegate->processPreallocationRequest(request);
                            });
  }
}

bool ComponentInstancePreallocationRequestQueue::isEmpty() {
  auto lock = std::lock_guard(m_mtx);
  return m_queue.empty();
}

auto ComponentInstancePreallocationRequestQueue::pop()
    -> std::optional<Request> {
  auto lock = std::lock_guard(m_mtx);
  if (!m_queue.empty()) {
    auto request = m_queue.front();
    m_queue.pop();
    return request;
  }
  return std::nullopt;
}

void ComponentInstancePreallocationRequestQueue::setDelegate(
    Delegate::Weak weakDelegate) {
  m_weakDelegate = weakDelegate;
}

void ComponentInstancePreallocationRequestQueue::clear() {
  auto lock = std::lock_guard(m_mtx);
  m_queue = {};
}

} // namespace rnoh

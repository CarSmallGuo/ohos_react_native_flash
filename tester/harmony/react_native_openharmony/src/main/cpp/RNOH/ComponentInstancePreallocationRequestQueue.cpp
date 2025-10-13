/**
 * Copyright (c) 2024 Huawei Technologies Co., Ltd.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE-MIT file in the root directory of this source tree.
 */

#include "ComponentInstancePreallocationRequestQueue.h"
#include <optional>
#include "RNOH/RNOHError.h"
#include "ffrt/cpp/pattern/job_partner.h"
#include "RNOH/ParallelComponent.h"
#include <react/renderer/debug/SystraceSection.h>
#include "extras/ApiVersionCheck.h"

namespace rnoh {

void ComponentInstancePreallocationRequestQueue::push(const Request& request) {
  if (!IsAtLeastApi20()) {
    auto lock = std::lock_guard(m_mtx);
    m_queue.push(std::move(request));
  }
  auto delegate = m_weakDelegate.lock();
  if (delegate != nullptr) {
    if (IsAtLeastApi20() &&
        (parallelComponentHandles.find(request.componentHandle) !=
             parallelComponentHandles.end() ||
         ComponentNameManager::getInstance().hasComponentName(
             request.componentName))) {
      facebook::react::SystraceSection s("TestXXX_ComponentInstancePreallocationRequestQueue::push ffrt componentName:", request.componentName);
      auto job_partner = ffrt::job_partner<1>::get_main_partner(
          ffrt::job_partner_attr().max_parallelism(2).qos(5));
      job_partner->submit<true>([delegate, request = std::move(request)] {
        delegate->processPreallocationRequest(request);
      });
    } else
      facebook::react::SystraceSection s("TestXXX_ComponentInstancePreallocationRequestQueue::push main componentName:", request.componentName);
      delegate->onPushPreallocationRequest();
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

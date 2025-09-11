/**
 * Copyright (c) 2024 Huawei Technologies Co., Ltd.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */
#pragma once

#include <glog/logging.h>
#include "RNOHMarker.h"

namespace rnoh {
class PerformanceLogger : public RNOHMarker::RNOHMarkerListener {
 public:
  using RNOHMarkerId = RNOHMarker::RNOHMarkerId;

  struct RNInstanceMetrics {
    std::unordered_map<std::string, std::array<double, 2>> timespanMetrics;
    std::unordered_map<std::string, uint64_t> valueMetrics;
  };

  PerformanceLogger() : RNOHMarkerListener(false) {}

  static PerformanceLogger& getInstance() {
    static PerformanceLogger pl;
    return pl;
  }

  void addNewRNInstanceMetrics(size_t instanceId) {
    if (m_metricsByInstanceId.find(instanceId) != m_metricsByInstanceId.end()) {
      return;
    }

    m_metricsByInstanceId[instanceId] = {};

    for (const auto& name : m_timespanMetricNames) {
      m_metricsByInstanceId[instanceId].timespanMetrics[name] = {0, 0};
    }

    for (const auto& name : m_valueMetricNames) {
      m_metricsByInstanceId[instanceId].valueMetrics[name] = 0;
    }
  }

  void logMarker(
      RNOHMarkerId markerId,
      size_t instanceId,
      const std::string& tag,
      double timestamp,
      uint64_t value) override {
    if (m_metricsByInstanceId.find(instanceId) == m_metricsByInstanceId.end()) {
      return;
    }

    auto& instanceMetrics = m_metricsByInstanceId[instanceId];

    switch (markerId) {
      case RNOHMarkerId::INITIALIZE_MODULE_START:
        instanceMetrics.timespanMetrics["TURBO_MODULE_SETUP"][0] = timestamp;
        break;
      case RNOHMarkerId::INITIALIZE_MODULE_END:
        instanceMetrics.timespanMetrics["TURBO_MODULE_SETUP"][1] = timestamp;
        break;
      case RNOHMarkerId::BUNDLE_SIZE:
        instanceMetrics.valueMetrics["BUNDLE_SIZE"] = value;
        break;
      default:
        break;
    }
  }

  const std::vector<std::string> m_timespanMetricNames = {
      "TURBO_MODULE_SETUP",
  }; // TODO: rest of metrics
  const std::vector<std::string> m_valueMetricNames = {
      "BUNDLE_SIZE",
  }; //
  std::unordered_map<size_t, RNInstanceMetrics> m_metricsByInstanceId;

 private:
};

} // namespace rnoh
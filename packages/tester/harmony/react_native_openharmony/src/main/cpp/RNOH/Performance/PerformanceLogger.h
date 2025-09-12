/**
 * Copyright (c) 2024 Huawei Technologies Co., Ltd.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */
#pragma once

#include <glog/logging.h>
#include "RNOHMarker.h"

enum class PerformanceMetric {
  TURBO_MODULE_SETUP,
  BUNDLE_SIZE,
  // TODO: add rest of metrics
};

inline std::string to_string(PerformanceMetric metric) {
  switch (metric) {
    case PerformanceMetric::TURBO_MODULE_SETUP:
      return "TURBO_MODULE_SETUP";
    case PerformanceMetric::BUNDLE_SIZE:
      return "BUNDLE_SIZE";
      // TODO: rest
  }
  return "UNKNOWN_METRIC";
}

namespace rnoh {
class PerformanceLogger : public RNOHMarker::RNOHMarkerListener {
 public:
  using RNOHMarkerId = RNOHMarker::RNOHMarkerId;

  struct RNInstanceMetrics {
    std::unordered_map<PerformanceMetric, std::array<double, 2>>
        timespanMetrics;
    std::unordered_map<PerformanceMetric, uint64_t> valueMetrics;
  };

  PerformanceLogger() : RNOHMarkerListener(false) {}

  static PerformanceLogger& getInstance() {
    static PerformanceLogger pl;
    return pl;
  }

  void addNewRNInstanceMetrics(size_t rnInstanceId) {
    if (m_metricsByInstanceId.find(instanceId) != m_metricsByInstanceId.end()) {
      return;
    }

    m_metricsByInstanceId[rnInstanceId] = {};

    for (const auto& metric : m_timespanMetrics) {
      m_metricsByInstanceId[rnInstanceId].timespanMetrics[metric] = {0, 0};
    }

    for (const auto& metric : m_valueMetrics) {
      m_metricsByInstanceId[rnInstanceId].valueMetrics[metric] = 0;
    }
  }

  void removeRNInstanceMetrics(size_t rnInstanceId) {
    m_metricsByInstanceId.erase(rnInstanceId);
  }

  void logMarker(
      RNOHMarkerId markerId,
      size_t rnInstanceId,
      const std::string& tag,
      double timestamp,
      uint64_t value) override {
    if (m_metricsByInstanceId.find(rnInstanceId) ==
        m_metricsByInstanceId.end()) {
      return;
    }

    auto& instanceMetrics = m_metricsByInstanceId[rnInstanceId];

    switch (markerId) {
      case RNOHMarkerId::INITIALIZE_MODULE_START:
        instanceMetrics
            .timespanMetrics[PerformanceMetric::TURBO_MODULE_SETUP][0] =
            timestamp;
        break;
      case RNOHMarkerId::INITIALIZE_MODULE_END:
        instanceMetrics
            .timespanMetrics[PerformanceMetric::TURBO_MODULE_SETUP][1] =
            timestamp;
        break;
      case RNOHMarkerId::BUNDLE_SIZE:
        instanceMetrics.valueMetrics[PerformanceMetric::BUNDLE_SIZE] = value;
        break;
      default:
        break;
    }
  }

  const std::optional<RNInstanceMetrics> getSnapshot(size_t rnInstanceId) {
    if (m_metricsByInstanceId.find(rnInstanceId) ==
        m_metricsByInstanceId.end()) {
      return std::nullopt;
    }

    return m_metricsByInstanceId[rnInstanceId];
  }

  const std::vector<PerformanceMetric>& getValueMetrics() const {
    return m_valueMetrics;
  }

  const std::vector<PerformanceMetric>& getTimespanMetrics() const {
    return m_timespanMetrics;
  }

 private:
  const std::vector<PerformanceMetric> m_timespanMetrics = {
      PerformanceMetric::TURBO_MODULE_SETUP,
  }; // TODO: rest of metrics
  const std::vector<PerformanceMetric> m_valueMetrics = {
      PerformanceMetric::BUNDLE_SIZE,
  }; //

  std::unordered_map<size_t, RNInstanceMetrics> m_metricsByInstanceId;
};

} // namespace rnoh
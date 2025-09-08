/**
 * Copyright (c) 2025 Huawei Technologies Co., Ltd.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#pragma once
#include <atomic>
#include <chrono>
#include <cstdint>
#include <deque>
#include <functional>
#include <memory>
#include <mutex>
#include <string>

#include "RNOH/Performance/RNOHMarker.h"
#include "RNOH/TaskExecutor/TaskExecutor.h"
#include "RNOH/UITicker.h"

namespace rnoh {

class JSFpsMonitor {
 public:
  JSFpsMonitor(
      UITicker::Shared ticker,
      std::shared_ptr<TaskExecutor> taskExecutor);
  ~JSFpsMonitor();

  void start();
  void stop();
  void setPublishCallback(std::function<void(double)> cb);

 private:
  class JSProductivityMarkerListener : public RNOHMarker::RNOHMarkerListener {
   public:
    JSProductivityMarkerListener(JSFpsMonitor& monitor);
    void logMarker(
        RNOHMarker::RNOHMarkerId markerId,
        const std::string& tag,
        double timestamp) override;

   private:
    JSFpsMonitor& parentMonitor;
  };
  struct UIFrame {
    int64_t startNs;
    int64_t endNs;
    bool jsHit{false};
    bool jsTickOnTime{false};
    UIFrame(int64_t start, int64_t end) : startNs(start), endNs(end) {}
  };

  /// Duration of the sliding window for FPS calculations in nanoseconds (1.0
  /// second)
  static constexpr int64_t WINDOW_DURATION_NS = 1'000'000'000;

  /// Default VSync period for 60Hz displays (1,000,000,000ns / 60fps)
  static constexpr int64_t DEFAULT_VSYNC_PERIOD_NS = 16'666'667;

  UITicker::Shared m_uiTicker;
  std::shared_ptr<TaskExecutor> m_taskExecutor;

  std::function<void()> tickerUnsubscribe{nullptr};

  std::deque<int64_t> jsCompletionNs;
  std::deque<int64_t> jsEnqueuedNs;
  std::deque<int64_t> bridgeBusyTransitions;
  std::deque<int64_t> bridgeIdleTransitions;
  std::deque<UIFrame> uiFrames;
  mutable std::mutex dataMutex;

  std::atomic<bool> isMonitoring{false};

  std::function<void(double)> onFps{};

  void onJSWorkCompleted(double timestampMs);
  void onJSWorkEnqueued(double timestampMs);

  void onVSyncFrame(std::chrono::steady_clock::time_point timestamp);

  void correlateJSWorkWithUIFrame(UIFrame& frame);

  /**
   * Method to get the VSync period, which can be automatically adjusted by the
   * system based on the workload
   * @return The VSync period.
   */
  int64_t getVSyncPeriod();
  JSFpsMonitor::UIFrame createUIFrame(int64_t vsyncNs, int64_t vsyncPeriodNs);
  void cleanUpOldUIFrames(int64_t cutoffNs);
  void correlateCurrentUIFrame(
      UIFrame& frame,
      int64_t execNs,
      int64_t vsyncNs,
      int64_t vsyncPeriodNs);

  void addTimestampAndCleanup(
      std::deque<int64_t>& container,
      double timestampMs);
  template <typename T, typename GetTimestampFunc>
  void cleanUpOldEntries(
      std::deque<T>& container,
      int64_t cutoffTime,
      GetTimestampFunc getTimestamp);

  std::unique_ptr<JSProductivityMarkerListener> m_markerListener;
};

} // namespace rnoh

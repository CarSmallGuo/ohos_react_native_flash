/**
 * Copyright (c) 2024 Huawei Technologies Co., Ltd.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include "JSFPSMonitor.h"
#include <glog/logging.h>
#include <iomanip>

namespace rnoh {

static constexpr double MS_TO_NS = 1e6; // 1ms = 1,000,000ns
static constexpr double SEC_TO_NS = 1e9; // 1s = 1,000,000,000ns

JSFPSMonitor::JSFPSMonitor(
    UITicker::Shared ticker,
    std::shared_ptr<TaskExecutor> taskExecutorParam)
    : uiTicker(ticker), taskExecutor(taskExecutorParam) {
  m_markerListener = std::make_unique<JSProductivityMarkerListener>(*this);
}

JSFPSMonitor::~JSFPSMonitor() {
  stop();
}

void JSFPSMonitor::start() {
  if (tickerUnsubscribe || !uiTicker || !taskExecutor) {
    return; // Already started or missing dependencies
  }

  // Subscribe to UI ticker for VSync-based frame windows
  tickerUnsubscribe = uiTicker->subscribe(
      [this](std::chrono::steady_clock::time_point timestamp) {
        // Execute VSync callback on JS thread using TaskExecutor
        this->taskExecutor->runTask(TaskThread::JS, [this, timestamp]() {
        processVSyncFrame(timestamp);
        });
      });

  isMonitoring.store(true);
  LOG(INFO) << "JSFPSMonitor started";
}

void JSFPSMonitor::stop() {
  isMonitoring.store(false);

  if (tickerUnsubscribe) {
    tickerUnsubscribe();
    tickerUnsubscribe = nullptr;
  }

  LOG(INFO) << "JSFPSMonitor stopped";
}

void JSFPSMonitor::onJSWorkCompleted(double timestampMs) {
  addTimestampAndCleanup(jsCompletionNs, timestampMs);
}

void JSFPSMonitor::onJSWorkEnqueued(double timestampMs) {
  addTimestampAndCleanup(jsEnqueuedNs, timestampMs);
}

void JSFPSMonitor::processVSyncFrame(
    std::chrono::steady_clock::time_point timestamp) {
  if (!isMonitoring.load()) {
    return;
  }

  // VSync signal timestamp
  int64_t vsyncNs = std::chrono::duration_cast<std::chrono::nanoseconds>(
                        timestamp.time_since_epoch())
                        .count();
  // Actual execution time on JS thread when processing this callback
  int64_t execNs = std::chrono::duration_cast<std::chrono::nanoseconds>(
                       std::chrono::steady_clock::now().time_since_epoch())
                       .count();
  int64_t vsyncPeriodNs = getVSyncPeriod();

  {
    std::lock_guard<std::mutex> lock(dataMutex);

    FrameWindow currentFrame = createFrameWindow(vsyncNs, vsyncPeriodNs);
    frameWindows.push_back(currentFrame);

    cleanupOldFrameWindows(vsyncNs);
    correlateCurrentFrame(frameWindows.back(), execNs, vsyncNs, vsyncPeriodNs);

    // Compute and publish FPS
    if (!frameWindows.empty() && onFps) {
      int jsHitFrames = std::count_if(
          frameWindows.begin(), frameWindows.end(), [](const FrameWindow& f) {
            return f.jsHit;
          });
      double windowDurationSec =
          (frameWindows.back().endNs - frameWindows.front().startNs) /
          SEC_TO_NS;
      double jsFps =
          windowDurationSec > 0 ? jsHitFrames / windowDurationSec : 0.0;

      // NOTE: Calling onFps while holding mutex could cause deadlocks if the
      // callback tries to call back into JSFPSMonitor methods.
      onFps(jsFps);
    }
  }
}

void JSFPSMonitor::correlateJSWorkWithFrame(FrameWindow& frame) {
  // If JS didn't run in time, this frame cannot be counted as a hit
  if (!frame.jsTickOnTime) {
    return;
  }
  // Case 1: Check if any actual JS work completion falls within this frame
  // window
  for (auto it = jsCompletionNs.begin(); it != jsCompletionNs.end(); ++it) {
    if (*it >= frame.startNs && *it < frame.endNs) {
      frame.jsHit = true;
      return;
    }
  }
  // Case 2: Bridge ended idle AND no UI work enqueued in this frame
  bool workEnqueuedInFrame = false;
  for (auto it = jsEnqueuedNs.begin(); it != jsEnqueuedNs.end(); ++it) {
    if (*it >= frame.startNs && *it < frame.endNs) {
      workEnqueuedInFrame = true;
      break;
    }
  }
  if (!workEnqueuedInFrame) {
    frame.jsHit = true;
  }
}

JSFPSMonitor::JSProductivityMarkerListener::JSProductivityMarkerListener(
    JSFPSMonitor& monitor)
    : RNOHMarker::RNOHMarkerListener(true), parentMonitor(monitor) {}

void JSFPSMonitor::JSProductivityMarkerListener::logMarker(
    RNOHMarker::RNOHMarkerId markerId,
    const std::string& tag,
    double timestamp) {
  // Track JS work completion events that contribute to UI updates
  switch (markerId) {
    case RNOHMarker::RNOHMarkerId::FABRIC_COMMIT_START:
      parentMonitor.onJSWorkEnqueued(timestamp);
      break;
    case RNOHMarker::RNOHMarkerId::FABRIC_COMMIT_END:
      parentMonitor.onJSWorkCompleted(timestamp);
      break;

    case RNOHMarker::RNOHMarkerId::FABRIC_UPDATE_UI_MAIN_THREAD_START:
      parentMonitor.onJSWorkCompleted(timestamp);
      break;

    case RNOHMarker::RNOHMarkerId::FABRIC_UPDATE_UI_MAIN_THREAD_END:
      parentMonitor.onJSWorkCompleted(timestamp);
      break;

    case RNOHMarker::RNOHMarkerId::FABRIC_BATCH_EXECUTION_START:
      parentMonitor.onJSWorkEnqueued(timestamp);
      break;

    case RNOHMarker::RNOHMarkerId::FABRIC_BATCH_EXECUTION_END:
      parentMonitor.onJSWorkCompleted(timestamp);
      break;

    case RNOHMarker::RNOHMarkerId::FABRIC_FINISH_TRANSACTION_START:
      parentMonitor.onJSWorkCompleted(timestamp);
      break;

    case RNOHMarker::RNOHMarkerId::FABRIC_FINISH_TRANSACTION_END:
      parentMonitor.onJSWorkCompleted(timestamp);
      break;

    default:
      // Only track markers that indicate JS work completion affecting UI
      break;
  }
}

void JSFPSMonitor::setPublishCallback(std::function<void(double)> cb) {
  onFps = std::move(cb);
}

// VSyncPeriod can be automatically adjusted by the system based on the workload
int64_t JSFPSMonitor::getVSyncPeriod() {
  int64_t vsyncPeriodNs = DEFAULT_VSYNC_PERIOD_NS;
  if (uiTicker) {
    if (auto period = uiTicker->getPeriodNs()) {
      vsyncPeriodNs = *period;
    }
  }
  return vsyncPeriodNs;
}

JSFPSMonitor::FrameWindow JSFPSMonitor::createFrameWindow(
    int64_t vsyncNs,
    int64_t vsyncPeriodNs) {
  int64_t windowStartNs = frameWindows.empty() ? (vsyncNs - vsyncPeriodNs)
                                               : frameWindows.back().endNs;
  return FrameWindow(windowStartNs, vsyncNs);
}

void JSFPSMonitor::cleanupOldFrameWindows(int64_t cutoffNs) {
  auto cutoff = cutoffNs - WINDOW_DURATION_NS;
  cleanupOldEntries(frameWindows, cutoff, [](const FrameWindow& frame) {
    return frame.endNs;
  });
}

void JSFPSMonitor::correlateCurrentFrame(
    FrameWindow& frame,
    int64_t execNs,
    int64_t vsyncNs,
    int64_t vsyncPeriodNs) {
  const int64_t onTimeToleranceNs = vsyncPeriodNs + (vsyncPeriodNs / 2);
  frame.jsTickOnTime = (execNs - vsyncNs) <= onTimeToleranceNs;
  correlateJSWorkWithFrame(frame);
}

void JSFPSMonitor::addTimestampAndCleanup(
    std::deque<int64_t>& container,
    double timestampMs) {
  std::lock_guard<std::mutex> lock(dataMutex);
  auto timestampNs = static_cast<int64_t>(timestampMs * MS_TO_NS);
  container.push_back(timestampNs);

  // Clean old entries outside window
  auto cutoffNs = timestampNs - WINDOW_DURATION_NS;
  cleanupOldEntries(
      container, cutoffNs, [](const int64_t& timestamp) { return timestamp; });
}

template <typename T, typename GetTimestampFunc>
void JSFPSMonitor::cleanupOldEntries(
    std::deque<T>& container,
    int64_t cutoffTime,
    GetTimestampFunc getTimestamp) {
  while (!container.empty() && getTimestamp(container.front()) < cutoffTime) {
    container.pop_front();
  }
}

} // namespace rnoh
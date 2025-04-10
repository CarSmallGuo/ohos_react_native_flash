/**
 * Copyright (c) 2024 Huawei Technologies Co., Ltd.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#pragma once

#include <arkui/ui_input_event.h>
#include <unordered_map>
#include "RNOH/TouchTarget.h"

namespace rnoh {
/**
 * @internal
 */
struct TouchPoint {
  int32_t id;
  float force;
  int32_t nodeX;
  int32_t nodeY;
  int32_t screenX;
  int32_t screenY;
};

/**
 * @api
 */
class TouchEventDispatcher {
 public:
  using TouchId = int;

  void dispatchTouchEvent(
      ArkUI_UIInputEvent* event,
      TouchTarget::Shared const& rootTarget);
    
  void dispatchArkTSTouchEvent(
    const folly::dynamic& event,
    TouchTarget::Shared const& rootTarget);

  /**
   * @internal
   * Native apps can place  inside a Scroll component. When that Scroll
   * is being scrolled, RN shouldn't recognize swipe gestures as clicks. To
   * achieve this, RN needs to receive a CANCEL event. At the time of creating
   * this method, the platform didn't send the CANCEL touch event, so RNOH
   * provides a way for RN developers to cancel those events manually. They can
   * register an appropriate onScroll callback and call
   * rnohCoreContext.cancelTouches().
   */
  void cancelActiveTouches();

  /**
   * @internal
   */
  void cancelTouchTargetEvent(TouchTarget::Weak weakTouchTarget);

 private:
  void findTargetAndSendTouchEvent(
    TouchTarget::Shared const& rootTarget, 
    std::vector<TouchPoint>& activeTouchPoints, 
    int32_t action, 
    int64_t timestamp,
    bool isTouchEventFromArkTS = false);
    
  TouchTarget::Shared registerTargetForTouch(
      TouchPoint touchPoint,
      TouchTarget::Shared const& rootTarget);
  bool canIgnoreMoveEvent(facebook::react::TouchEvent currentEvent);
  bool maybeCancelPreviousTouchEvent(
      double timestampInMs,
      TouchTarget::Shared touchTarget,
      TouchTarget::Shared const& rootTarget);
  void sendEvent(
      facebook::react::Touches const& touches,
      facebook::react::Touches const& changedTouches,
      int32_t action);

  std::unordered_map<TouchId, TouchTarget::Weak> m_touchTargetByTouchId;
  facebook::react::TouchEvent m_previousEvent;
};
} // namespace rnoh

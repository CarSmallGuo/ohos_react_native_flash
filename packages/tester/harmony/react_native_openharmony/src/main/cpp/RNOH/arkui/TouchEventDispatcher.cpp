/**
 * Copyright (c) 2024 Huawei Technologies Co., Ltd.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include "TouchEventDispatcher.h"
#include <glog/logging.h>
#include <set>
#include "RNOH/Assert.h"

namespace rnoh {
using Point = facebook::react::Point;

int32_t convertFromArkTSToUITouchEventAction(int32_t action) {
  if (action == 0) {
      return UI_TOUCH_EVENT_ACTION_DOWN;
  }
  else if (action == 1) {
      return UI_TOUCH_EVENT_ACTION_UP;
  }
  else if (action == 2) {
      return UI_TOUCH_EVENT_ACTION_MOVE;
  }
  else if (action == 3) {
      return UI_TOUCH_EVENT_ACTION_CANCEL;
  }
  return action;    
}

static std::pair<TouchTarget::Shared, Point> findTargetForTouchPoint(
    Point const& point,
    TouchTarget::Shared const& target,
    bool isTouchEventFromArkTS = false) {
  if (!isTouchEventFromArkTS && target->shouldHandleOnlyArkTSTouchEvents()) {
        return std::make_pair(nullptr, Point{});
  }  

  bool canHandleTouch = target->canHandleTouch() &&
      target->containsPoint(point) &&
      (target->getTouchEventEmitter() != nullptr);
  bool canChildrenHandleTouch = target->canChildrenHandleTouch() &&
      target->containsPointInBoundingBox(point);

  if (canChildrenHandleTouch) {
    auto children = target->getTouchTargetChildren();
    // we want to check the children in reverse order, since the last child is
    // the topmost one
    std::reverse(children.begin(), children.end());
    for (auto const& child : children) {
      if (child == nullptr) {
        RNOH_ASSERT(child != nullptr);
        continue;
      }
      auto childPoint = target->computeChildPoint(point, child);
      auto result = findTargetForTouchPoint(childPoint, child);
      if (result.first != nullptr) {
        return result;
      }
    }
  }

  if (canHandleTouch) {
    return std::make_pair(target, point);
  }

  return std::make_pair(nullptr, Point{});
}

std::optional<facebook::react::Touch> convertTouchPointToReactTouch(
    TouchPoint const& touchPoint,
    TouchTarget::Shared const& target,
    double timestampSeconds,
    TouchTarget::Shared const& rootTarget) {
  Point rootPoint{
      .x = static_cast<facebook::react::Float>(touchPoint.nodeX),
      .y = static_cast<facebook::react::Float>(touchPoint.nodeY)};

  Point screenPoint{
      .x = static_cast<facebook::react::Float>(touchPoint.screenX),
      .y = static_cast<facebook::react::Float>(touchPoint.screenY)};

  facebook::react::Point touchTargetPoint;
  auto shouldCancelTouch = false;
  std::vector<TouchTarget::Shared> parents;
  auto currentTarget = target;
  while (currentTarget != rootTarget) {
    if (currentTarget == nullptr) {
      shouldCancelTouch = true;
      break;
    }
    parents.push_back(currentTarget);
    currentTarget = currentTarget->getTouchTargetParent();
  }
  parents.push_back(currentTarget);

  if (shouldCancelTouch) {
    return std::nullopt;
  } else {
    touchTargetPoint = rootPoint;
    for (auto i = parents.size() - 1; i > 0; i--) {
      touchTargetPoint =
          parents[i]->computeChildPoint(touchTargetPoint, parents[i - 1]);
    }
  }

  facebook::react::Touch touch = {
      .pagePoint = rootPoint,
      .offsetPoint = touchTargetPoint,
      .screenPoint = screenPoint,
      .identifier = touchPoint.id,
      .target = target->getTouchTargetTag(),
      .force = touchPoint.force,
      .timestamp = timestampSeconds};

  return touch;
}

bool isParentHandlingTouches(
    TouchTarget::Shared touchTarget,
    TouchTarget::Shared const& rootTarget) {
  auto tmpTouchTarget = touchTarget;
  while (tmpTouchTarget && tmpTouchTarget != rootTarget) {
    if (tmpTouchTarget->isHandlingTouches()) {
      return true;
    }
    tmpTouchTarget = tmpTouchTarget->getTouchTargetParent();
  }
  return false;
}

bool TouchEventDispatcher::canIgnoreMoveEvent(
    facebook::react::TouchEvent currentEvent) {
  if (m_previousEvent.touches.empty()) {
    return false;
  }
  for (auto touch : currentEvent.changedTouches) {
    auto previousTouch = m_previousEvent.touches.find(touch);
    if (previousTouch != m_previousEvent.touches.end()) {
      auto dx = previousTouch->pagePoint.x - touch.pagePoint.x;
      auto dy = previousTouch->pagePoint.y - touch.pagePoint.y;
      if ((dx * dx + dy * dy) > 1) {
        return false;
      }
    } else {
      LOG(ERROR) << "Moved touch with id: " << touch.identifier
                 << " could not be found in previous touch event.";
    }
  }
  return true;
}

TouchPoint getActiveTouchFromEvent(ArkUI_UIInputEvent* event) {
  TouchPoint actionTouch{};
  auto screenX = int32_t(OH_ArkUI_PointerEvent_GetDisplayX(event));
  auto screenY = int32_t(OH_ArkUI_PointerEvent_GetDisplayY(event));
  auto touchPointCount = OH_ArkUI_PointerEvent_GetPointerCount(event);

  for (auto idx = 0; idx < touchPointCount; idx++) {
    if (screenX ==
            int32_t(OH_ArkUI_PointerEvent_GetDisplayXByIndex(event, idx)) &&
        screenY ==
            int32_t(OH_ArkUI_PointerEvent_GetDisplayYByIndex(event, idx))) {
      actionTouch = TouchPoint{
          .id = OH_ArkUI_PointerEvent_GetPointerId(event, idx),
          .force = OH_ArkUI_PointerEvent_GetPressure(event, idx),
          .nodeX = int32_t(OH_ArkUI_PointerEvent_GetX(event)),
          .nodeY = int32_t(OH_ArkUI_PointerEvent_GetY(event)),
          .screenX = int32_t(OH_ArkUI_PointerEvent_GetDisplayX(event)),
          .screenY = int32_t(OH_ArkUI_PointerEvent_GetDisplayY(event))};
      break;
    }
  }
  return actionTouch;
}

TouchPoint getActiveTouchFromArkTSTouchEvent(const folly::dynamic& event) {
  // Since the ArkTS API does not provide information about the active touch point, the touch point at index 0 is returned.
  TouchPoint actionTouch{};  
  if (event["touches"].size() == 0) {
        return actionTouch;
  }
    
  actionTouch = TouchPoint{
      .id = int32_t(event["touches"][0]["id"].asInt()),
      .force = float(event["pressure"].asDouble()),
      .nodeX = int32_t(event["touches"][0]["x"].asDouble()),
      .nodeY = int32_t(event["touches"][0]["y"].asDouble()),
      .screenX = int32_t(event["touches"][0]["displayX"].asDouble()),
      .screenY = int32_t(event["touches"][0]["displayY"].asDouble())};
  return actionTouch;
}

std::vector<TouchPoint> getTouchesFromEvent(ArkUI_UIInputEvent* event) {
  std::vector<TouchPoint> result;
  auto touchPointCount = OH_ArkUI_PointerEvent_GetPointerCount(event);
  result.reserve(touchPointCount);
  for (auto idx = 0; idx < touchPointCount; idx++) {
    result.emplace_back(TouchPoint{
        .id = OH_ArkUI_PointerEvent_GetPointerId(event, idx),
        .force = OH_ArkUI_PointerEvent_GetPressure(event, idx),
        .nodeX = int32_t(OH_ArkUI_PointerEvent_GetXByIndex(event, idx)),
        .nodeY = int32_t(OH_ArkUI_PointerEvent_GetYByIndex(event, idx)),
        .screenX =
            int32_t(OH_ArkUI_PointerEvent_GetDisplayXByIndex(event, idx)),
        .screenY =
            int32_t(OH_ArkUI_PointerEvent_GetDisplayYByIndex(event, idx))});
  }
  return result;
}

std::vector<TouchPoint> getTouchesFromArkTSTouchEvent(const folly::dynamic& event) {
  std::vector<TouchPoint> result;
  auto touchPointCount = event["touches"].size();
  result.reserve(touchPointCount);
  for (auto idx = 0; idx < touchPointCount; idx++) {
    result.emplace_back(TouchPoint{
        .id = int32_t(event["touches"][idx]["id"].asInt()),
        .force = float(event["pressure"].asDouble()),
        .nodeX = int32_t(event["touches"][idx]["x"].asDouble()),
        .nodeY = int32_t(event["touches"][idx]["y"].asDouble()),
        .screenX =
            int32_t(event["touches"][idx]["displayX"].asDouble()),
        .screenY =
            int32_t(event["touches"][idx]["displayY"].asDouble())});
  }
  return result;
}

void TouchEventDispatcher::findTargetAndSendTouchEvent(
    TouchTarget::Shared const& rootTarget, 
    std::vector<TouchPoint>& activeTouchPoints, 
    int32_t action, 
    int64_t timestamp,
    bool isTouchEventFromArkTS
) {
    
  // react-native expects a timestamp in seconds (because rn multiplies the
  // value by 1e3). The timestamp passed by ArkUI is in nanoseconds. We convert
  // it first to miliseconds before casting to lose unnecessary precision. Then
  // we cast it to a double and convert it to seconds.
  double timestampSeconds = static_cast<double>(timestamp) / 1e9;
    
  facebook::react::Touches touches(m_previousEvent.touches);
  facebook::react::Touches changedTouches;
  facebook::react::Touches cancelTouches;

  for (auto activeTouch : activeTouchPoints) {
    if (action == UI_TOUCH_EVENT_ACTION_DOWN) {
      auto [touchTarget, touchPoint] = findTargetForTouchPoint(
          Point{
              .x = static_cast<facebook::react::Float>(activeTouch.nodeX),
              .y = static_cast<facebook::react::Float>(activeTouch.nodeY)},
          rootTarget, isTouchEventFromArkTS);
      if (touchTarget == nullptr) {
        continue;
      }
      if (isParentHandlingTouches(touchTarget, rootTarget)) {
        continue;
      }
      registerTargetForTouch(activeTouch, touchTarget);
    } else if (auto touchTargetEntry =
                   m_touchTargetByTouchId.find(activeTouch.id);
               touchTargetEntry != m_touchTargetByTouchId.end()) {
      auto touchTarget = touchTargetEntry->second.lock();
      if (touchTarget == nullptr) {
        continue;
      }
      auto hasCancelled = maybeCancelPreviousTouchEvent(
          timestampSeconds, touchTarget, rootTarget);
      if (hasCancelled) {
        m_touchTargetByTouchId.erase(activeTouch.id);
        continue;
      }
    }

    auto it = m_touchTargetByTouchId.find(activeTouch.id);
    if (it == m_touchTargetByTouchId.end()) {
      VLOG(2) << "No target for current touch event with id: "
              << activeTouch.id;
      continue;
    }
    auto eventTarget = it->second.lock();
    if (eventTarget == nullptr) {
      LOG(WARNING) << "Target for current touch event has been deleted";
      m_touchTargetByTouchId.erase(it);
      continue;
    }

    auto touch = convertTouchPointToReactTouch(
        activeTouch, eventTarget, timestampSeconds, rootTarget);
    if (!touch.has_value() || action == UI_TOUCH_EVENT_ACTION_CANCEL) {
      Point rootPoint{
          .x = static_cast<facebook::react::Float>(activeTouch.nodeX),
          .y = static_cast<facebook::react::Float>(activeTouch.nodeY)};

      Point screenPoint{
          .x = static_cast<facebook::react::Float>(activeTouch.screenX),
          .y = static_cast<facebook::react::Float>(activeTouch.screenY)};

      facebook::react::Touch cancelTouch = {
          .pagePoint = rootPoint,
          .offsetPoint = {0, 0},
          .screenPoint = screenPoint,
          .identifier = activeTouch.id,
          .target = eventTarget->getTouchTargetTag(),
          .force = activeTouch.force,
          .timestamp = timestampSeconds};

      cancelTouches.insert(cancelTouch);
      continue;
    }

    changedTouches.insert(touch.value());
  }

  if (!cancelTouches.empty()) {
    sendEvent({}, cancelTouches, UI_TOUCH_EVENT_ACTION_CANCEL);
  }

  if (changedTouches.empty()) {
    return;
  }

  if (action == UI_TOUCH_EVENT_ACTION_MOVE) {
    touches = changedTouches;
  } else {
    auto touch = *(changedTouches.begin());
    if (action == UI_TOUCH_EVENT_ACTION_UP) {
      touches.erase(touch);
    } else {
      // update touches and targetTouches with the new touch object
      touches.erase(touch);
      touches.insert(touch);
    }
  }
    
  sendEvent(touches, changedTouches, action);    
}

void TouchEventDispatcher::dispatchArkTSTouchEvent(
    const folly::dynamic& event,
    TouchTarget::Shared const& rootTarget) {
  auto action = convertFromArkTSToUITouchEventAction(event["type"].asInt());  
  auto timestamp = event["timestamp"].asInt();
  std::vector<TouchPoint> activeTouchPoints;
    
  if (action == UI_TOUCH_EVENT_ACTION_MOVE) {
    activeTouchPoints = getTouchesFromArkTSTouchEvent(event);
  } else {
    activeTouchPoints = {getActiveTouchFromArkTSTouchEvent(event)};
  }
    
  findTargetAndSendTouchEvent(
    rootTarget, 
    activeTouchPoints, 
    action, 
    timestamp, 
    true);
}

void TouchEventDispatcher::dispatchTouchEvent(
    ArkUI_UIInputEvent* event,
    TouchTarget::Shared const& rootTarget) {
  auto action = OH_ArkUI_UIInputEvent_GetAction(event);
  auto timestamp = OH_ArkUI_UIInputEvent_GetEventTime(event);
  std::vector<TouchPoint> activeTouchPoints;

  if (action == UI_TOUCH_EVENT_ACTION_MOVE) {
    activeTouchPoints = getTouchesFromEvent(event);
  } else {
    activeTouchPoints = {getActiveTouchFromEvent(event)};
  }

  findTargetAndSendTouchEvent(
    rootTarget, 
    activeTouchPoints, 
    action, 
    timestamp, 
    false);
}

TouchTarget::Shared TouchEventDispatcher::registerTargetForTouch(
    TouchPoint activeTouch,
    TouchTarget::Shared const& touchTarget) {
  auto id = activeTouch.id;
  if (m_touchTargetByTouchId.find(id) != m_touchTargetByTouchId.end()) {
    LOG(ERROR) << "Touch with id " << id << " already exists";
    return nullptr;
  }

  if (touchTarget) {
    m_touchTargetByTouchId.emplace(activeTouch.id, touchTarget);
    VLOG(2) << "Touch with id " << id << " started on target with tag "
            << touchTarget->getTouchTargetTag();
    return touchTarget;
  }
  return nullptr;
}

bool TouchEventDispatcher::maybeCancelPreviousTouchEvent(
    double timestampInSecs,
    TouchTarget::Shared touchTarget,
    TouchTarget::Shared const& rootTarget) {
  if (!isParentHandlingTouches(touchTarget, rootTarget)) {
    return false;
  }

  // create new touch event based on the previously emitted event
  auto touchCancelEvent = m_previousEvent;
  touchCancelEvent.targetTouches = {};
  touchCancelEvent.changedTouches = {};
  touchCancelEvent.touches = {};

  for (auto touch : m_previousEvent.touches) {
    if (touch.target != touchTarget->getTouchTargetTag())
      continue;

    if (timestampInSecs > 0) {
      touch.timestamp = timestampInSecs;
    }
    touchCancelEvent.changedTouches.insert(touch);
  }

  // emit cancel event
  DLOG(INFO) << "TOUCH::CANCEL";
  touchTarget->getTouchEventEmitter()->onTouchCancel(touchCancelEvent);
  return true;
}

void TouchEventDispatcher::sendEvent(
    facebook::react::Touches const& touches,
    facebook::react::Touches const& changedTouches,
    int32_t action) {
  std::unordered_map<TouchTarget::Shared, facebook::react::Touches>
      touchesByTarget;

  for (auto const& touch : changedTouches) {
    auto touchTargetIt = m_touchTargetByTouchId.find(touch.identifier);
    if (touchTargetIt == m_touchTargetByTouchId.end()) {
      LOG(ERROR) << "Touch with id " << touch.identifier
                 << " has no target associated with it";
      continue;
    }

    auto touchTarget = touchTargetIt->second.lock();
    if (touchTarget == nullptr) {
      m_touchTargetByTouchId.erase(touchTargetIt);
      continue;
    }

    touchesByTarget[touchTarget].insert(touch);

    if (action == UI_TOUCH_EVENT_ACTION_UP ||
        action == UI_TOUCH_EVENT_ACTION_CANCEL) {
      m_touchTargetByTouchId.erase(touch.identifier);
    }
  }

  for (auto const& touch : touches) {
    auto touchTargetIt = m_touchTargetByTouchId.find(touch.identifier);
    if (touchTargetIt == m_touchTargetByTouchId.end()) {
      LOG(ERROR) << "Touch with id " << touch.identifier
                 << " has no target associated with it";
      continue;
    }

    auto touchTarget = touchTargetIt->second.lock();
    if (touchTarget == nullptr) {
      m_touchTargetByTouchId.erase(touchTargetIt);
      continue;
    }
    auto targetIter = touchesByTarget.find(touchTarget);
    if (targetIter != touchesByTarget.end()) {
      targetIter->second.insert(touch);
    }
  }
       
  for (auto const& [eventTarget, targetTouches] : touchesByTarget) {
    facebook::react::TouchEvent touchEvent{
        .touches = touches,
        .changedTouches = changedTouches,
        .targetTouches = targetTouches};

    if (action == UI_TOUCH_EVENT_ACTION_MOVE &&
        canIgnoreMoveEvent(touchEvent)) {
      continue;
    }
    
    m_previousEvent = touchEvent;
    switch (action) {
      case UI_TOUCH_EVENT_ACTION_DOWN:
        DLOG(INFO) << "TouchEventDispatcher::sendEvent DOWN";
        eventTarget->getTouchEventEmitter()->onTouchStart(touchEvent);
        break;
      case UI_TOUCH_EVENT_ACTION_MOVE:
        eventTarget->getTouchEventEmitter()->onTouchMove(touchEvent);
        break;
      case UI_TOUCH_EVENT_ACTION_UP:
        DLOG(INFO) << "TouchEventDispatcher::sendEvent UP";
        eventTarget->getTouchEventEmitter()->onTouchEnd(touchEvent);
        break;
      case UI_TOUCH_EVENT_ACTION_CANCEL:
      default:
        DLOG(INFO) << "TouchEventDispatcher::sendEvent CANCEL";
        eventTarget->getTouchEventEmitter()->onTouchCancel(touchEvent);
        break;
    }
  }
}

void TouchEventDispatcher::cancelActiveTouches() {
  for (auto touch : m_previousEvent.changedTouches) {
    if (m_touchTargetByTouchId.find(touch.identifier) ==
        m_touchTargetByTouchId.end()) {
      continue;
    }
    auto touchIdAndTouchTarget = m_touchTargetByTouchId.find(touch.identifier);
    auto touchTarget = touchIdAndTouchTarget->second.lock();
    if (touchTarget) {
      if (m_previousEvent.changedTouches.size() > 0) {
        m_touchTargetByTouchId.erase(touchIdAndTouchTarget->first);
        touchTarget->getTouchEventEmitter()->onTouchCancel(m_previousEvent);
      }
    }
  }
}

void TouchEventDispatcher::cancelTouchTargetEvent(
    TouchTarget::Weak weakTouchTarget) {
  auto touchTargetToCancel = weakTouchTarget.lock();
  if (touchTargetToCancel == nullptr) {
    return;
  }
  auto touchTargetByTouchId = m_touchTargetByTouchId;

  for (const auto& [touchId, weakActiveTouchTarget] : touchTargetByTouchId) {
    auto touchCancelEvent = m_previousEvent;
    touchCancelEvent.targetTouches = {};
    touchCancelEvent.changedTouches = {};
    touchCancelEvent.touches = {};
    auto activeTouchTarget = weakActiveTouchTarget.lock();
    if (activeTouchTarget == nullptr) {
      continue;
    }
    for (auto touch : m_previousEvent.touches) {
      if (touch.target != touchTargetToCancel->getTouchTargetTag() ||
          touch.identifier != touchId) {
        continue;
      }

      auto newTouch = touch;
      newTouch.timestamp = newTouch.timestamp + 1;
      newTouch.identifier = touchId;
      touchCancelEvent.changedTouches.insert(newTouch);
    }
    if (touchTargetToCancel->getTouchTargetTag() ==
        activeTouchTarget->getTouchTargetTag()) {
      m_touchTargetByTouchId.erase(touchId);
      auto eventEmitter = touchTargetToCancel->getTouchEventEmitter();
      if (eventEmitter != nullptr) {
        eventEmitter->onTouchCancel(touchCancelEvent);
      }
    }
  }
}

} // namespace rnoh

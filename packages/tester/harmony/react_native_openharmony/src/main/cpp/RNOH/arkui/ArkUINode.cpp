/**
 * Copyright (c) 2024 Huawei Technologies Co., Ltd.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include "ArkUINode.h"
#include <arkui/native_node.h>
#include <arkui/native_type.h>
#include <algorithm>
#include "NativeNodeApi.h"
#include "RNOH/Assert.h"
#include "conversions.h"
#include "react/renderer/graphics/Transform.h"

namespace rnoh {

const std::unordered_map<std::string, ArkUI_NodeType> NODE_TYPE_BY_ROLE_NAME = {
    {"button", ARKUI_NODE_BUTTON},
    {"togglebutton", ARKUI_NODE_TOGGLE},
    {"search", ARKUI_NODE_TEXT_INPUT},
    {"image", ARKUI_NODE_IMAGE},
    {"text", ARKUI_NODE_TEXT},
    {"adjustable", ARKUI_NODE_SLIDER},
    {"imagebutton", ARKUI_NODE_BUTTON},
    {"checkbox", ARKUI_NODE_CHECKBOX},
    {"menuitem", ARKUI_NODE_LIST_ITEM},
    {"progressbar", ARKUI_NODE_PROGRESS},
    {"radio", ARKUI_NODE_RADIO},
    {"scrollbar", ARKUI_NODE_SCROLL},
    {"switch", ARKUI_NODE_TOGGLE},
    {"list", ARKUI_NODE_LIST},
    {"cell", ARKUI_NODE_GRID_ITEM},
    {"grid", ARKUI_NODE_GRID},
    {"img", ARKUI_NODE_IMAGE},
    {"listitem", ARKUI_NODE_LIST_ITEM},
    {"marquee", ARKUI_NODE_IMAGE_ANIMATOR},
    {"meter", ARKUI_NODE_PROGRESS},
    {"option", ARKUI_NODE_LIST_ITEM},
    {"row", ARKUI_NODE_ROW},
    {"searchbox", ARKUI_NODE_TEXT_INPUT},
    {"slider", ARKUI_NODE_SLIDER},
    {"table", ARKUI_NODE_GRID},
};

const std::unordered_map<facebook::react::Role, ArkUI_NodeType>
    ROLE_BY_ROLE_TYPE = {
        {facebook::react::Role::Button, ARKUI_NODE_BUTTON},
        {facebook::react::Role::Cell, ARKUI_NODE_GRID_ITEM},
        {facebook::react::Role::Checkbox, ARKUI_NODE_CHECKBOX},
        {facebook::react::Role::Grid, ARKUI_NODE_GRID},
        {facebook::react::Role::Img, ARKUI_NODE_IMAGE},
        {facebook::react::Role::List, ARKUI_NODE_LIST},
        {facebook::react::Role::Listitem, ARKUI_NODE_LIST_ITEM},
        {facebook::react::Role::Marquee, ARKUI_NODE_IMAGE_ANIMATOR},
        {facebook::react::Role::Meter, ARKUI_NODE_PROGRESS},
        {facebook::react::Role::Option, ARKUI_NODE_LIST_ITEM},
        {facebook::react::Role::Progressbar, ARKUI_NODE_PROGRESS},
        {facebook::react::Role::Radio, ARKUI_NODE_RADIO},
        {facebook::react::Role::Row, ARKUI_NODE_ROW},
        {facebook::react::Role::Scrollbar, ARKUI_NODE_SCROLL},
        {facebook::react::Role::Searchbox, ARKUI_NODE_TEXT_INPUT},
        {facebook::react::Role::Slider, ARKUI_NODE_SLIDER},
        {facebook::react::Role::Switch, ARKUI_NODE_TOGGLE},
        {facebook::react::Role::Table, ARKUI_NODE_GRID},
};

std::optional<ArkUI_NodeType> roleNameToNodeType(const std::string& roleName) {
  auto it = NODE_TYPE_BY_ROLE_NAME.find(roleName);
  if (it != NODE_TYPE_BY_ROLE_NAME.end()) {
    return it->second;
  }
  return std::nullopt;
}

std::optional<ArkUI_NodeType> roleNameToNodeType(facebook::react::Role role) {
  auto it = ROLE_BY_ROLE_TYPE.find(role);
  if (it != ROLE_BY_ROLE_TYPE.end()) {
    return it->second;
  }
  return std::nullopt;
}

const std::unordered_map<std::string, ArkUI_AccessibilityActionType>
    ACTION_TYPE_BY_NAME = {
        {"activate", ARKUI_ACCESSIBILITY_ACTION_CLICK},
        {"longpress", ARKUI_ACCESSIBILITY_ACTION_LONG_CLICK},
        {"cut", ARKUI_ACCESSIBILITY_ACTION_CUT},
        {"copy", ARKUI_ACCESSIBILITY_ACTION_COPY},
        {"paste", ARKUI_ACCESSIBILITY_ACTION_PASTE},
};

std::optional<ArkUI_AccessibilityActionType> actionNameToType(
    const std::string& name) {
  auto it = ACTION_TYPE_BY_NAME.find(name);
  if (it != ACTION_TYPE_BY_NAME.end()) {
    return it->second;
  } else {
    return std::nullopt;
  }
}

std::optional<std::string> actionTypeToName(
    ArkUI_AccessibilityActionType type) {
  for (const auto& pair : ACTION_TYPE_BY_NAME) {
    if (pair.second == type) {
      return pair.first;
    }
  }
  return std::nullopt;
}

static constexpr std::array NODE_EVENT_TYPES{
    NODE_ON_ACCESSIBILITY_ACTIONS,
    NODE_ON_TOUCH_INTERCEPT};

static std::unordered_map<ArkUI_NodeHandle, ArkUINode*> NODE_BY_HANDLE;

static void receiveEvent(ArkUI_NodeEvent* event) {
  try {
    auto eventType = OH_ArkUI_NodeEvent_GetEventType(event);
    auto node = OH_ArkUI_NodeEvent_GetNodeHandle(event);
    auto it = NODE_BY_HANDLE.find(node);
    if (it == NODE_BY_HANDLE.end()) {
      DLOG(WARNING) << "Node with handle: " << node << " not found";
      return;
    }
    auto target = it->second;

    if (eventType == ArkUI_NodeEventType::NODE_TOUCH_EVENT) {
      // Node Touch events are handled in UIInputEventHandler instead
      return;
    }

    if (eventType == ArkUI_NodeEventType::NODE_ON_TOUCH_INTERCEPT) {
      auto inputEvent = OH_ArkUI_NodeEvent_GetInputEvent(event);
      target->onTouchIntercept(inputEvent);
      return;
    }

    auto componentEvent = OH_ArkUI_NodeEvent_GetNodeComponentEvent(event);
    if (componentEvent != nullptr) {
      target->onNodeEvent(eventType, componentEvent->data);
      return;
    }
    auto eventString = OH_ArkUI_NodeEvent_GetStringAsyncEvent(event);
    if (eventString != nullptr) {
      target->onNodeEvent(eventType, std::string_view(eventString->pStr));
      return;
    }
    target->onNodeEvent(eventType, event);
  } catch (std::exception& e) {
    LOG(ERROR) << e.what();
  }
}

ArkUINode::ArkUINode(ArkUI_NodeHandle nodeHandle) : m_nodeHandle(nodeHandle) {
  RNOH_ASSERT(nodeHandle != nullptr);
  DLOG(WARNING) << "ArkUINode constructor with nodeHandle is not recommended."
                << "Use ArkUINode(Context::Shared, ArkUI_NodeType) instead to"
                << "avoid issues with subwindows in custom components.";
  maybeThrow(NativeNodeApi::getInstance()->addNodeEventReceiver(
      m_nodeHandle, receiveEvent));
  NODE_BY_HANDLE.emplace(m_nodeHandle, this);
  for (auto eventType : NODE_EVENT_TYPES) {
    this->registerNodeEvent(eventType);
  }
}

ArkUINode::ArkUINode(const Context::Shared context, ArkUI_NodeType nodeType) {
  if (context != nullptr) {
    RNOH_ASSERT(context->nodeApi != nullptr);
    m_nodeApi = context->nodeApi;
  }
  m_nodeHandle = m_nodeApi->createNode(nodeType);
  RNOH_ASSERT(m_nodeHandle != nullptr);
  maybeThrow(NativeNodeApi::getInstance()->addNodeEventReceiver(
      m_nodeHandle, receiveEvent));
  NODE_BY_HANDLE.emplace(m_nodeHandle, this);
  for (auto eventType : NODE_EVENT_TYPES) {
    this->registerNodeEvent(eventType);
  }
}

ArkUINode::~ArkUINode() noexcept {
  for (auto eventType : NODE_EVENT_TYPES) {
    this->unregisterNodeEvent(eventType);
  }
  if (m_arkUINodeDelegate != nullptr) {
    m_arkUINodeDelegate->onArkUINodeDestroy(this);
  }
  auto it = NODE_BY_HANDLE.find(m_nodeHandle);
  if (it != NODE_BY_HANDLE.end()) {
    NODE_BY_HANDLE.erase(it);
  }
  NativeNodeApi::getInstance()->removeNodeEventReceiver(
      m_nodeHandle, receiveEvent);
  NativeNodeApi::getInstance()->disposeNode(m_nodeHandle);
}

void ArkUINode::setArkUINodeDelegate(ArkUINodeDelegate* delegate) {
  m_arkUINodeDelegate = delegate;
}

ArkUI_NodeHandle ArkUINode::getArkUINodeHandle() {
  return m_nodeHandle;
}

void ArkUINode::markDirty() {
  // TODO: maybe this can be passed as an arg here,
  // and Component Instance can decide which flag to set in each mutation
  NativeNodeApi::getInstance()->markDirty(
      getArkUINodeHandle(), ArkUI_NodeDirtyFlag::NODE_NEED_RENDER);
  NativeNodeApi::getInstance()->markDirty(
      getArkUINodeHandle(), ArkUI_NodeDirtyFlag::NODE_NEED_LAYOUT);
  NativeNodeApi::getInstance()->markDirty(
      getArkUINodeHandle(), ArkUI_NodeDirtyFlag::NODE_NEED_MEASURE);
}

ArkUINode& ArkUINode::setPosition(facebook::react::Point const& position) {
  ArkUI_NumberValue value[] = {
      static_cast<float>(position.x), static_cast<float>(position.y)};
  ArkUI_AttributeItem item = {value, sizeof(value) / sizeof(ArkUI_NumberValue)};
  m_nodeApi->setAttribute(m_nodeHandle, NODE_POSITION, &item);
  return *this;
}

ArkUINode& ArkUINode::setSize(facebook::react::Size const& size) {
  // 分维度缓存：只对变化的维度调用 setAttribute，
  // 避免不必要的 ArkUI PROPERTY_UPDATE_MEASURE 脏标记
  float newW = static_cast<float>(size.width);
  float newH = static_cast<float>(size.height);

  bool widthChanged = (m_cachedSetSizeWidth != newW);
  bool heightChanged = (m_cachedSetSizeHeight != newH);

  if (!widthChanged && !heightChanged) {
    return *this;
  }

  DLOG(INFO) << "[MeasureDiag] setSize w=" << size.width << " h=" << size.height
            << " widthChanged=" << widthChanged << " heightChanged=" << heightChanged;

  if (widthChanged) {
    m_cachedSetSizeWidth = newW;
    // HACK: ArkUI doesn't handle 0-sized views properly
    ArkUI_NumberValue widthValue[] = {
        static_cast<float>(size.width > 0 ? size.width : 0.01)};
    ArkUI_AttributeItem widthItem = {
        widthValue, sizeof(widthValue) / sizeof(ArkUI_NumberValue)};
    m_nodeApi->setAttribute(m_nodeHandle, NODE_WIDTH, &widthItem);
  }

  if (heightChanged) {
    m_cachedSetSizeHeight = newH;
    // HACK: ArkUI doesn't handle 0-sized views properly
    ArkUI_NumberValue heightValue[] = {
        static_cast<float>(size.height > 0 ? size.height : 0.01)};
    ArkUI_AttributeItem heightItem = {
        heightValue, sizeof(heightValue) / sizeof(ArkUI_NumberValue)};
    m_nodeApi->setAttribute(m_nodeHandle, NODE_HEIGHT, &heightItem);
  }

  // 保存尺寸（用于后续查询，如 syncLayoutMetricsFromArkUI）
  // 注意：这里保存的是 vp 值，不是物理像素
  this->saveSize(static_cast<int32_t>(size.width), static_cast<int32_t>(size.height));

  return *this;
}

void ArkUINode::saveSize(int32_t width, int32_t height) {
  m_measuredWidth = width;
  m_measuredHeight = height;
}

int32_t ArkUINode::getSavedWidth() {
  return m_measuredWidth;
}

int32_t ArkUINode::getSavedHeight() {
  return m_measuredHeight;
}

ArkUINode& ArkUINode::setHeight(float height) {
  ArkUI_NumberValue heightValue[] = {{.f32 = height}};
  ArkUI_AttributeItem heightItem = {
      heightValue, sizeof(heightValue) / sizeof(ArkUI_NumberValue)};

  m_nodeApi->setAttribute(m_nodeHandle, NODE_HEIGHT, &heightItem);
  return *this;
}

inline int32_t roundToInt(double value) {
  constexpr double HALF = 0.5;
  if (value >= 0) {
    return static_cast<int32_t>(value + HALF);
  } else {
    return -static_cast<int32_t>(-value + HALF);
  }
}

ArkUINode& ArkUINode::setLayoutRect(
    facebook::react::Point const& position,
    facebook::react::Size const& size,
    facebook::react::Float pointScaleFactor) {
  ArkUI_NumberValue value[] = {
      {.i32 = roundToInt(position.x * pointScaleFactor)},
      {.i32 = roundToInt(position.y * pointScaleFactor)},
      {.i32 = roundToInt(size.width * pointScaleFactor)},
      {.i32 = roundToInt(size.height * pointScaleFactor)}};
  this->saveSize(value[2].i32, value[3].i32);
  ArkUI_AttributeItem item = {value, sizeof(value) / sizeof(ArkUI_NumberValue)};
  DLOG(INFO) << "[MeasureDiag] setLayoutRect x=" << value[0].i32
            << " y=" << value[1].i32 << " w=" << value[2].i32
            << " h=" << value[3].i32;
  m_nodeApi->setAttribute(m_nodeHandle, NODE_LAYOUT_RECT, &item);
  return *this;
}

ArkUINode& ArkUINode::setLayoutRect(
    facebook::react::LayoutMetrics const& layoutMetrics) {
  setLayoutRect(
      layoutMetrics.frame.origin,
      layoutMetrics.frame.size,
      layoutMetrics.pointScaleFactor);
  return *this;
}

ArkUINode& ArkUINode::setWidth(float width) {
  ArkUI_NumberValue widthValue[] = {{.f32 = width}};
  ArkUI_AttributeItem widthItem = {
      widthValue, sizeof(widthValue) / sizeof(ArkUI_NumberValue)};

  m_nodeApi->setAttribute(m_nodeHandle, NODE_WIDTH, &widthItem);
  return *this;
}

ArkUINode& ArkUINode::setBorderWidth(
    facebook::react::BorderWidths const& borderWidths) {
  facebook::react::BorderWidths borderWidth;
  borderWidth.top = std::max(borderWidths.top, 0.0);
  borderWidth.right = std::max(borderWidths.right, 0.0);
  borderWidth.bottom = std::max(borderWidths.bottom, 0.0);
  borderWidth.left = std::max(borderWidths.left, 0.0);
  ArkUI_NumberValue borderWidthValue[] = {
      static_cast<float>(borderWidth.top),
      static_cast<float>(borderWidth.right),
      static_cast<float>(borderWidth.bottom),
      static_cast<float>(borderWidth.left)};

  ArkUI_AttributeItem borderWidthItem = {
      borderWidthValue, sizeof(borderWidthValue) / sizeof(ArkUI_NumberValue)};

  m_nodeApi->setAttribute(m_nodeHandle, NODE_BORDER_WIDTH, &borderWidthItem);
  return *this;
}

ArkUINode& ArkUINode::setBorderColor(
    facebook::react::BorderColors const& borderColors) {
  uint32_t borderTopColor = 0xff000000;
  uint32_t borderRightColor = 0xff000000;
  uint32_t borderBottomColor = 0xff000000;
  uint32_t borderLeftColor = 0xff000000;
  if (borderColors.top) {
    borderTopColor = (uint32_t)*borderColors.top;
  }
  if (borderColors.right) {
    borderRightColor = (uint32_t)*borderColors.right;
  }
  if (borderColors.bottom) {
    borderBottomColor = (uint32_t)*borderColors.bottom;
  }
  if (borderColors.left) {
    borderLeftColor = (uint32_t)*borderColors.left;
  }
  ArkUI_NumberValue borderColorValue[] = {
      {.u32 = borderTopColor},
      {.u32 = borderRightColor},
      {.u32 = borderBottomColor},
      {.u32 = borderLeftColor}};

  ArkUI_AttributeItem borderColorItem = {
      borderColorValue, sizeof(borderColorValue) / sizeof(ArkUI_NumberValue)};

  m_nodeApi->setAttribute(m_nodeHandle, NODE_BORDER_COLOR, &borderColorItem);
  return *this;
}

ArkUINode& ArkUINode::setBorderRadius(
    facebook::react::BorderRadii const& borderRadius) {
  /* React Native introduced partial support for elliptical radii in version
   * 0.76. https://github.com/facebook/react-native/pull/46009.
   *
   * The difference between OH and Android can be observed when a radius
   * uses a "%" unit on a non-square view.*/
  ArkUI_NumberValue borderRadiusValue[] = {
      static_cast<float>(
          (borderRadius.topLeft.horizontal + borderRadius.topLeft.vertical) /
          2),
      static_cast<float>(
          (borderRadius.topRight.horizontal + borderRadius.topRight.vertical) /
          2),
      static_cast<float>(
          (borderRadius.bottomLeft.horizontal +
           borderRadius.bottomLeft.vertical) /
          2),
      static_cast<float>(
          (borderRadius.bottomRight.horizontal +
           borderRadius.bottomRight.vertical) /
          2),
  };

  ArkUI_AttributeItem borderRadiusItem = {
      borderRadiusValue, sizeof(borderRadiusValue) / sizeof(ArkUI_NumberValue)};

  m_nodeApi->setAttribute(m_nodeHandle, NODE_BORDER_RADIUS, &borderRadiusItem);
  return *this;
}

ArkUINode& ArkUINode::setBorderStyle(
    facebook::react::BorderStyles const& borderStyles) {
  ArkUI_NumberValue borderStyleValue[] = {
      {.i32 = static_cast<int32_t>(
           rnoh::convertReactBorderStyleToArk(borderStyles.top))},
      {.i32 = static_cast<int32_t>(
           rnoh::convertReactBorderStyleToArk(borderStyles.right))},
      {.i32 = static_cast<int32_t>(
           rnoh::convertReactBorderStyleToArk(borderStyles.bottom))},
      {.i32 = static_cast<int32_t>(
           rnoh::convertReactBorderStyleToArk(borderStyles.left))}};

  ArkUI_AttributeItem borderStyleItem = {
      borderStyleValue, sizeof(borderStyleValue) / sizeof(ArkUI_NumberValue)};

  m_nodeApi->setAttribute(m_nodeHandle, NODE_BORDER_STYLE, &borderStyleItem);
  return *this;
}

ArkUINode& ArkUINode::setShadow(
    facebook::react::SharedColor const& shadowColor,
    facebook::react::Size const& shadowOffset,
    float const shadowOpacity,
    float const shadowRadius,
    facebook::react::Float pointScaleFactor) {
  if (shadowOpacity <= 0.0) {
    return *this;
  }
  float shadowOpacityValue = shadowOpacity > 1.0 ? 1.0 : shadowOpacity;
  uint32_t shadowColorValue = 0xff000000;
  if (shadowColor) {
    shadowColorValue = *shadowColor;
  }
  auto alpha = static_cast<uint32_t>(
      (float)((shadowColorValue >> 24) & (0xff)) * shadowOpacityValue);
  shadowColorValue = (alpha << 24) + (shadowColorValue & 0xffffff);
  float offsetXInPx = shadowOffset.width * pointScaleFactor;
  float offsetYInPx = shadowOffset.height * pointScaleFactor;
  float shadowRadiusInPx = shadowRadius * pointScaleFactor;
  ArkUI_NumberValue shadowValue[] = {
      {.f32 = shadowRadiusInPx},
      {.i32 = 0},
      {.f32 = offsetXInPx},
      {.f32 = offsetYInPx},
      {.i32 = 0},
      {.u32 = shadowColorValue},
      {.u32 = 0}};
  ArkUI_AttributeItem shadowItem = {
      .value = shadowValue,
      .size = sizeof(shadowValue) / sizeof(ArkUI_NumberValue)};
  m_nodeApi->setAttribute(m_nodeHandle, NODE_CUSTOM_SHADOW, &shadowItem);
  return *this;
}

/**
 * @deprecated This is internal method. Do not use it, it will be removed in
 * the future (latestRNOHVersion: 0.75.2)
 */
ArkUINode& ArkUINode::setHitTestMode(ArkUI_HitTestMode hitTestMode) {
  setAttribute(
      NODE_HIT_TEST_BEHAVIOR, {{.i32 = static_cast<int32_t>(hitTestMode)}});
  return *this;
}

/**
 * @deprecated The matching of pointerEvents and hitTestBehavior has been
 * moved to CppComponentInstance::onArkUINodeTouchIntercept (latestRNOHVersion:
 * 0.75.2)
 */
ArkUINode& ArkUINode::setHitTestMode(
    facebook::react::PointerEventsMode const& pointerEvents) {
  return *this;
}

ArkUINode& ArkUINode::setAccessibilityRole(std::string const& roleName) {
  if (roleName == "none") {
    m_nodeApi->resetAttribute(m_nodeHandle, NODE_ACCESSIBILITY_ROLE);
    return *this;
  }
  std::optional<ArkUI_NodeType> maybeNodeType = roleNameToNodeType(roleName);
  if (!maybeNodeType.has_value()) {
    DLOG(WARNING) << "Unsupported accessibility role: " << roleName;
    m_nodeApi->resetAttribute(m_nodeHandle, NODE_ACCESSIBILITY_ROLE);
    return *this;
  }
  auto nodeType = maybeNodeType.value();
  ArkUI_NumberValue value[] = {{.u32 = nodeType}};
  ArkUI_AttributeItem attr = {
      .value = value, .size = sizeof(nodeType) / sizeof(ArkUI_NumberValue)};
  m_nodeApi->setAttribute(m_nodeHandle, NODE_ACCESSIBILITY_ROLE, &attr);
  return *this;
}

ArkUINode& ArkUINode::setAccessibilityRole(facebook::react::Role roleName) {
  if (roleName == facebook::react::Role::None) {
    m_nodeApi->resetAttribute(m_nodeHandle, NODE_ACCESSIBILITY_ROLE);
    return *this;
  }
  std::optional<ArkUI_NodeType> maybeNodeType = roleNameToNodeType(roleName);
  if (!maybeNodeType.has_value()) {
    m_nodeApi->resetAttribute(m_nodeHandle, NODE_ACCESSIBILITY_ROLE);
    return *this;
  }
  auto nodeType = maybeNodeType.value();
  ArkUI_NumberValue value[] = {{.u32 = nodeType}};
  ArkUI_AttributeItem attr = {
      .value = value, .size = sizeof(nodeType) / sizeof(ArkUI_NumberValue)};
  m_nodeApi->setAttribute(m_nodeHandle, NODE_ACCESSIBILITY_ROLE, &attr);
  return *this;
}

ArkUINode& ArkUINode::setAccessibilityActions(
    const std::vector<facebook::react::AccessibilityAction>& rnActions) {
  std::vector<ArkUI_NumberValue> actionTypes;
  actionTypes.reserve(rnActions.size());
  for (const auto& rnAction : rnActions) {
    auto actionType = actionNameToType(rnAction.name);
    if (!actionType.has_value()) {
      DLOG(WARNING) << "Unsupported accessibility action: " << rnAction.name;
      continue;
    }
    actionTypes.push_back({.u32 = actionType.value()});
  }
  if (actionTypes.empty()) {
    m_nodeApi->resetAttribute(m_nodeHandle, NODE_ACCESSIBILITY_ACTIONS);
  } else {
    ArkUI_AttributeItem attr = {
        .value = actionTypes.data(),
        .size = static_cast<int32_t>(actionTypes.size())};
    m_nodeApi->setAttribute(m_nodeHandle, NODE_ACCESSIBILITY_ACTIONS, &attr);
  }
  return *this;
}

ArkUINode& ArkUINode::setAccessibilityDescription(
    std::string const& accessibilityDescription) {
  ArkUI_AttributeItem descriptionItem = {
      .string = accessibilityDescription.c_str()};
  m_nodeApi->setAttribute(
      m_nodeHandle, NODE_ACCESSIBILITY_DESCRIPTION, &descriptionItem);
  return *this;
}

ArkUINode& ArkUINode::setAccessibilityState(
    const facebook::react::AccessibilityState& rnState) {
  std::unique_ptr<
      ArkUI_AccessibilityState,
      decltype(&OH_ArkUI_AccessibilityState_Dispose)>
      state(
          OH_ArkUI_AccessibilityState_Create(),
          OH_ArkUI_AccessibilityState_Dispose);
  OH_ArkUI_AccessibilityState_SetDisabled(state.get(), rnState.disabled);
  OH_ArkUI_AccessibilityState_SetCheckedState(
      state.get(),
      rnState.checked == facebook::react::AccessibilityState::Checked);
  OH_ArkUI_AccessibilityState_SetSelected(state.get(), rnState.selected);
  ArkUI_AttributeItem item = {.object = state.get()};
  m_nodeApi->setAttribute(m_nodeHandle, NODE_ACCESSIBILITY_STATE, &item);
  return *this;
}

ArkUINode& ArkUINode::setAccessibilityState(
    const std::optional<facebook::react::AccessibilityState>& maybeA11yState) {
  if (!maybeA11yState.has_value()) {
    m_nodeApi->resetAttribute(m_nodeHandle, NODE_ACCESSIBILITY_STATE);
    return *this;
  }
  const auto& a11yState = maybeA11yState.value();
  std::unique_ptr<
      ArkUI_AccessibilityState,
      decltype(&OH_ArkUI_AccessibilityState_Dispose)>
      state(
          OH_ArkUI_AccessibilityState_Create(),
          OH_ArkUI_AccessibilityState_Dispose);
  OH_ArkUI_AccessibilityState_SetDisabled(state.get(), a11yState.disabled);
  OH_ArkUI_AccessibilityState_SetCheckedState(
      state.get(),
      a11yState.checked == facebook::react::AccessibilityState::Checked);
  OH_ArkUI_AccessibilityState_SetSelected(state.get(), a11yState.selected);
  ArkUI_AttributeItem item = {.object = state.get()};
  m_nodeApi->setAttribute(m_nodeHandle, NODE_ACCESSIBILITY_STATE, &item);
  return *this;
}

/**
 * @deprecated (latestRNOHVersion: 0.75.1)
 */
ArkUINode& ArkUINode::setAccessibilityLevel(
    facebook::react::ImportantForAccessibility importance) {
  ArkUI_NumberValue levelValue[] = {{.i32 = static_cast<int32_t>(importance)}};
  ArkUI_AttributeItem levelItem = {
      .value = levelValue,
      .size = sizeof(levelValue) / sizeof(ArkUI_NumberValue)};
  m_nodeApi->setAttribute(m_nodeHandle, NODE_ACCESSIBILITY_MODE, &levelItem);
  return *this;
}

ArkUINode& ArkUINode::setAccessibilityMode(
    facebook::react::ImportantForAccessibility importance) {
  switch (importance) {
    case facebook::react::ImportantForAccessibility::Auto:
      this->setAccessibilityMode(
          ArkUI_AccessibilityMode::ARKUI_ACCESSIBILITY_MODE_AUTO);
      break;
    case facebook::react::ImportantForAccessibility::Yes:
      this->setAccessibilityMode(
          ArkUI_AccessibilityMode::ARKUI_ACCESSIBILITY_MODE_ENABLED);
      break;
    case facebook::react::ImportantForAccessibility::No:
      this->setAccessibilityMode(
          ArkUI_AccessibilityMode::ARKUI_ACCESSIBILITY_MODE_DISABLED);
      break;
    case facebook::react::ImportantForAccessibility::NoHideDescendants:
      this->setAccessibilityMode(
          ArkUI_AccessibilityMode::
              ARKUI_ACCESSIBILITY_MODE_DISABLED_FOR_DESCENDANTS);
      break;
    default:
      DLOG(WARNING) << "Unsupported importantForAccessibility value";
  }
  return *this;
}

ArkUINode& ArkUINode::setAccessibilityMode(ArkUI_AccessibilityMode mode) {
  ArkUI_NumberValue value = {.i32 = mode};
  setAttribute(NODE_ACCESSIBILITY_MODE, {value});
  return *this;
}

ArkUINode& ArkUINode::setAccessibilityText(
    std::string const& accessibilityLabel) {
  ArkUI_AttributeItem textItem = {.string = accessibilityLabel.c_str()};
  m_nodeApi->setAttribute(m_nodeHandle, NODE_ACCESSIBILITY_TEXT, &textItem);
  return *this;
}

ArkUINode& ArkUINode::setAccessibilityGroup(bool enableGroup) {
  ArkUI_NumberValue groupValue[] = {{.i32 = static_cast<int32_t>(enableGroup)}};
  ArkUI_AttributeItem groupItem = {
      .value = groupValue,
      .size = sizeof(groupValue) / sizeof(ArkUI_NumberValue)};
  m_nodeApi->setAttribute(m_nodeHandle, NODE_ACCESSIBILITY_GROUP, &groupItem);
  return *this;
}

ArkUINode& ArkUINode::setId(std::string const& id) {
  if (m_cachedIdValid && m_cachedId == id) {
    return *this;
  }
  m_cachedId = id;
  m_cachedIdValid = true;
  ArkUI_AttributeItem idItem = {.string = id.c_str()};
  m_nodeApi->setAttribute(m_nodeHandle, NODE_ID, &idItem);
  return *this;
}

std::string ArkUINode::getId() const {
  auto idItem =
      NativeNodeApi::getInstance()->getAttribute(m_nodeHandle, NODE_ID);
  // 🔥 修复：如果 NODE_ID 属性未设置，返回空字符串而不是访问无效指针
  if (idItem == nullptr || idItem->string == nullptr) {
    return "";
  }
  return idItem->string;
}

int32_t ArkUINode::getUniqueId() const {
  int32_t uniqueId = -1;
  // OH_ArkUI_NodeUtils_GetNodeUniqueId requires API 20+
  int32_t result = OH_ArkUI_NodeUtils_GetNodeUniqueId(m_nodeHandle, &uniqueId);
  if (result != 0) {
    // 返回 -1 表示获取失败（可能是 API 版本不够或节点无效）
    return -1;
  }
  return uniqueId;
}

ArkUINode& ArkUINode::setBackgroundColor(
    facebook::react::SharedColor const& color) {
  // TODO: figure out if we need to update (to a clear value), or return early
  // here
  uint32_t colorValue = facebook::react::isColorMeaningful(color)
      ? *color
      : *facebook::react::clearColor();
  setBackgroundColor(colorValue);
  return *this;
}

ArkUINode& ArkUINode::setBackgroundColor(uint32_t color) {
  ArkUI_NumberValue preparedColorValue[] = {{.u32 = color}};
  ArkUI_AttributeItem colorItem = {
      preparedColorValue,
      sizeof(preparedColorValue) / sizeof(ArkUI_NumberValue)};
  m_nodeApi->setAttribute(m_nodeHandle, NODE_BACKGROUND_COLOR, &colorItem);
  return *this;
}

ArkUINode& ArkUINode::setTransform(
    facebook::react::Transform const& transform,
    facebook::react::Float pointScaleFactor) {
  if (pointScaleFactor == 0.0) {
    // NOTE: while pointScaleFactor shouldn't logically be zero, we probably
    // don't want to assert it in case some exotic use case requires it
    return *this;
  }

  // NOTE: ArkUI translation is in `px` units, while React Native uses `vp`
  // units, so we need to correct for the scale factor here
  // We do so by first scaling the view down (to vp), applying the transform,
  // and then scaling the transformed view back up (to px)
  auto preScale = facebook::react::Transform::Scale(
      1 / pointScaleFactor, 1 / pointScaleFactor, 1 / pointScaleFactor);
  auto postScale = facebook::react::Transform::Scale(
      pointScaleFactor, pointScaleFactor, pointScaleFactor);

  auto matrix = (postScale * transform * preScale).matrix;

  std::array<ArkUI_NumberValue, 16> transformValue;
  for (int i = 0; i < 16; i++) {
    transformValue[i] = {.f32 = static_cast<float>(matrix[i])};
  }

  ArkUI_AttributeItem transformItem = {
      transformValue.data(), transformValue.size()};
  m_nodeApi->setAttribute(m_nodeHandle, NODE_TRANSFORM, &transformItem);
  return *this;
}

ArkUINode& ArkUINode::setTranslate(float x, float y, float z) {
  ArkUI_NumberValue translateValue[] = {{.f32 = x}, {.f32 = y}, {.f32 = z}};
  ArkUI_AttributeItem translateItem = {
      translateValue, sizeof(translateValue) / sizeof(ArkUI_NumberValue)};
  m_nodeApi->setAttribute(m_nodeHandle, NODE_TRANSLATE, &translateItem);
  return *this;
}

ArkUINode& ArkUINode::setOpacity(facebook::react::Float opacity) {
  float fOpacity = (float)opacity;
  if (m_cachedOpacity == fOpacity) {
    return *this;
  }
  m_cachedOpacity = fOpacity;
  ArkUI_NumberValue opacityValue[] = {{.f32 = fOpacity}};
  ArkUI_AttributeItem opacityItem = {
      opacityValue, sizeof(opacityValue) / sizeof(ArkUI_NumberValue)};

  m_nodeApi->setAttribute(m_nodeHandle, NODE_OPACITY, &opacityItem);
  return *this;
}

ArkUINode& ArkUINode::setClip(bool clip) {
  auto isClip = static_cast<uint32_t>(clip);
  ArkUI_NumberValue clipValue[] = {{.u32 = isClip}};
  ArkUI_AttributeItem clipItem = {
      clipValue, sizeof(clipValue) / sizeof(ArkUI_NumberValue)};

  m_nodeApi->setAttribute(m_nodeHandle, NODE_CLIP, &clipItem);
  return *this;
}

ArkUINode& ArkUINode::setAlignment(Alignment alignment) {
  ArkUI_NumberValue alignmentValue[] = {
      {.i32 = static_cast<int32_t>(alignment)}};
  ArkUI_AttributeItem alignmentItem = {
      alignmentValue, sizeof(alignmentValue) / sizeof(ArkUI_NumberValue)};
  m_nodeApi->setAttribute(m_nodeHandle, NODE_ALIGNMENT, &alignmentItem);
  return *this;
}

ArkUINode& ArkUINode::setStackAlignment(int32_t alignment) {
  if (m_cachedStackAlignment == alignment) {
    return *this;
  }
  DLOG(INFO) << "[MeasureDiag] setStackAlignment CACHE_MISS old="
            << m_cachedStackAlignment << " new=" << alignment;
  m_cachedStackAlignment = alignment;
  ArkUI_NumberValue value[] = {{.i32 = alignment}};
  ArkUI_AttributeItem item = {.value = value, .size = 1};
  m_nodeApi->setAttribute(m_nodeHandle, NODE_STACK_ALIGN_CONTENT, &item);
  return *this;
}

ArkUINode& ArkUINode::setLayoutRectVp(float x, float y, float width, float height) {
  // 使用 NODE_LAYOUT_RECT 设置位置和尺寸
  // 注意：NODE_LAYOUT_RECT 接受整数值（物理像素），但我们传入 vp 值
  // ArkUI 内部会处理转换
  ArkUI_NumberValue value[] = {
      {.i32 = static_cast<int32_t>(x)},
      {.i32 = static_cast<int32_t>(y)},
      {.i32 = static_cast<int32_t>(width)},
      {.i32 = static_cast<int32_t>(height)}};
  this->saveSize(value[2].i32, value[3].i32);
  ArkUI_AttributeItem item = {value, sizeof(value) / sizeof(ArkUI_NumberValue)};
  m_nodeApi->setAttribute(m_nodeHandle, NODE_LAYOUT_RECT, &item);
  return *this;
}

ArkUINode& ArkUINode::setTranslateTransition(
    float translateX,
    float translateY,
    int32_t animationDurationMillis) {
  std::array<ArkUI_NumberValue, 5> translateValue = {
      ArkUI_NumberValue{.f32 = translateX},
      {.f32 = translateY},
      {.f32 = 0},
      {.i32 = animationDurationMillis},
      {.i32 = static_cast<int32_t>(ARKUI_CURVE_LINEAR)}};
  ArkUI_AttributeItem translateItem = {
      translateValue.data(), translateValue.size()};
  m_nodeApi->setAttribute(
      m_nodeHandle, NODE_TRANSLATE_TRANSITION, &translateItem);
  return *this;
}

ArkUINode& ArkUINode::resetTranslateTransition() {
  m_nodeApi->resetAttribute(m_nodeHandle, NODE_TRANSLATE_TRANSITION);
  return *this;
}

ArkUINode& ArkUINode::setOpacityTransition(int32_t animationDurationMillis) {
  std::array<ArkUI_NumberValue, 3> args = {
      ArkUI_NumberValue{.f32 = 0},
      {.i32 = animationDurationMillis},
      {.i32 = static_cast<int32_t>(ARKUI_CURVE_LINEAR)}};
  ArkUI_AttributeItem opacityItem = {args.data(), args.size()};
  m_nodeApi->setAttribute(m_nodeHandle, NODE_OPACITY_TRANSITION, &opacityItem);
  return *this;
}

ArkUINode& ArkUINode::resetOpacityTransition() {
  m_nodeApi->resetAttribute(m_nodeHandle, NODE_OPACITY_TRANSITION);
  return *this;
}

ArkUINode& ArkUINode::setOffset(float x, float y) {
  DLOG(INFO) << "[MeasureDiag] setOffset x=" << x << " y=" << y;
  ArkUI_NumberValue offsetValue[] = {{.f32 = x}, {.f32 = y}};
  ArkUI_AttributeItem offsetItem = {
      offsetValue, sizeof(offsetValue) / sizeof(ArkUI_NumberValue)};
  m_nodeApi->setAttribute(m_nodeHandle, NODE_OFFSET, &offsetItem);
  return *this;
}

ArkUINode& ArkUINode::setEnabled(bool enabled) {
  ArkUI_NumberValue value = {.i32 = int32_t(enabled)};
  ArkUI_AttributeItem item = {&value, 1};
  m_nodeApi->setAttribute(m_nodeHandle, NODE_ENABLED, &item);
  return *this;
}

ArkUINode& ArkUINode::resetAccessibilityText() {
  m_nodeApi->resetAttribute(m_nodeHandle, NODE_ACCESSIBILITY_TEXT);
  return *this;
}

void ArkUINode::onTouchIntercept(const ArkUI_UIInputEvent* event) {
  if (m_arkUINodeDelegate != nullptr) {
    m_arkUINodeDelegate->onArkUINodeTouchIntercept(event);
  }
}

bool ArkUINode::isFocused() {
  return m_nodeApi->getAttribute(m_nodeHandle, NODE_FOCUS_STATUS)->value[0].i32;
}

void ArkUINode::onNodeEvent(
    ArkUI_NodeEventType eventType,
    EventArgs& eventArgs) {
  switch (eventType) {
    case ArkUI_NodeEventType::NODE_ON_ACCESSIBILITY_ACTIONS: {
      auto maybeActionName = actionTypeToName(
          static_cast<ArkUI_AccessibilityActionType>(eventArgs[0].u32));
      if (!maybeActionName.has_value()) {
        DLOG(WARNING) << "Unsupported action type: " << eventArgs[0].u32;
        return;
      }
      const auto& actionName = maybeActionName.value();
      if (m_arkUINodeDelegate == nullptr) {
        DLOG(WARNING) << "Cancelled " << actionName << " � delegate is nullptr";
        return;
      }
      m_arkUINodeDelegate->onArkUINodeAccessibilityAction(this, actionName);
      break;
    }
  }
}

void ArkUINode::onNodeEvent(
    ArkUI_NodeEventType eventType,
    std::string_view eventString) {}

void ArkUINode::onNodeEvent(
    ArkUI_NodeEventType eventType,
    ArkUI_NodeEvent* event) {}

ArkUINode& ArkUINode::setFocusStatus(int32_t focus) {
  std::array<ArkUI_NumberValue, 1> value = {{{.i32 = focus}}};
  ArkUI_AttributeItem item = {value.data(), value.size()};
  m_nodeApi->setAttribute(m_nodeHandle, NODE_FOCUS_STATUS, &item);
  return *this;
}

ArkUINode&
ArkUINode::setMargin(float left, float top, float right, float bottom) {
  if (m_cachedMarginLeft == left && m_cachedMarginTop == top &&
      m_cachedMarginRight == right && m_cachedMarginBottom == bottom) {
    return *this;
  }
  m_cachedMarginLeft = left;
  m_cachedMarginTop = top;
  m_cachedMarginRight = right;
  m_cachedMarginBottom = bottom;
  DLOG(INFO) << "[MeasureDiag] setMargin CACHE_MISS l=" << left << " t=" << top
            << " r=" << right << " b=" << bottom;
  ArkUI_NumberValue value[] = {
      {.f32 = top}, {.f32 = right}, {.f32 = bottom}, {.f32 = left}};
  ArkUI_AttributeItem item = {value, sizeof(value) / sizeof(ArkUI_NumberValue)};
  m_nodeApi->setAttribute(m_nodeHandle, NODE_MARGIN, &item);
  return *this;
}

ArkUINode&
ArkUINode::setPadding(float left, float top, float right, float bottom) {
  if (m_cachedPaddingLeft == left && m_cachedPaddingTop == top &&
      m_cachedPaddingRight == right && m_cachedPaddingBottom == bottom) {
    return *this;
  }
  m_cachedPaddingLeft = left;
  m_cachedPaddingTop = top;
  m_cachedPaddingRight = right;
  m_cachedPaddingBottom = bottom;
  DLOG(INFO) << "[MeasureDiag] setPadding CACHE_MISS l=" << left << " t=" << top
            << " r=" << right << " b=" << bottom;
  ArkUI_NumberValue value[] = {
      {.f32 = top}, {.f32 = right}, {.f32 = bottom}, {.f32 = left}};
  ArkUI_AttributeItem item = {.value = value, .size = 4};
  m_nodeApi->setAttribute(m_nodeHandle, NODE_PADDING, &item);
  return *this;
}

ArkUINode& ArkUINode::setVisibility(ArkUI_Visibility visibility) {
  ArkUI_NumberValue value[] = {{.i32 = visibility}};
  ArkUI_AttributeItem item = {value, sizeof(value) / sizeof(ArkUI_NumberValue)};
  m_nodeApi->setAttribute(m_nodeHandle, NODE_VISIBILITY, &item);
  return *this;
}

ArkUINode& ArkUINode::setZIndex(float index) {
  std::array<ArkUI_NumberValue, 1> values = {{{.f32 = index}}};
  ArkUI_AttributeItem item = {values.data(), values.size()};
  m_nodeApi->setAttribute(m_nodeHandle, NODE_Z_INDEX, &item);
  return *this;
}

ArkUINode& ArkUINode::setFlexGrow(float flexGrow) {
  if (m_cachedFlexGrow == flexGrow) {
    return *this;
  }
  DLOG(INFO) << "[MeasureDiag] setFlexGrow CACHE_MISS old="
            << m_cachedFlexGrow << " new=" << flexGrow;
  m_cachedFlexGrow = flexGrow;
  ArkUI_NumberValue value[] = {{.f32 = flexGrow}};
  ArkUI_AttributeItem item = {.value = value, .size = 1};
  m_nodeApi->setAttribute(m_nodeHandle, NODE_FLEX_GROW, &item);
  return *this;
}

ArkUINode& ArkUINode::setFlexShrink(float flexShrink) {
  if (m_cachedFlexShrink == flexShrink) {
    return *this;
  }
  DLOG(INFO) << "[MeasureDiag] setFlexShrink CACHE_MISS old="
            << m_cachedFlexShrink << " new=" << flexShrink;
  m_cachedFlexShrink = flexShrink;
  ArkUI_NumberValue value[] = {{.f32 = flexShrink}};
  ArkUI_AttributeItem item = {.value = value, .size = 1};
  m_nodeApi->setAttribute(m_nodeHandle, NODE_FLEX_SHRINK, &item);
  return *this;
}

ArkUINode& ArkUINode::setFlexBasis(float flexBasis) {
  if (m_cachedFlexBasis == flexBasis) {
    return *this;
  }
  m_cachedFlexBasis = flexBasis;
  ArkUI_NumberValue value[] = {{.f32 = flexBasis}};
  ArkUI_AttributeItem item = {.value = value, .size = 1};
  m_nodeApi->setAttribute(m_nodeHandle, NODE_FLEX_BASIS, &item);
  return *this;
}

ArkUINode& ArkUINode::setAlignSelf(int32_t alignSelf) {
  if (m_cachedAlignSelf == alignSelf) {
    return *this;
  }
  DLOG(INFO) << "[MeasureDiag] setAlignSelf CACHE_MISS old="
            << m_cachedAlignSelf << " new=" << alignSelf;
  m_cachedAlignSelf = alignSelf;
  ArkUI_NumberValue value[] = {{.i32 = alignSelf}};
  ArkUI_AttributeItem item = {.value = value, .size = 1};
  m_nodeApi->setAttribute(m_nodeHandle, NODE_ALIGN_SELF, &item);
  return *this;
}

ArkUINode& ArkUINode::setJustifyContent(int32_t justifyContent) {
  // For Stack/Column/Row containers, use main axis alignment
  // NODE_COLUMN_JUSTIFY_CONTENT or NODE_ROW_JUSTIFY_CONTENT
  // For generic containers, we use NODE_STACK_ALIGN_CONTENT as a fallback
  ArkUI_NumberValue value[] = {{.i32 = justifyContent}};
  ArkUI_AttributeItem item = {.value = value, .size = 1};
  // Try to set both column and row justify content
  // The actual effect depends on the container type
  m_nodeApi->setAttribute(m_nodeHandle, NODE_COLUMN_JUSTIFY_CONTENT, &item);
  return *this;
}

ArkUINode& ArkUINode::setAlignItems(int32_t alignItems) {
  // For Stack/Column/Row containers, use cross axis alignment
  ArkUI_NumberValue value[] = {{.i32 = alignItems}};
  ArkUI_AttributeItem item = {.value = value, .size = 1};
  m_nodeApi->setAttribute(m_nodeHandle, NODE_COLUMN_ALIGN_ITEMS, &item);
  return *this;
}

ArkUINode& ArkUINode::setFlexDirection(int32_t flexDirection) {
  // For Row container: use direction property
  // For Column container: swap row/column directions
  // For Flex container: use NODE_FLEX_OPTION[0]
  ArkUI_NumberValue value[] = {{.i32 = flexDirection}};
  ArkUI_AttributeItem item = {.value = value, .size = 1};
  // Try to set direction - this works for Row/Column containers
  m_nodeApi->setAttribute(m_nodeHandle, NODE_DIRECTION, &item);
  DLOG(INFO) << "ArkUINode::setFlexDirection: " << flexDirection;
  return *this;
}

ArkUINode& ArkUINode::setFlexWrap(int32_t flexWrap) {
  // For Flex container: use NODE_FLEX_OPTION[1]
  // Note: CustomNode/StackNode may not support wrap
  ArkUI_NumberValue value[] = {{.i32 = flexWrap}};
  ArkUI_AttributeItem item = {.value = value, .size = 1};
  // NODE_FLEX_WRAP is not a valid attribute, flexWrap is part of NODE_FLEX_OPTION
  // For now, just log the value - full Flex support requires using ARKUI_NODE_FLEX
  DLOG(INFO) << "ArkUINode::setFlexWrap: " << flexWrap;
  return *this;
}

ArkUINode& ArkUINode::setWidthPercent(float percent) {
  DLOG(INFO) << "[ArkUINode] setWidthPercent=" << percent;
  ArkUI_NumberValue value[] = {{.f32 = percent}};
  ArkUI_AttributeItem item = {.value = value, .size = 1};
  m_nodeApi->setAttribute(m_nodeHandle, NODE_WIDTH_PERCENT, &item);
  return *this;
}

ArkUINode& ArkUINode::setHeightPercent(float percent) {
  DLOG(INFO) << "[ArkUINode] setHeightPercent=" << percent;
  ArkUI_NumberValue value[] = {{.f32 = percent}};
  ArkUI_AttributeItem item = {.value = value, .size = 1};
  m_nodeApi->setAttribute(m_nodeHandle, NODE_HEIGHT_PERCENT, &item);
  return *this;
}

ArkUINode& ArkUINode::setMinWidth(float minWidth) {
  // NOTE: NODE_MIN_WIDTH is not available in current OpenHarmony SDK
  // TODO: Implement when SDK supports it
  LOG(WARNING) << "ArkUINode::setMinWidth is not supported in current SDK version";
  return *this;
}

ArkUINode& ArkUINode::setMaxWidth(float maxWidth) {
  // NOTE: NODE_MAX_WIDTH is not available in current OpenHarmony SDK
  // TODO: Implement when SDK supports it
  LOG(WARNING) << "ArkUINode::setMaxWidth is not supported in current SDK version";
  return *this;
}

ArkUINode& ArkUINode::setMinHeight(float minHeight) {
  // NOTE: NODE_MIN_HEIGHT is not available in current OpenHarmony SDK
  // TODO: Implement when SDK supports it
  LOG(WARNING) << "ArkUINode::setMinHeight is not supported in current SDK version";
  return *this;
}

ArkUINode& ArkUINode::setMaxHeight(float maxHeight) {
  // NOTE: NODE_MAX_HEIGHT is not available in current OpenHarmony SDK
  // TODO: Implement when SDK supports it
  LOG(WARNING) << "ArkUINode::setMaxHeight is not supported in current SDK version";
  return *this;
}

ArkUINode& ArkUINode::setAlignContent(int32_t alignContent) {
  ArkUI_NumberValue value[] = {{.i32 = alignContent}};
  ArkUI_AttributeItem item = {.value = value, .size = 1};
  // For Flex containers, alignContent controls multi-line alignment
  m_nodeApi->setAttribute(m_nodeHandle, NODE_FLEX_OPTION, &item);
  return *this;
}

ArkUINode& ArkUINode::setRenderGroup(bool renderOffscreen) {
  ArkUI_NumberValue value[] = {{.i32 = (int32_t)renderOffscreen}};
  ArkUI_AttributeItem item = {value, sizeof(value) / sizeof(ArkUI_NumberValue)};
  m_nodeApi->setAttribute(m_nodeHandle, NODE_RENDER_GROUP, &item);
  return *this;
}

ArkUI_IntOffset ArkUINode::getLayoutPosition() {
  return NativeNodeApi::getInstance()->getLayoutPosition(m_nodeHandle);
}

void ArkUINode::registerNodeEvent(ArkUI_NodeEventType eventType) {
  maybeThrow(NativeNodeApi::getInstance()->registerNodeEvent(
      m_nodeHandle, eventType, eventType, this));
}

void ArkUINode::unregisterNodeEvent(ArkUI_NodeEventType eventType) {
  NativeNodeApi::getInstance()->unregisterNodeEvent(m_nodeHandle, eventType);
}

const ArkUI_AttributeItem& ArkUINode::getAttribute(
    ArkUI_NodeAttributeType attribute) const {
  auto item =
      NativeNodeApi::getInstance()->getAttribute(m_nodeHandle, attribute);
  if (!item) {
    auto message = std::string("ArkUINode getAttribute failed: ") +
        std::to_string((attribute));
    LOG(ERROR) << message;
    throw std::runtime_error(std::move(message));
  }
  return *item;
}

ArkUINode& ArkUINode::setDirection(ArkUI_Direction direction) {
  ArkUI_NumberValue value = {.u32 = direction};
  ArkUI_AttributeItem item = {.value = &value, .size = 1};
  m_nodeApi->setAttribute(m_nodeHandle, NODE_DIRECTION, &item);
  return *this;
}

void ArkUINode::setAttribute(
    ArkUI_NodeAttributeType attribute,
    ArkUI_AttributeItem const& item) {
  m_nodeApi->setAttribute(m_nodeHandle, attribute, &item);
}

void ArkUINode::setAttribute(
    ArkUI_NodeAttributeType attribute,
    std::initializer_list<ArkUI_NumberValue> values) {
  int32_t size = values.size();
  ArkUI_AttributeItem item{.value = std::data(values), .size = size};
  setAttribute(attribute, item);
}

} // namespace rnoh

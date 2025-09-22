/**
 * Copyright (c) 2025 Huawei Technologies Co., Ltd.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

'use strict';

/**
 * TouchableOpacity compatibility wrapper for RN 0.61 API.
 * - Exposes legacy instance method `setOpacityTo(toValue, duration)` as an alias to `_setOpacityTo`.
 * - Mirrors modern implementation behavior while keeping public contract compatible with RN 0.61.
 */

const React = require('react');
const Animated = require('@react-native-oh/react-native-harmony/Libraries/Animated/Animated').default;
const Easing = require('@react-native-oh/react-native-harmony/Libraries/Animated/Easing').default;
const Pressability = require('@react-native-oh/react-native-harmony/Libraries/Pressability/Pressability').default;
const PressabilityDebugView = require('@react-native-oh/react-native-harmony/Libraries/Pressability/PressabilityDebug').PressabilityDebugView;
const flattenStyle = require('@react-native-oh/react-native-harmony/Libraries/StyleSheet/flattenStyle').default;
const Platform = require('@react-native-oh/react-native-harmony/Libraries/Utilities/Platform');

class TouchableOpacityCompat extends React.Component {
  constructor(props) {
    super(props);
    this.state = {
      anim: new Animated.Value(this._getChildStyleOpacityWithDefault()),
      pressability: new Pressability(this._createPressabilityConfig()),
    };
  }

  _createPressabilityConfig() {
    return {
      cancelable: !this.props.rejectResponderTermination,
      disabled:
        this.props.disabled ??
        this.props['aria-disabled'] ??
        (this.props.accessibilityState && this.props.accessibilityState.disabled),
      hitSlop: this.props.hitSlop,
      delayLongPress: this.props.delayLongPress,
      delayPressIn: this.props.delayPressIn,
      delayPressOut: this.props.delayPressOut,
      minPressDuration: 0,
      pressRectOffset: this.props.pressRetentionOffset,
      onBlur: event => {
        if (Platform.isTV) {
          this._opacityInactive(250);
        }
        if (this.props.onBlur != null) {
          this.props.onBlur(event);
        }
      },
      onFocus: event => {
        if (Platform.isTV) {
          this._opacityActive(150);
        }
        if (this.props.onFocus != null) {
          this.props.onFocus(event);
        }
      },
      onLongPress: this.props.onLongPress,
      onPress: this.props.onPress,
      onPressIn: event => {
        const registrationName = event && event.dispatchConfig && event.dispatchConfig.registrationName;
        this._opacityActive(registrationName === 'onResponderGrant' ? 0 : 150);
        if (this.props.onPressIn != null) {
          this.props.onPressIn(event);
        }
      },
      onPressOut: event => {
        this._opacityInactive(250);
        if (this.props.onPressOut != null) {
          this.props.onPressOut(event);
        }
      },
    };
  }

  /**
   * Animate the touchable to a new opacity.
   * This is the internal implementation used by RN 0.77+.
   */
  _setOpacityTo(toValue, duration) {
    Animated.timing(this.state.anim, {
      toValue,
      duration,
      easing: Easing.inOut(Easing.quad),
      useNativeDriver: true,
    }).start();
  }

  /**
   * Legacy public API exposed by RN 0.61.
   * Kept for backward compatibility.
   */
  setOpacityTo(toValue, duration) {
    this._setOpacityTo(toValue, duration);
  }

  _opacityActive(duration) {
    const activeOpacity = this.props.activeOpacity == null ? 0.2 : this.props.activeOpacity;
    this._setOpacityTo(activeOpacity, duration);
  }

  _opacityInactive(duration) {
    this._setOpacityTo(this._getChildStyleOpacityWithDefault(), duration);
  }

  _getChildStyleOpacityWithDefault() {
    const opacity = flattenStyle(this.props.style) && flattenStyle(this.props.style).opacity;
    return typeof opacity === 'number' ? opacity : 1;
  }

  componentDidMount() {
    this.state.pressability.configure(this._createPressabilityConfig());
  }

  componentDidUpdate(prevProps) {
    this.state.pressability.configure(this._createPressabilityConfig());
    const prevOpacity = flattenStyle(prevProps.style) && flattenStyle(prevProps.style).opacity;
    const currOpacity = flattenStyle(this.props.style) && flattenStyle(this.props.style).opacity;
    if (this.props.disabled !== prevProps.disabled || prevOpacity !== currOpacity) {
      this._opacityInactive(250);
    }
  }

  componentWillUnmount() {
    this.state.pressability.reset();
    if (this.state.anim && this.state.anim.resetAnimation) {
      this.state.anim.resetAnimation();
    }
  }

  render() {
    // BACKWARD-COMPATIBILITY: do not forward onFocus/onBlur handlers from Pressability
    const eventHandlers = this.state.pressability.getEventHandlers();
    const {onBlur, onFocus, ...eventHandlersWithoutBlurAndFocus} = eventHandlers;

    let accessibilityState = {
      busy: this.props['aria-busy'] ?? (this.props.accessibilityState && this.props.accessibilityState.busy),
      checked: this.props['aria-checked'] ?? (this.props.accessibilityState && this.props.accessibilityState.checked),
      disabled: this.props['aria-disabled'] ?? (this.props.accessibilityState && this.props.accessibilityState.disabled),
      expanded: this.props['aria-expanded'] ?? (this.props.accessibilityState && this.props.accessibilityState.expanded),
      selected: this.props['aria-selected'] ?? (this.props.accessibilityState && this.props.accessibilityState.selected),
    };

    if (this.props.disabled != null) {
      accessibilityState = {...accessibilityState, disabled: this.props.disabled};
    }

    const accessibilityValue = {
      max: this.props['aria-valuemax'] ?? (this.props.accessibilityValue && this.props.accessibilityValue.max),
      min: this.props['aria-valuemin'] ?? (this.props.accessibilityValue && this.props.accessibilityValue.min),
      now: this.props['aria-valuenow'] ?? (this.props.accessibilityValue && this.props.accessibilityValue.now),
      text: this.props['aria-valuetext'] ?? (this.props.accessibilityValue && this.props.accessibilityValue.text),
    };

    const accessibilityLiveRegion = this.props['aria-live'] === 'off'
      ? 'none'
      : (this.props['aria-live'] ?? this.props.accessibilityLiveRegion);

    const accessibilityLabel = this.props['aria-label'] ?? this.props.accessibilityLabel;

    return (
      React.createElement(Animated.View, {
        accessible: this.props.accessible !== false,
        accessibilityLabel,
        accessibilityHint: this.props.accessibilityHint,
        accessibilityLanguage: this.props.accessibilityLanguage,
        accessibilityRole: this.props.accessibilityRole,
        accessibilityState,
        accessibilityActions: this.props.accessibilityActions,
        onAccessibilityAction: this.props.onAccessibilityAction,
        accessibilityValue,
        importantForAccessibility:
          this.props['aria-hidden'] === true ? 'no-hide-descendants' : this.props.importantForAccessibility,
        accessibilityViewIsModal: this.props['aria-modal'] ?? this.props.accessibilityViewIsModal,
        accessibilityLiveRegion,
        accessibilityElementsHidden: this.props['aria-hidden'] ?? this.props.accessibilityElementsHidden,
        style: [this.props.style, {opacity: this.state.anim}],
        nativeID: this.props.id ?? this.props.nativeID,
        testID: this.props.testID,
        onLayout: this.props.onLayout,
        nextFocusDown: this.props.nextFocusDown,
        nextFocusForward: this.props.nextFocusForward,
        nextFocusLeft: this.props.nextFocusLeft,
        nextFocusRight: this.props.nextFocusRight,
        nextFocusUp: this.props.nextFocusUp,
        hasTVPreferredFocus: this.props.hasTVPreferredFocus,
        hitSlop: this.props.hitSlop,
        focusable: (this.props.focusable !== false && this.props.onPress !== undefined && !this.props.disabled),
        ref: this.props.hostRef,
        ...eventHandlersWithoutBlurAndFocus,
      },
        this.props.children,
        __DEV__ ? React.createElement(PressabilityDebugView, {color: 'cyan', hitSlop: this.props.hitSlop}) : null,
      )
    );
  }
}

const Touchable = React.forwardRef((props, ref) => (
  React.createElement(TouchableOpacityCompat, {...props, hostRef: ref})
));

Touchable.displayName = 'TouchableOpacity';

module.exports = Touchable;
module.exports.default = module.exports;



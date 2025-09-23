/**
 * Copyright (c) 2025 Huawei Technologies Co., Ltd.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

/**
 * Modifications for Interop-61
 * Purpose: restore the legacy public instance method
 *   `setOpacityTo(toValue, duration)` known from RN 0.61.
 *
 * Rationale:
 * - Harmony 0.77 exports a forwardRef to an Animated.View; the class instance
 *   (with `_setOpacityTo`) is not exposed via ref.
 * - Interop-61 needs the RN 0.61 public API surface. We keep upstream
 *   behavior intact and only:
 *   (1) add a public `setOpacityTo` that delegates to `_setOpacityTo`;
 *   (2) change the forwardRef export so the returned ref exposes:
 *       - `setOpacityTo(toValue, duration)`
 *       - selected native view proxies: `setNativeProps`, `measure`, `measureInWindow`.
 *
 * NOTE: This is a minimal diff. Pressability/a11y/TV logic remains upstream-identical.
 */

'use strict';

const React = require('react');
const Animated = require('@react-native-oh/react-native-harmony/Libraries/Animated/Animated').default;
const Easing = require('@react-native-oh/react-native-harmony/Libraries/Animated/Easing').default;
const Pressability = require('@react-native-oh/react-native-harmony/Libraries/Pressability/Pressability').default;
const PressabilityDebugView = require('@react-native-oh/react-native-harmony/Libraries/Pressability/PressabilityDebug').PressabilityDebugView;
const flattenStyle = require('@react-native-oh/react-native-harmony/Libraries/StyleSheet/flattenStyle').default;
const Platform = require('@react-native-oh/react-native-harmony/Libraries/Utilities/Platform');

/**
 * A wrapper for making views respond properly to touches.
 * On press down, the opacity of the wrapped view is decreased, dimming it.
 */
class TouchableOpacity extends React.Component {
  state = {
    anim: new Animated.Value(this._getChildStyleOpacityWithDefault()),
    pressability: new Pressability(this._createPressabilityConfig()),
  };

  _createPressabilityConfig() {
    return {
      cancelable: !this.props.rejectResponderTermination,
      disabled:
        this.props.disabled ??
        this.props['aria-disabled'] ??
        this.props.accessibilityState?.disabled,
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
        this._opacityActive(
          event.dispatchConfig.registrationName === 'onResponderGrant'
            ? 0
            : 150,
        );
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
   * (private upstream helper)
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
   * Interop-61: public legacy API expected by RN 0.61-era code.
   * Delegates to the upstream `_setOpacityTo`.
   */
  setOpacityTo(toValue, duration) {
    this._setOpacityTo(toValue, duration);
  }

  _opacityActive(duration) {
    this._setOpacityTo(this.props.activeOpacity ?? 0.2, duration);
  }

  _opacityInactive(duration) {
    this._setOpacityTo(this._getChildStyleOpacityWithDefault(), duration);
  }

  _getChildStyleOpacityWithDefault() {
    // $FlowFixMe[underconstrained-implicit-instantiation]
    // $FlowFixMe[prop-missing]
    const opacity = flattenStyle(this.props.style)?.opacity;
    return typeof opacity === 'number' ? opacity : 1;
  }

  render() {
    // BACKWARD-COMPATIBILITY: Focus and blur events were never supported before
    // adopting `Pressability`, so preserve that behavior.
    const {onBlur, onFocus, ...eventHandlersWithoutBlurAndFocus} =
      this.state.pressability.getEventHandlers();

    let _accessibilityState = {
      busy: this.props['aria-busy'] ?? this.props.accessibilityState?.busy,
      checked:
        this.props['aria-checked'] ?? this.props.accessibilityState?.checked,
      disabled:
        this.props['aria-disabled'] ?? this.props.accessibilityState?.disabled,
      expanded:
        this.props['aria-expanded'] ?? this.props.accessibilityState?.expanded,
      selected:
        this.props['aria-selected'] ?? this.props.accessibilityState?.selected,
    };

    _accessibilityState =
      this.props.disabled != null
        ? {
            ..._accessibilityState,
            disabled: this.props.disabled,
          }
        : _accessibilityState;

    const accessibilityValue = {
      max: this.props['aria-valuemax'] ?? this.props.accessibilityValue?.max,
      min: this.props['aria-valuemin'] ?? this.props.accessibilityValue?.min,
      now: this.props['aria-valuenow'] ?? this.props.accessibilityValue?.now,
      text: this.props['aria-valuetext'] ?? this.props.accessibilityValue?.text,
    };

    const accessibilityLiveRegion =
      this.props['aria-live'] === 'off'
        ? 'none'
        : this.props['aria-live'] ?? this.props.accessibilityLiveRegion;

    const accessibilityLabel =
      this.props['aria-label'] ?? this.props.accessibilityLabel;
    return (
      React.createElement(
        Animated.View,
        {
          accessible: this.props.accessible !== false,
          accessibilityLabel: accessibilityLabel,
          accessibilityHint: this.props.accessibilityHint,
          accessibilityLanguage: this.props.accessibilityLanguage,
          accessibilityRole: this.props.accessibilityRole,
          accessibilityState: _accessibilityState,
          accessibilityActions: this.props.accessibilityActions,
          onAccessibilityAction: this.props.onAccessibilityAction,
          accessibilityValue: accessibilityValue,
          importantForAccessibility:
            this.props['aria-hidden'] === true
              ? 'no-hide-descendants'
              : this.props.importantForAccessibility,
          accessibilityViewIsModal:
            this.props['aria-modal'] ?? this.props.accessibilityViewIsModal,
          accessibilityLiveRegion: accessibilityLiveRegion,
          accessibilityElementsHidden:
            this.props['aria-hidden'] ?? this.props.accessibilityElementsHidden,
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
          focusable:
            this.props.focusable !== false &&
            this.props.onPress !== undefined &&
            !this.props.disabled,
          // $FlowFixMe[prop-missing]
          ref: this.props.hostRef,
          ...eventHandlersWithoutBlurAndFocus,
        },
        this.props.children,
        __DEV__
          ? React.createElement(PressabilityDebugView, {color: 'cyan', hitSlop: this.props.hitSlop})
          : null,
      )
    );
  }

  componentDidUpdate(prevProps, prevState) {
    this.state.pressability.configure(this._createPressabilityConfig());
    if (
      this.props.disabled !== prevProps.disabled ||
      // $FlowFixMe[underconstrained-implicit-instantiation]
      // $FlowFixMe[prop-missing]
      flattenStyle(prevProps.style)?.opacity !==
        // $FlowFixMe[underconstrained-implicit-instantiation]
        // $FlowFixMe[prop-missing]
        flattenStyle(this.props.style)?.opacity
    ) {
      this._opacityInactive(250);
    }
  }

  componentDidMount() {
    this.state.pressability.configure(this._createPressabilityConfig());
  }

  componentWillUnmount() {
    this.state.pressability.reset();
    this.state.anim.resetAnimation();
  }
}

// --- Interop-61 wrapper export ---
// Upstream exported a forwardRef pointing to the inner Animated.View.
// We still render the same tree, but expose a ref object that provides:
// - legacy `setOpacityTo` (delegating to the class instance)
// - native view proxies (for compatibility with code expecting a host ref)

const Touchable = React.forwardRef((props, forwardedRef) => {
  const hostRef = React.useRef(null);
  const classRef = React.useRef(null);

  // Keep upstream behavior: pass the native ref down as `hostRef`
  // (used by Animated.View). Additionally, hold `classRef` to call setOpacityTo.
  React.useImperativeHandle(forwardedRef, () => {
    const host = hostRef.current;
    const klass = classRef.current;
    return {
      // RN 0.61 legacy API:
      setOpacityTo: (toValue, duration) => {
        if (klass != null) {
          // call the minimal public shim (delegates to _setOpacityTo)
          klass.setOpacityTo(toValue, duration);
        }
      },
      // Selected native view proxies (keep common expectations):
      setNativeProps: host && typeof host.setNativeProps === 'function'
        ? host.setNativeProps.bind(host)
        : undefined,
      measure: host && typeof host.measure === 'function'
        ? host.measure.bind(host)
        : undefined,
      measureInWindow: host && typeof host.measureInWindow === 'function'
        ? host.measureInWindow.bind(host)
        : undefined,
      // For debugging/escape-hatch:
      __nativeRef: host,
      __instanceRef: klass,
    };
  });

  return React.createElement(TouchableOpacity, Object.assign({}, props, {hostRef: hostRef, ref: classRef}));
});

Touchable.displayName = 'TouchableOpacity';

module.exports = Touchable;
module.exports.default = module.exports;

/**
 * Copyright (c) 2025 Huawei Technologies Co., Ltd.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

'use strict';

const React = require('react');
const { Animated } = require('@react-native-oh/react-native-harmony/Libraries/Animated/Animated');
const TouchableModern = require('@react-native-oh/react-native-harmony/Libraries/Components/Touchable/TouchableOpacity');

/**
 * Interop-61 shim for TouchableOpacity.
 *
 * Goal:
 *   Restore the legacy public instance method
 *   `setOpacityTo(toValue, duration)` that existed in RN 0.61.
 *
 * Background:
 *   In RN 0.61, both press feedback and programmatic calls shared
 *   a single Animated.Value. In Harmony 0.77 the exported component
 *   is a forwardRef to an Animated.View; there is no access to the
 *   class instance or its internal `_setOpacityTo`.
 *
 * Implementation:
 *   - Wrap the modern TouchableOpacity in an outer Animated.View with
 *     our own Animated.Value, controlled by legacy `setOpacityTo`.
 *   - Intercept `onPressIn` / `onPressOut` so that during press the
 *     outer layer is forced to opacity=1 (neutral). This avoids the
 *     compounded opacity problem (outer × inner) and preserves RN 0.61
 *     semantics: programmatic value in idle, absolute activeOpacity
 *     while pressed, programmatic value restored on release.
 *   - Expose `setOpacityTo` and common native ref methods via
 *     useImperativeHandle.
 *
 * Idempotent: wrapper is applied once per module.
 */
const TouchableWithLegacy = React.forwardRef(function TouchableOpacityInterop61(props, forwardedRef) {
  const {
    onPressIn: userOnPressIn,
    onPressOut: userOnPressOut,
    activeOpacity, // keep Harmony values; we only mask the outer during press
    ...rest
  } = props;

  // Programmatic opacity set by legacy setOpacityTo (idle).
  const programOpacity = React.useRef(1);
  const outerAnim = React.useRef(new Animated.Value(1)).current;
  const pressed = React.useRef(false);

  const innerRef = React.useRef(null);

  // Public API 0.61
  const setOpacityTo = React.useCallback((toValue, duration) => {
    programOpacity.current = typeof toValue === 'number' ? toValue : 1;
    // If pressed, outer = 1 (mask the outer); remember programOpacity and restore after release.
    const target = pressed.current ? 1 : programOpacity.current;
    Animated.timing(outerAnim, {
      toValue: target,
      duration: duration == null ? 150 : duration,
      useNativeDriver: true,
    }).start();
  }, [outerAnim]);

  // External ref: expose setOpacityTo and proxies for common native ref methods
  React.useImperativeHandle(forwardedRef, () => {
    const target = innerRef.current;
    return {
      setOpacityTo,
      setNativeProps: target && target.setNativeProps ? target.setNativeProps.bind(target) : undefined,
      measure:        target && target.measure        ? target.measure.bind(target)        : undefined,
      measureInWindow:target && target.measureInWindow? target.measureInWindow.bind(target): undefined,
      __nativeRef: target,
    };
  });

  const handlePressIn = React.useCallback((e) => {
    pressed.current = true;
    // During press we want the visible opacity to equal the inner activeOpacity (as in RN61).
    // Therefore we temporarily set the outer to 1 (neutral).
    Animated.timing(outerAnim, { toValue: 1, duration: 0, useNativeDriver: true }).start();
    if (typeof userOnPressIn === 'function') userOnPressIn(e);
  }, [outerAnim, userOnPressIn]);

  const handlePressOut = React.useCallback((e) => {
    pressed.current = false;
    // After release we restore the programmatic value set by legacy setOpacityTo.
    Animated.timing(outerAnim, { toValue: programOpacity.current, duration: 0, useNativeDriver: true }).start();
    if (typeof userOnPressOut === 'function') userOnPressOut(e);
  }, [outerAnim, userOnPressOut]);

  // Outer layer (ours) – neutral during press, programmatic when idle.
  return React.createElement(
    Animated.View,
    { style: [{ opacity: outerAnim }] },
    React.createElement(TouchableModern, {
      ...rest,
      // preserve all Harmony behaviors; only intercept press in/out
      onPressIn: handlePressIn,
      onPressOut: handlePressOut,
      ref: innerRef,
      activeOpacity, // unchanged — inner press still works as in Harmony
    })
  );
});

TouchableWithLegacy.displayName =
  (TouchableModern.displayName || TouchableModern.name || 'TouchableOpacity') + 'Interop61Shim';

module.exports = TouchableWithLegacy;
module.exports.default = module.exports;

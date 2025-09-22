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
* Interop-61 shim: restores public `setOpacityTo(toValue, duration)`.
* Since the RN77 export is a function (forwardRef) with a ref to Animated.View,
* we do not have access to a class instance with `_setOpacityTo`. Therefore we add
* an outer Animated.View with its own Animated.Value and animate it here.
*
* Idempotent: single wrapper at the module level.
*/
const TouchableWithLegacy = React.forwardRef(function TouchableOpacityLegacy(props, forwardedRef) {
  const nativeRef = React.useRef(null);          // ref to the inner Animated.View (as in RN77)
  const shimAnim = React.useRef(new Animated.Value(1)).current;

  // Public method compatible with RN 0.61
  const setOpacityTo = React.useCallback((toValue, duration) => {
    try {
      Animated.timing(shimAnim, {
        toValue,
        duration: duration == null ? 150 : duration,
        // This shim is ours, so we can safely use the native driver
        useNativeDriver: true,
      }).start();
    } catch (e) {
      if (__DEV__) {
        // eslint-disable-next-line no-console
        console.warn('[RNOH interop-61] setOpacityTo failed in shim', e);
      }
    }
  }, [shimAnim]);

  // Expose a ref that:
  // - preserves legacy compatibility (has setOpacityTo)
  // - proxies common methods of the native ref (when used)
  React.useImperativeHandle(forwardedRef, () => {
    const target = nativeRef.current;
    return {
      setOpacityTo,
      // soft proxy: if the native handle exists, provide pass-through
      setNativeProps: target && target.setNativeProps ? target.setNativeProps.bind(target) : undefined,
      measure:        target && target.measure        ? target.measure.bind(target)        : undefined,
      measureInWindow:target && target.measureInWindow? target.measureInWindow.bind(target): undefined,
      // access to the original ref when really needed
      __nativeRef: target,
    };
  });

  // Note: RN77 sets opacity inside its own Animated.View.
  // The outer layer with opacity "multiplies" the effect — which works for us.
  return React.createElement(
    Animated.View,
    { style: [{ opacity: shimAnim }] },
    React.createElement(TouchableModern, Object.assign({}, props, { ref: nativeRef }))
  );
});

TouchableWithLegacy.displayName =
  (TouchableModern.displayName || TouchableModern.name || 'TouchableOpacity') + 'Interop61Shim';

module.exports = TouchableWithLegacy;
module.exports.default = module.exports;

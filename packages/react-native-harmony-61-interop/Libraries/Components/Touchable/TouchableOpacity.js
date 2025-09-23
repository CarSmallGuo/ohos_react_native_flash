/**
 * Copyright (c) 2025 Huawei Technologies Co., Ltd.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

'use strict';

/**
 * Interop-61: Restore RN 0.61 public `setOpacityTo(toValue, duration)` on Harmony 0.77+.
 *
 * Context
 * - Harmony exports TouchableOpacity as a forwardRef component; the class instance
 *   (with `_setOpacityTo`) is not exposed via ref. We extended Harmony with a
 *   non-breaking named export `.TouchableOpacity` to access the class.
 *
 * Strategy
 * - Prefer the class export: render it and expose legacy `setOpacityTo` that delegates
 *   to the class’ `_setOpacityTo`. This preserves modern behavior (Pressability, a11y, TV)
 *   and keeps the opacity semantics intact (press feedback managed by Harmony).
 * - Ref passthrough: expose a minimal API (setOpacityTo + common native methods) and,
 *   when available, wrap with a Proxy to transparently forward unknown properties/methods
 *   to the native host ref (e.g., focus, blur, measureLayout, etc.).
 * - Fallback path: if the class export is not available, render the default forwardRef
 *   and surface `setOpacityTo` as a no-op (dev warning only). Native proxies still work.
 *
 * Notes
 * - We do not reimplement TouchableOpacity; this shim is intentionally minimal and idempotent.
 */

const React = require('react');

const HarmonyTouchableModule = require('@react-native-oh/react-native-harmony/Libraries/Components/Touchable/TouchableOpacity');
const TouchableOpacityClass = HarmonyTouchableModule.TouchableOpacity; // the class (if patched)
const TouchableDefault = HarmonyTouchableModule; // the default export (forwardRef)

const Touchable = React.forwardRef((props, forwardedRef) => {
  const hostRef = React.useRef(null);
  const classRef = React.useRef(null);

  // Keep upstream behavior: pass the native ref down as `hostRef`
  // (used by Animated.View). Additionally, hold `classRef` to call setOpacityTo.
  React.useImperativeHandle(forwardedRef, () => {
    const host = hostRef.current;
    const klass = classRef.current;
    const api = {
      // RN 0.61 legacy API:
      setOpacityTo: (toValue, duration) => {
        if (klass && typeof klass._setOpacityTo === 'function') {
          klass._setOpacityTo(toValue, duration);
        } else if (__DEV__) {
          // eslint-disable-next-line no-console
          console.warn(
            '[interop-61] TouchableOpacity: setOpacityTo is a no-op (class export unavailable)',
          );
        }
      },
      // Common proxies to host ref:
      setNativeProps: host?.setNativeProps?.bind(host),
      measure: host?.measure?.bind(host),
      measureInWindow: host?.measureInWindow?.bind(host),
      // Debug/escape hatch:
      __nativeRef: host,
      __instanceRef: klass,
    };

    // Minimal proxy: forward unknown properties/methods to host ref
    // (the Animated.View ref that TouchableOpacity renders).
    if (typeof Proxy === 'function') {
      return new Proxy(api, {
        get(target, prop, receiver) {
          if (prop in target) {
            return Reflect.get(target, prop, receiver);
          }
          const currentHost = hostRef.current;
          if (!currentHost) return undefined;
          const value = currentHost[prop];
          return typeof value === 'function' ? value.bind(currentHost) : value;
        },
      });
    }

    return api;
  });

  if (TouchableOpacityClass) {
    return React.createElement(TouchableOpacityClass, {...props, hostRef, ref: classRef});
  }
  // Fallback: render default forwardRef (no class instance available)
  return React.createElement(TouchableDefault, {...props, ref: hostRef});
});

Touchable.displayName = 'TouchableOpacity';

module.exports = Touchable;
module.exports.default = module.exports;

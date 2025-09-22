/**
 * Copyright (c) 2025 Huawei Technologies Co., Ltd.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

'use strict';

/**
 * TouchableOpacity compatibility shim for RN 0.61 API.
 *
 * Goal: keep the modern Harmony implementation intact and only restore the
 * legacy instance method `setOpacityTo(toValue, duration)` that existed in RN 0.61.
 *
 * Implementation notes:
 * - Import the Harmony component and (idempotently) add `setOpacityTo` on its
 *   prototype if it does not exist but the private `_setOpacityTo` does.
 * - Do not reimplement behavior, rendering, or event handling here.
 */

const React = require('react');
const TouchableOpacityModern = require('@react-native-oh/react-native-harmony/Libraries/Components/Touchable/TouchableOpacity');

// One-time wrapper construction at module scope (prevents multiple shimming)
let Exported = TouchableOpacityModern;

try {
  // 1) Fast path: if the component prototype has _setOpacityTo and lacks setOpacityTo → create alias on the prototype
  const proto = TouchableOpacityModern && TouchableOpacityModern.prototype;
  if (proto && typeof proto._setOpacityTo === 'function' && typeof proto.setOpacityTo !== 'function') {
    proto.setOpacityTo = function setOpacityTo(value, duration) {
      return this._setOpacityTo(value, duration);
    };
    Exported = TouchableOpacityModern;
  } else {
    // 2) Ref-based path: forwardRef that attaches setOpacityTo to the instance
    let warnedOnceNoImpl = false;

    const Wrapped = React.forwardRef(function TouchableOpacityLegacySetOpacityToShim(props, forwardedRef) {
      const innerRef = React.useRef(null);

      React.useImperativeHandle(forwardedRef, () => innerRef.current);

      React.useLayoutEffect(() => {
        const inst = innerRef.current;
        if (!inst) return;

        // Idempotency: if it already exists, do nothing
        if (typeof inst.setOpacityTo === 'function') return;

        if (typeof inst._setOpacityTo === 'function') {
          try {
            inst.setOpacityTo = inst._setOpacityTo.bind(inst);
          } catch (_) {
            inst.setOpacityTo = (v, d) => inst._setOpacityTo(v, d);
          }
          return;
        }

        if (__DEV__ && !warnedOnceNoImpl) {
          warnedOnceNoImpl = true;
          // eslint-disable-next-line no-console
          console.warn(
            '[RNOH interop-61] TouchableOpacity: neither `setOpacityTo` nor `_setOpacityTo` available; ' +
            'legacy imperative calls will be no-ops.'
          );
        }
      });

      return React.createElement(TouchableOpacityModern, Object.assign({}, props, { ref: innerRef }));
    });

    Wrapped.displayName =
      (TouchableOpacityModern.displayName || TouchableOpacityModern.name || 'TouchableOpacity') +
      'LegacySetOpacityToShim';

    Exported = Wrapped;
  }
} catch (_) {
  // Defensive: in case of any exceptions, export the modern component without modification
  Exported = TouchableOpacityModern;
}

module.exports = Exported;
module.exports.default = module.exports;

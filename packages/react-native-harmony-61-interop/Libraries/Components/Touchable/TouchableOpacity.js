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

const TouchableOpacity = require('@react-native-oh/react-native-harmony/Libraries/Components/Touchable/TouchableOpacity');

if (
  TouchableOpacity &&
  TouchableOpacity.prototype &&
  typeof TouchableOpacity.prototype.setOpacityTo !== 'function' &&
  typeof TouchableOpacity.prototype._setOpacityTo === 'function'
) {
  /**
   * Legacy public API exposed by RN 0.61.
   * Delegates to the modern internal implementation.
   * This shim is idempotent and safe to apply multiple times.
   * @param {number} toValue
   * @param {number} duration
   */
  // eslint-disable-next-line no-underscore-dangle
  TouchableOpacity.prototype.setOpacityTo = function setOpacityTo(toValue, duration) {
    // eslint-disable-next-line no-underscore-dangle
    this._setOpacityTo(toValue, duration);
  };
}

module.exports = TouchableOpacity;
module.exports.default = module.exports;

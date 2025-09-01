/**
 * Copyright (c) 2025 Huawei Technologies Co., Ltd.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */
'use strict';

/**
 * getNoopPropType(name)
 *
 * Minimal shim for primitive PropTypes in RN 0.61 (e.g. ColorPropType,
 * EdgeInsetsPropType, PointPropType).
 *
 * - We do not perform dev-time or runtime validation in interop.
 * - Returns a no-op validator function with an `.isRequired` alias,
 *   mimicking the shape of legacy prop-types.
 * - Each distinct `name` gets its own singleton instance, so that
 *   `ColorPropType !== EdgeInsetsPropType` (same behavior as RN 0.61).
 * - Within the same `name`, all imports (top-level getter and deep-import)
 *   share the exact same reference. This preserves referential equality
 *   checks such as:
 *
 *     require('react-native').ColorPropType
 *       === require('react-native/Libraries/DeprecatedPropTypes/DeprecatedColorPropType')
 *
 * - Validators never perform any runtime validation: always return null.
 */

function createNoopValidator() {
  const fn = () => null;
  fn.isRequired = fn;
  return fn;
}

// Map of per-name singletons
const singleton = Object.create(null);

function getNoopPropType(name) {
  if (!singleton[name]) {
    singleton[name] = createNoopValidator();
  }
  return singleton[name];
}

module.exports = getNoopPropType;
module.exports.default = module.exports;

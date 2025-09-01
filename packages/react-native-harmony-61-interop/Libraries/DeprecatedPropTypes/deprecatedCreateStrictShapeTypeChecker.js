/**
 * Copyright (c) 2025 Huawei Technologies Co., Ltd.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */
'use strict';

/**
 * RN 0.61 deep-import alias: deprecatedCreateStrictShapeTypeChecker
 * Minimal: export a factory that returns a no-op validator.
 */

const getNoopPropType = require('../../compat/getNoopPropType');

function deprecatedCreateStrictShapeTypeChecker() {
  // Return a stable singleton no-op validator for strict-shape usage
  return getNoopPropType('StrictShapePropType');
}

module.exports = deprecatedCreateStrictShapeTypeChecker;
module.exports.default = module.exports;

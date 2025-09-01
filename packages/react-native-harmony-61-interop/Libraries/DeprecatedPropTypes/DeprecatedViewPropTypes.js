/**
 * Copyright (c) 2025 Huawei Technologies Co., Ltd.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */
'use strict';

/**
 * RN 0.61 deep-import alias: DeprecatedViewPropTypes
 * Exposes only `style`, referencing the same singleton as TextPropTypes.style.
 *
 * In RN 0.61 this file exported an object with various prop-type validators.
 * Most libraries only ever accessed `.style`.
 *
 * Interop strategy:
 * - Export a singleton object (module.exports is cached by require).
 * - `.style` points to the same no-op validator as used by View/Text/Image
 *   via ensurePropTypes, so that referential checks remain valid:
 *
 *     DeprecatedViewPropTypes.style === View.propTypes.style  // true
 *     TouchableOpacity.propTypes.style === DeprecatedViewPropTypes.style  // true
 *
 * No other keys are provided until proven necessary by a legacy library.
 */

const getNoopPropType = require('../../compat/getNoopPropType');

module.exports = { style: getNoopPropType('style') };
module.exports.default = module.exports;

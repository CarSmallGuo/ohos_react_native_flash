/**
 * Copyright (c) 2024 Huawei Technologies Co., Ltd.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

const { validAttributes, ...other } =
  require('./RCTTextInputViewConfig.js');

export default {
  ...other,
  validAttributes: {
    ...validAttributes,
    underlineColorAndroid: {
      process: require('../../StyleSheet/processColor').default
    },
  }
};

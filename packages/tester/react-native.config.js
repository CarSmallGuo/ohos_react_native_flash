/**
 * Copyright (c) 2024 Huawei Technologies Co., Ltd.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE-MIT file in the root directory of this source tree.
 */

module.exports = {
  reactNativePath: process.env.RNOH_TESTER_ONLY__TARGET_PLATFORM === 'harmony' ? '../react-native-core/packages/react-native' : undefined,
  project: {
    ios: {},
    android: {},
  },
  assets: ['./assets/fonts/'],
};

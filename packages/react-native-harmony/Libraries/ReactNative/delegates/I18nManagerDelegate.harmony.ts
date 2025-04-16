/**
 * Copyright (c) 2024 Huawei Technologies Co., Ltd.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

import type {I18nManagerConstants} from '@react-native-oh/react-native-core/Libraries/ReactNative/NativeI18nManager';
import type {I18nManagerContext} from '@react-native-oh/react-native-core/Libraries/ReactNative/delegates//BaseI18nManagerDelegate';

import {BaseI18nManagerDelegate} from '@react-native-oh/react-native-core/Libraries/ReactNative/delegates/BaseI18nManagerDelegate';

export default class I18nManagerDelegate extends BaseI18nManagerDelegate {
  constructor(protected ctx: I18nManagerContext) {
    super(ctx);
    this.getConstants = ctx.constantsCallback;
  }

  getConstants: () => I18nManagerConstants;

  get isRTL(): boolean {
    return this.getConstants().isRTL;
  }

  get doLeftAndRightSwapInRTL(): boolean {
    return this.getConstants().doLeftAndRightSwapInRTL;
  }
}

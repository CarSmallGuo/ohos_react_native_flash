/**
 * Copyright (c) 2025 Huawei Technologies Co., Ltd.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

import type {I18nManagerConstants} from '../NativeI18nManager';
import type {I18nManagerContext} from './BaseI18nManagerDelegate';
import {BaseI18nManagerDelegate} from './BaseI18nManagerDelegate';
import RCTDeviceEventEmitter from '../../EventEmitter/RCTDeviceEventEmitter';
import type {EventSubscription} from '../../vendor/emitter/EventEmitter';

export default class I18nManagerDelegate extends BaseI18nManagerDelegate {
  _cachedConstants: I18nManagerConstants | null = null;
  _languageChangeListener: ?EventSubscription = null;

  constructor(ctx: I18nManagerContext) {
    super(ctx);
    this._setupLanguageChangeListener();
  }

  _setupLanguageChangeListener(): void {
    if (!this._languageChangeListener && RCTDeviceEventEmitter) {
      try {
        this._languageChangeListener = RCTDeviceEventEmitter.addListener(
          'i18nManagerLanguageChanged',
          () => {
            this._cachedConstants = null;
          }
        );
      } catch (error) {
        console.error('Failed to register listener:', error);
      }
    }
  }

  getConstants(): I18nManagerConstants {
    if (this._cachedConstants == null) {
      this._cachedConstants = this.ctx.constantsCallback();
    }
    return this._cachedConstants;
  }

  get isRTL(): boolean {
    return this.getConstants().isRTL;
  }

  get doLeftAndRightSwapInRTL(): boolean {
    return this.getConstants().doLeftAndRightSwapInRTL;
  }
}
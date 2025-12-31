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
  _languageChangeListener: EventSubscription | null = null;

  constructor(protected ctx: I18nManagerContext) {
    super(ctx);
    this._setupLanguageChangeListener();
  }

  _getCachedConstants(): I18nManagerConstants {
    if (this._cachedConstants == null) {
      this._cachedConstants = this.ctx.constantsCallback();
    }
    return this._cachedConstants;
  }

  _invalidateCache() {
    this._cachedConstants = null;
  }

  _setupLanguageChangeListener() {
    if (!this._languageChangeListener) {
      try {
        if (RCTDeviceEventEmitter && typeof RCTDeviceEventEmitter.addListener === 'function') {
          this._languageChangeListener = RCTDeviceEventEmitter.addListener(
            "i18nManagerLanguageChanged", 
            () => {
              this._invalidateCache();
            }
          );
        }
      } catch (error) {
        console.error('Failed to register language change listener:', error);
      }
    }
  }

  getConstants: () => I18nManagerConstants = () => {
    return this._getCachedConstants();
  };

  get isRTL(): boolean {
    return this._getCachedConstants().isRTL;
  }

  get doLeftAndRightSwapInRTL(): boolean {
    return this._getCachedConstants().doLeftAndRightSwapInRTL;
  }

  cleanup() {
    if (this._languageChangeListener) {
      this._languageChangeListener.remove();
      this._languageChangeListener = null;
    }
  }
}

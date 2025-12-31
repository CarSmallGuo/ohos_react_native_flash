/**
 * Copyright (c) 2025 Huawei Technologies Co., Ltd.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

import { BaseI18nManagerDelegate } from './BaseI18nManagerDelegate';
import type {I18nManagerConstants} from '../NativeI18nManager';
import RCTDeviceEventEmitter from 'react-native/Libraries/EventEmitter/RCTDeviceEventEmitter';
import type {EventSubscription} from 'react-native/Libraries/vendor/emitter/EventEmitter';

export default class I18nManagerDelegate extends BaseI18nManagerDelegate {
  private cachedConstants: I18nManagerConstants | null = null;
  private languageChangeListener: EventSubscription | null = null;

  constructor(protected ctx: I18nManagerContext) {
    super(ctx);
    this.setupListener();
  }

  private setupListener() {
    if (!this.languageChangeListener && RCTDeviceEventEmitter) {
      try {
        this.languageChangeListener = RCTDeviceEventEmitter.addListener(
          "i18nManagerLanguageChanged",
          () => {
            this.cachedConstants = null;
          }
        );
      } catch (error) {
        console.error('Failed to register listener:', error);
      }
    }
  }

  private getCachedConstants(): I18nManagerConstants {
    if (this.cachedConstants === null) {
      this.cachedConstants = this.ctx.constantsCallback();
    }
    return this.cachedConstants;
  }

  override getConstants = (): I18nManagerConstants => {
    return this.getCachedConstants();
  };

  get isRTL(): boolean {
    return this.getCachedConstants().isRTL;
  }

  get doLeftAndRightSwapInRTL(): boolean {
    return this.getCachedConstants().doLeftAndRightSwapInRTL;
  }
}
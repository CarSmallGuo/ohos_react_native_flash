/**
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @flow strict-local
 * @format
 */

import type {I18nManagerConstants} from './NativeI18nManager';
import type {EventSubscription} from '../vendor/emitter/EventEmitter';

import Delegate from './delegates/I18nManagerDelegate';
import NativeI18nManager from './NativeI18nManager';
import RCTDeviceEventEmitter from '../EventEmitter/RCTDeviceEventEmitter';

let harmonyI18nConstants: I18nManagerConstants | null = null;

function getI18nManagerConstants(): I18nManagerConstants {
  if (NativeI18nManager) {
    const {isRTL, doLeftAndRightSwapInRTL, localeIdentifier} =
      NativeI18nManager.getConstants();
    return {isRTL, doLeftAndRightSwapInRTL, localeIdentifier};
  }

  return {
    isRTL: false,
    doLeftAndRightSwapInRTL: true,
  };
}

function getHarmonyI18nManagerConstants(): I18nManagerConstants {  
  if (harmonyI18nConstants == null) {
    harmonyI18nConstants = getI18nManagerConstants();
  }
  return harmonyI18nConstants;
}

function invalidateHarmonyI18nConstantsCache() {
  harmonyI18nConstants = null;
}

let languageChangeListener: ?EventSubscription = null;

function addLanguageListener() {
  languageChangeListener = RCTDeviceEventEmitter.addListener("i18nManagerLanguageChanged", (event) => {
    invalidateHarmonyI18nConstantsCache();
  });
}

function setupLanguageChangeListener() {
  if (!languageChangeListener) {    
    try {
      if (RCTDeviceEventEmitter && typeof RCTDeviceEventEmitter.addListener === 'function') {
        addLanguageListener();
      }
    } catch (error) {
      console.error('Failed to register listener:', error);
    }
  }
}

function getHarmonyConstantsCallback(): I18nManagerConstants {
  return getHarmonyI18nManagerConstants();
}

function getHarmonyConstants(): I18nManagerConstants {
  return getHarmonyI18nManagerConstants();
}

const DELEGATE = new Delegate({constantsCallback: getHarmonyConstantsCallback});

setupLanguageChangeListener();

module.exports = {
  getConstants: getHarmonyConstants,

  allowRTL: (shouldAllow: boolean) => {
    if (!NativeI18nManager) {
      return;
    }

    NativeI18nManager.allowRTL(shouldAllow);
    invalidateHarmonyI18nConstantsCache();
  },

  forceRTL: (shouldForce: boolean) => {
    if (!NativeI18nManager) {
      return;
    }

    NativeI18nManager.forceRTL(shouldForce);
    invalidateHarmonyI18nConstantsCache();
  },

  swapLeftAndRightInRTL: (flipStyles: boolean) => {
    if (!NativeI18nManager) {
      return;
    }

    NativeI18nManager.swapLeftAndRightInRTL(flipStyles);
    invalidateHarmonyI18nConstantsCache();
  },

  get isRTL(): boolean {
    return getHarmonyI18nManagerConstants().isRTL;
  },

  get doLeftAndRightSwapInRTL(): boolean {
    return getHarmonyI18nManagerConstants().doLeftAndRightSwapInRTL;
  },
};
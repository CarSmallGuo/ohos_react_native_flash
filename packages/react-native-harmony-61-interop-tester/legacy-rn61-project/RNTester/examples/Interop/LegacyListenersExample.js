/**
 * Copyright (c) 2025 Huawei Technologies Co., Ltd.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

/**
 * Simple smoke test for legacy removeEventListener/removeListener interop.
 * Registers and immediately removes listeners on several modules.
 */
'use strict';

const React = require('react');
const {
  Text,
  View,
  Dimensions,
  AppState,
  Keyboard,
  Linking,
  AccessibilityInfo,
  AppRegistry,
  BackHandler,
} = require('react-native');

function tryRemove(call) {
  try {
    call();
    return null;
  } catch (e) {
    return String(e && e.message ? e.message : e);
  }
}

exports.title = 'LegacyListeners Smoke Test';
exports.description = 'Verifies removeEventListener/removeListener exist and work.';
exports.examples = [
  {
    title: 'Run',
    render() {
      const errors = [];

      // AccessibilityInfo: addEventListener/removeEventListener
      const accHandler = () => {};
      try {
        const accSub = AccessibilityInfo.addEventListener('change', accHandler);
        const errA = tryRemove(() => AccessibilityInfo.removeEventListener('change', accHandler));
        if (errA) errors.push(`AccessibilityInfo: ${errA}`);
        const errAb = tryRemove(() => accSub && typeof accSub.remove === 'function' && accSub.remove());
        if (errAb) errors.push(`AccessibilityInfo sub.remove(): ${errAb}`);
      } catch (e) {
        errors.push(`AccessibilityInfo setup failed: ${String(e && e.message ? e.message : e)}`);
      }

      // Dimensions: addEventListener/removeEventListener
      const dimHandler = () => {};
      try {
        const dimSub = Dimensions.addEventListener('change', dimHandler);
        const err1 = tryRemove(() => Dimensions.removeEventListener('change', dimHandler));
        if (err1) errors.push(`Dimensions: ${err1}`);
        const err1b = tryRemove(() => dimSub && typeof dimSub.remove === 'function' && dimSub.remove());
        if (err1b) errors.push(`Dimensions sub.remove(): ${err1b}`);
      } catch (e) {
        errors.push(`Dimensions setup failed: ${String(e && e.message ? e.message : e)}`);
      }

      // AppState: addEventListener/removeEventListener
      const appHandler = () => {};
      try {
        const appSub = AppState.addEventListener('change', appHandler);
        const err2 = tryRemove(() => AppState.removeEventListener('change', appHandler));
        if (err2) errors.push(`AppState: ${err2}`);
        const err2b = tryRemove(() => appSub && typeof appSub.remove === 'function' && appSub.remove());
        if (err2b) errors.push(`AppState sub.remove(): ${err2b}`);
      } catch (e) {
        errors.push(`AppState setup failed: ${String(e && e.message ? e.message : e)}`);
      }

      // BackHandler: addEventListener/removeEventListener
      const backHandler = () => false;
      try {
        const bhSub = BackHandler.addEventListener('hardwareBackPress', backHandler);
        const errBH = tryRemove(() => BackHandler.removeEventListener('hardwareBackPress', backHandler));
        if (errBH) errors.push(`BackHandler: ${errBH}`);
        const errBHb = tryRemove(() => bhSub && typeof bhSub.remove === 'function' && bhSub.remove());
        if (errBHb) errors.push(`BackHandler sub.remove(): ${errBHb}`);
      } catch (e) {
        errors.push(`BackHandler setup failed: ${String(e && e.message ? e.message : e)}`);
      }

      // Keyboard: addListener/removeListener (legacy)
      const kbHandler = () => {};
      try {
        const kbSub = Keyboard.addListener('keyboardDidShow', kbHandler);
        const err3 = tryRemove(() => Keyboard.removeListener('keyboardDidShow', kbHandler));
        if (err3) errors.push(`Keyboard: ${err3}`);
        const err3b = tryRemove(() => kbSub && typeof kbSub.remove === 'function' && kbSub.remove());
        if (err3b) errors.push(`Keyboard sub.remove(): ${err3b}`);
      } catch (e) {
        errors.push(`Keyboard setup failed: ${String(e && e.message ? e.message : e)}`);
      }

      // Linking: addEventListener/removeEventListener (legacy RN61 patterns used in some apps)
      const linkHandler = () => {};
      try {
        const linkSub = Linking.addEventListener('url', linkHandler);
        const err4 = tryRemove(() => Linking.removeEventListener('url', linkHandler));
        if (err4) errors.push(`Linking: ${err4}`);
        const err4b = tryRemove(() => linkSub && typeof linkSub.remove === 'function' && linkSub.remove());
        if (err4b) errors.push(`Linking sub.remove(): ${err4b}`);
      } catch (e) {
        errors.push(`Linking setup failed: ${String(e && e.message ? e.message : e)}`);
      }

      const ok = errors.length === 0;
      return (
        <View>
          <Text>{ok ? 'OK - legacy listeners registered and removed correctly' : 'FAIL'}</Text>
          {!ok && errors.map((e, i) => (
            <Text key={String(i)}>{e}</Text>
          ))}
        </View>
      );
    },
  },
];

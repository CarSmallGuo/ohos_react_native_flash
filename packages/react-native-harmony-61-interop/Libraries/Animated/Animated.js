/**
 * Copyright (c) 2025 Huawei Technologies Co., Ltd.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

'use strict';

// Wrap Harmony 0.77 Animated to restore RN 0.61-friendly call patterns,
// especially around Animated.event where the second options argument
// used to be optional or a listener function.

const HarmonyAnimatedModule = require('@react-native-oh/react-native-harmony/Libraries/Animated/Animated');
const Animated77 =
  HarmonyAnimatedModule && HarmonyAnimatedModule.default
    ? HarmonyAnimatedModule.default
    : HarmonyAnimatedModule;

function wrapAnimatedEvent(baseEvent) {
  return function wrappedEvent(mapping, arg2, arg3) {
    // RN 0.61 often called Animated.event(mapping) without options.
    // Ensure options exist to avoid warnings and keep semantics.
    if (typeof arg2 === 'function') {
      // Animated.event(mapping, listener)
      return baseEvent(mapping, {useNativeDriver: false, listener: arg2});
    }
    if (arg2 == null && arg3 && typeof arg3 === 'object') {
      // Tolerate historical signatures with a third config arg.
      return baseEvent(mapping, arg3);
    }
    const config = arg2 ?? {useNativeDriver: false};
    return baseEvent(mapping, config);
  };
}

function wrapAnimationConfig(baseFn) {
  return function wrappedAnimation(value, config) {
    const cfg = config == null ? {} : config;
    if (typeof cfg.useNativeDriver === 'undefined') {
      cfg.useNativeDriver = false;
    }
    return baseFn(value, cfg);
  };
}

const baseEvent =
  Animated77 && typeof Animated77.event === 'function'
    ? Animated77.event
    : null;
const baseTiming =
  Animated77 && typeof Animated77.timing === 'function'
    ? Animated77.timing
    : null;
const baseSpring =
  Animated77 && typeof Animated77.spring === 'function'
    ? Animated77.spring
    : null;
const baseDecay =
  Animated77 && typeof Animated77.decay === 'function'
    ? Animated77.decay
    : null;

const AnimatedWrapped = {
  // Spread base surface and override only `event`.
  ...Animated77,
  event: baseEvent ? wrapAnimatedEvent(baseEvent) : undefined,
  // RN 0.61 compatibility: default missing useNativeDriver to false
  // to avoid warnings in legacy code paths.
  timing: baseTiming ? wrapAnimationConfig(baseTiming) : Animated77 && Animated77.timing,
  spring: baseSpring ? wrapAnimationConfig(baseSpring) : Animated77 && Animated77.spring,
  decay: baseDecay ? wrapAnimationConfig(baseDecay) : Animated77 && Animated77.decay,
};

// Export in both CommonJS and compat default form.
module.exports = AnimatedWrapped;
module.exports.default = AnimatedWrapped;

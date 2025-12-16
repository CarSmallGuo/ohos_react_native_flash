/**
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @flow strict-local
 * @format
 */

'use strict';

/**
 * Check for compatibility between the JS and native code.
 * You can use this module directly, or just require InitializeCore.
 */
// RNOH 0.61 PATCH: Replace harmony's checkNativeVersion logic
// Here you can implement your custom logic

// For example, if you want to completely replace the logic:
// const ReactNativeVersionCheck = require('./ReactNativeVersionCheck');
// ReactNativeVersionCheck.checkVersions();

// Or if you want to do something different:
console.log('61-interop no checkVersions');
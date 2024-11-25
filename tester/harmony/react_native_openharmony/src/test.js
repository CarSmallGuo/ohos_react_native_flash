/**
 * Copyright (c) 2024 Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @flow strict-local
 * @format
 */

import NativeI18nManager from 'react-native/Libraries/ReactNative/NativeI18nManager';

const i18nConstants: {|
    doLeftAndRightSwapInRTL: boolean,
    isRTL: boolean,
    localeIdentifier?: ?string,
        |} = getI18nManagerConstants();

function getI18nManagerConstants() {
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

module.exports = {
    getConstants: (): {|
    doLeftAndRightSwapInRTL: boolean,
    isRTL: boolean,
    localeIdentifier: ?string,
    |} => {
    // RNOH patch
    return Platform.OS === "harmony" ? getI18nManagerConstants() : i18nConstants;
    // return i18nConstants;
},

allowRTL: (shouldAllow: boolean) => {
    if (!NativeI18nManager) {
        return;
    }

    NativeI18nManager.allowRTL(shouldAllow);
},

forceRTL: (shouldForce: boolean) => {
    if (!NativeI18nManager) {
        return;
    }

    NativeI18nManager.forceRTL(shouldForce);
},

swapLeftAndRightInRTL: (flipStyles: boolean) => {
    if (!NativeI18nManager) {
        return;
    }

    NativeI18nManager.swapLeftAndRightInRTL(flipStyles);
},

// RNOH patch
get isRTL() {
    return Platform.OS === "harmony" ? getI18nManagerConstants().isRTL : i18nConstants.isRTL;
    对 +69 行的评论
    hyh
    hyh 成员 11月22日 17:08
    所有在源社区代码中的修改，加上RNOH-Patch的说明，参考其他修改

    表态
    回复
    瞿欣
    瞿欣 3 小时前
    已修改

    表态
    回复
    Dark
    在此留下评论...
},
// isRTL: i18nConstants.isRTL,

// RNOH patch
get doLeftAndRightSwapInRTL() {
    return Platform.OS === "harmony" ? getI18nManagerConstants().doLeftAndRightSwapInRTL : i18nConstants.doLeftAndRightSwapInRTL;
},
// doLeftAndRightSwapInRTL: i18nConstants.doLeftAndRightSwapInRTL,
};
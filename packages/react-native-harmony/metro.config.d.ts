/**
 * Copyright (c) 2024 Huawei Technologies Co., Ltd.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE-MIT file in the root directory of this source tree.
 */

import type { InputConfigT } from '@react-native/metro-config';

interface HarmonyMetroConfigOptions {
  reactNativeHarmonyPackageName?: string;
  /**
   * @internal
   */
  __reactNativeHarmonyPattern?: string;
}

export function createHarmonyMetroConfig(
  options?: HarmonyMetroConfigOptions
): InputConfigT;

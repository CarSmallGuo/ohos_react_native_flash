/**
 * Copyright (c) 2024 Huawei Technologies Co., Ltd.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

import { TurboModule } from '../TurboModule/RCTExport';
import * as TurboModuleRegistry from '../TurboModule/TurboModuleRegistry';

interface Spec extends TurboModule {
  getSystemColor: (colorKeys: string[]) => string | null;
}

export const NativePlatformColor =
  TurboModuleRegistry.getEnforcing<Spec>('PlatformColor');

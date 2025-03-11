/**
 * Copyright (c) 2024 Huawei Technologies Co., Ltd.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE-MIT file in the root directory of this source tree.
 */

import { TurboModuleRegistry } from "react-native";
import type { TurboModule } from "react-native/Libraries/TurboModule/RCTExport";

export interface SpecNavigationTurboModule extends TurboModule {
  navigatePush(name: string, param: object): void;
  navigatePop(): void;
}

export default TurboModuleRegistry.getEnforcing<SpecNavigationTurboModule>('NavigationTurboModule');
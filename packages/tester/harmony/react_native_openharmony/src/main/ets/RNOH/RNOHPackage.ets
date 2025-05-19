/**
 * Copyright (c) 2024 Huawei Technologies Co., Ltd.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

import { RNPackage } from "./RNPackage"
import { ComponentBuilderContext } from "./EtsRNOHContext"

/**
 * @api
 * Base class for creating packages that register custom native components for use
 * in RNOH applications.
 */
export class RNOHPackage extends RNPackage {
  /**
   * Maps component names to their wrapped builders.
   * 
   * Use this method to register custom native components that can be used in RNOH
   * applications.
   * 
   * @returns map where:
   *   - key: Name of the custom component as used in RNOH
   *   - value: WrappedBuilder that constructs the component with provided
   *     ComponentBuilderContext
   * 
   * RNOH calls the builders to create instances of corresponding native 
   * components.
   */
  createWrappedCustomRNComponentBuilderByComponentNameMap(): Map<string, WrappedBuilder<[ComponentBuilderContext]>> {
    return new Map()
  }
}
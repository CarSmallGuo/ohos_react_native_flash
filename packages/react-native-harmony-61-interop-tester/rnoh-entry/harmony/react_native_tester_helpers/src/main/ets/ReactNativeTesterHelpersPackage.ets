/**
 * Copyright (c) 2025 Huawei Technologies Co., Ltd.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */
import {
  RNOHPackage,
  ComponentBuilderContext,
  DescriptorWrapperFactoryByDescriptorTypeCtx,
  DescriptorWrapperFactoryByDescriptorType
} from "@rnoh/react-native-openharmony"
import { RNC } from "./generated"
import { RNUpdatePropertiesExampleView } from "./components/RNUpdatePropertiesExampleView"

export default class RNTesterHelpersPackage extends RNOHPackage {
  override createWrappedCustomRNComponentBuilderByComponentNameMap() {
    const result = new Map<string, WrappedBuilder<[ComponentBuilderContext]>>();
    result.set(RNUpdatePropertiesExampleView.NAME, wrapBuilder(buildRNUpdatePropertiesExampleView))
    return result;
  }

  override createDescriptorWrapperFactoryByDescriptorType(_: DescriptorWrapperFactoryByDescriptorTypeCtx) {
    const result: DescriptorWrapperFactoryByDescriptorType = {}
    result[RNUpdatePropertiesExampleView.NAME] =
      (ctx) => new RNC.UpdatePropertiesExampleView.DescriptorWrapper(ctx.descriptor);
    return result;
  }
}

@Builder
function buildRNUpdatePropertiesExampleView(ctx: ComponentBuilderContext) {
  RNUpdatePropertiesExampleView({
    ctx: ctx.rnComponentContext,
    tag: ctx.tag,
  })
}



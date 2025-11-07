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
import { RNFlexibleSizeExampleView } from "./components/RNFlexibleSizeExampleView"

export default class RNTesterHelpersPackage extends RNOHPackage {
  override createWrappedCustomRNComponentBuilderByComponentNameMap() {
    const result = new Map<string, WrappedBuilder<[ComponentBuilderContext]>>();
    result.set(RNUpdatePropertiesExampleView.NAME, wrapBuilder(buildRNUpdatePropertiesExampleView))
    result.set(RNFlexibleSizeExampleView.NAME, wrapBuilder(buildRNFlexibleSizeExampleView))
    return result;
  }

  override createDescriptorWrapperFactoryByDescriptorType(_: DescriptorWrapperFactoryByDescriptorTypeCtx) {
    const result: DescriptorWrapperFactoryByDescriptorType = {}
    result[RNUpdatePropertiesExampleView.NAME] =
      (ctx) => new RNC.UpdatePropertiesExampleView.DescriptorWrapper(ctx.descriptor);
    result[RNFlexibleSizeExampleView.NAME] = (ctx) => new RNC.FlexibleSizeExampleView.DescriptorWrapper(ctx.descriptor)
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

@Builder
function buildRNFlexibleSizeExampleView(ctx: ComponentBuilderContext) {
  RNFlexibleSizeExampleView({
    ctx: ctx.rnComponentContext,
    tag: ctx.tag,
  })
}


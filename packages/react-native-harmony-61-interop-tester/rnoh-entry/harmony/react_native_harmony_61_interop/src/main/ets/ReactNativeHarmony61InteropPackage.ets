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
import { RNCheckBox } from "./components/RNCheckBox"
import { RNSlider } from "./components/RNSLider"
import { RNC } from "./generated"
import { RNSlider as RNCSlider } from "./patched/RNSLider"

export default class ReactHarmony61InteropPackage extends RNOHPackage {
  override createWrappedCustomRNComponentBuilderByComponentNameMap() {
    const result = new Map<string, WrappedBuilder<[ComponentBuilderContext]>>();
    result.set(RNCheckBox.NAME, wrapBuilder(buildRNCheckBox))
    result.set(RNSlider.NAME, wrapBuilder(buildRNSlider))
    return result;
  }

  override createDescriptorWrapperFactoryByDescriptorType(_: DescriptorWrapperFactoryByDescriptorTypeCtx) {
    const result: DescriptorWrapperFactoryByDescriptorType = {}
    result[RNC.RNCheckBox.NAME] = (ctx2) => new RNC.RNCheckBox.DescriptorWrapper(ctx2.descriptor)
    result[RNCSlider.NAME] = (ctx) => new RNCSlider.DescriptorWrapper(ctx.descriptor)
    return result;
  }
}

@Builder
function buildRNCheckBox(ctx: ComponentBuilderContext) {
  RNCheckBox({
    ctx: ctx.rnComponentContext,
    tag: ctx.tag,
  })
}

@Builder
function buildRNSlider(ctx: ComponentBuilderContext) {
  RNSlider({
    ctx: ctx.rnComponentContext,
    tag: ctx.tag,
  })
}


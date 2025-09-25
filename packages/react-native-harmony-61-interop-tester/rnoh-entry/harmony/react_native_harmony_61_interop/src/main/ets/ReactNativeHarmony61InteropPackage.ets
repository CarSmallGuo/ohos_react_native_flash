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
  DescriptorWrapperFactoryByDescriptorType,
} from "@rnoh/react-native-openharmony"
import { MaskedView, MASKED_VIEW_TYPE } from "./components/MaskedView";
import { RNCheckBox } from "./components/RNCheckBox"
import { RNPicker } from "./components/RNPicker"
import { RNSegmentedControl } from "./components/RNSegmentedControl"
import { RNC } from "./generated"

export default class ReactHarmony61InteropPackage extends RNOHPackage {
  override createWrappedCustomRNComponentBuilderByComponentNameMap() {
    const result = new Map<string, WrappedBuilder<[ComponentBuilderContext]>>();
    result.set(RNCheckBox.NAME, wrapBuilder(buildRNCheckBox))
    result.set(RNPicker.NAME, wrapBuilder(buildRNPicker))
    result.set(MASKED_VIEW_TYPE, wrapBuilder(buildMaskedView))
    result.set(RNSegmentedControl.NAME, wrapBuilder(buildRNSegmentedControl))
    return result;
  }

  override createDescriptorWrapperFactoryByDescriptorType(_: DescriptorWrapperFactoryByDescriptorTypeCtx) {
    const result: DescriptorWrapperFactoryByDescriptorType = {}
    result[RNC.RNCheckBox.NAME] = (ctx) => new RNC.RNCheckBox.DescriptorWrapper(ctx.descriptor)
    result[RNC.RNPicker.NAME] = (ctx) => new RNC.RNPicker.DescriptorWrapper(ctx.descriptor)
    result[RNC.RNCMaskedView.NAME] = (ctx2) => new RNC.RNCMaskedView.DescriptorWrapper(ctx2.descriptor)
    result[RNC.RNSegmentedControl.NAME] = (ctx) => new RNC.RNSegmentedControl.DescriptorWrapper(ctx.descriptor)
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
function buildRNPicker(ctx: ComponentBuilderContext) {
  RNPicker({
    ctx: ctx.rnComponentContext,
    tag: ctx.tag,
  })
}

@Builder
function buildMaskedView(ctx: ComponentBuilderContext) {
  MaskedView({
    ctx: ctx.rnComponentContext,
    tag: ctx.tag,
  })
}

@Builder
function buildRNSegmentedControl(ctx: ComponentBuilderContext) {
  RNSegmentedControl({
    ctx: ctx.rnComponentContext,
    tag: ctx.tag,
  })
}

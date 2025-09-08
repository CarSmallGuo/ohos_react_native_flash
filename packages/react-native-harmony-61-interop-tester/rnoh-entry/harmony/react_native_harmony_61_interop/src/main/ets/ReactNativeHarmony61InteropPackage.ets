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
  AnyThreadTurboModule,
  AnyThreadTurboModuleContext
} from "@rnoh/react-native-openharmony"
import { AsyncStorageTurboModule, NAME as ASYNC_STORAGE_NAME } from "./async_storage/AsyncStorageTurboModule"
import { RNCheckBox } from "./components/RNCheckBox"
import { RNPicker } from "./components/RNPicker"
import { RNC } from "./generated"

export default class ReactHarmony61InteropPackage extends RNOHPackage {
  override createWrappedCustomRNComponentBuilderByComponentNameMap() {
    const result = new Map<string, WrappedBuilder<[ComponentBuilderContext]>>();
    result.set(RNCheckBox.NAME, wrapBuilder(buildRNCheckBox))
    result.set(RNPicker.NAME, wrapBuilder(buildRNPicker))
    return result;
  }

  override createDescriptorWrapperFactoryByDescriptorType(_: DescriptorWrapperFactoryByDescriptorTypeCtx) {
    const result: DescriptorWrapperFactoryByDescriptorType = {}
    result[RNC.RNCheckBox.NAME] = (ctx) => new RNC.RNCheckBox.DescriptorWrapper(ctx.descriptor)
    result[RNC.RNPicker.NAME] = (ctx) => new RNC.RNPicker.DescriptorWrapper(ctx.descriptor)
    return result;
  }

  override getAnyThreadTurboModuleFactoryByNameMap(): Map<string, (ctx: AnyThreadTurboModuleContext) => AnyThreadTurboModule | null> {
    return new Map<string, (ctx: AnyThreadTurboModuleContext) => AnyThreadTurboModule>()
      .set(AsyncStorageTurboModule.NAME, (ctx) => new AsyncStorageTurboModule(ctx))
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


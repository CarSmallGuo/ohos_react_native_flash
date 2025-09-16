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
  AnyThreadTurboModuleContext,
} from "@rnoh/react-native-openharmony"
import { RNCheckBox } from "./components/RNCheckBox"
import { RNClipboardTurboModule } from "./components/Clipboard/RNClipboardTurboModule";
import { RNC } from "./generated"

export default class ReactHarmony61InteropPackage extends RNOHPackage {
  override createWrappedCustomRNComponentBuilderByComponentNameMap() {
    const result = new Map<string, WrappedBuilder<[ComponentBuilderContext]>>();
    result.set(RNCheckBox.NAME, wrapBuilder(buildRNCheckBox))
    return result;
  }

  override getAnyThreadTurboModuleFactoryByNameMap() {
    return new Map<string, (ctx: AnyThreadTurboModuleContext) => AnyThreadTurboModule | null>()
      .set(RNClipboardTurboModule.NAME, (ctx) => new RNClipboardTurboModule(ctx))
  }

  override createDescriptorWrapperFactoryByDescriptorType(_: DescriptorWrapperFactoryByDescriptorTypeCtx) {
    const result: DescriptorWrapperFactoryByDescriptorType = {}
    result[RNC.RNCheckBox.NAME] = (ctx2) => new RNC.RNCheckBox.DescriptorWrapper(ctx2.descriptor)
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



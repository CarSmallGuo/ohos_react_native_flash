/**
 * Copyright (c) 2025 Huawei Technologies Co., Ltd.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

import {
  ComponentBuilderContext,
  RNComponentContext,
  RNComponentFactory,
  RNViewBase,
} from '@rnoh/react-native-openharmony'
import { RNMaskedView as GENERATED } from "../generated/components/RNMaskedView"

@Component
export struct RNMaskedView {
  public static NAME: string = GENERATED.NAME
  // ----------------------------------------
  ctx!: RNComponentContext
  tag: number = 0
  // ----------------------------------------
  @State private descriptor: GENERATED.DescriptorWrapper = {} as GENERATED.DescriptorWrapper
  @BuilderParam buildCustomComponent: (componentBuilderContext: ComponentBuilderContext) => void
  private cleanUpCallbacks: (() => void)[] = []

  aboutToAppear() {
    this.onDescriptorWrapperChange(this.ctx.descriptorRegistry.findDescriptorWrapperByTag<GENERATED.DescriptorWrapper>(this.tag)!)
    this.cleanUpCallbacks.push(this.ctx.descriptorRegistry.subscribeToDescriptorChanges(this.tag,
      (_descriptor, newDescriptorWrapper) => {
        if (newDescriptorWrapper instanceof GENERATED.DescriptorWrapper) {
          this.onDescriptorWrapperChange(newDescriptorWrapper)
        }
      }
    ))
  }

  aboutToDisappear() {
    this.cleanUpCallbacks.forEach(cb => cb())
  }

  private onDescriptorWrapperChange(descriptor: GENERATED.DescriptorWrapper) {
    this.descriptor = descriptor
  }

  build() {
    RNViewBase({ ctx: this.ctx, tag: this.tag }) {
      ForEach(this.descriptor.childrenTags, (childrenTag: number, index: number) => {
        if (index != 0) {
          RNComponentFactory({ ctx: this.ctx, tag: childrenTag, buildCustomComponent: this.buildCustomComponent })
        }
      }, (childrenTag: number) => childrenTag.toString())
      RNComponentFactory({
        ctx: this.ctx,
        tag: this.descriptor.childrenTags[0],
        buildCustomComponent: this.buildCustomComponent
      })
    }
  }
}
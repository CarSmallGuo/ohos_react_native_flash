/**
 * Copyright (c) 2025 Huawei Technologies Co., Ltd.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

import { RNComponentContext, RNViewBase } from "@rnoh/react-native-openharmony"
import { RNSegmentedControl as GENERATED } from "../generated/components/RNSegmentedControl"
import {
  SegmentButton,
  SegmentButtonOptions,
  ItemRestriction,
  SegmentButtonTextItem
} from "@ohos.arkui.advanced.SegmentButton"

@Component
export struct RNSegmentedControl {
  public static NAME: string = GENERATED.NAME
  // ----------------------------------------
  // RN Component Interface
  public ctx!: RNComponentContext
  public tag: number = 0
  // ----------------------------------------
  // RN Component Common Private Properties
  @State private descriptor: GENERATED.DescriptorWrapper =
    {} as GENERATED.DescriptorWrapper
  private eventEmitter: GENERATED.EventEmitter | undefined = undefined
  private cleanUpCallbacks: (() => void)[] = []
  // ----------------------------------------
  // RN Component Specific Private Properties
  @State options: SegmentButtonOptions = SegmentButtonOptions.tab({
    buttons: [{ text: "one"}, { text: "two"}],
    backgroundBlurStyle: BlurStyle.BACKGROUND_THICK,
  })
  @State selectedOptionIndexes: number[] | undefined = undefined;

  aboutToAppear() {
    this.eventEmitter = new GENERATED.EventEmitter(this.ctx.rnInstance, this.tag)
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

    this.options = SegmentButtonOptions.tab({
      buttons: descriptor.props.options.buttons as ItemRestriction<SegmentButtonTextItem>,
      backgroundBlurStyle: BlurStyle.BACKGROUND_THICK,
    })
    this.selectedOptionIndexes = descriptor.props.selectedIndexes;
  }

  build() {
    RNViewBase({ ctx: this.ctx, tag: this.tag }) {
      SegmentButton({
        options: this.options,
        selectedIndexes: $selectedOptionIndexes,
      })
        .enabled(this.descriptor.props.enabled)
        .width("100%")
        .height("100%")
    }
  }
}

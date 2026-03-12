/**
 * Copyright (c) 2025 Huawei Technologies Co., Ltd.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

import { RNComponentContext, RNViewBase, RNSurface } from "@rnoh/react-native-openharmony"
import { UpdatePropertiesExampleView as GENERATED } from "../generated/components/UpdatePropertiesExampleView"

@Component
export struct RNUpdatePropertiesExampleView {
  public static NAME: string = GENERATED.NAME
  // ----------------------------------------
  public ctx: RNComponentContext = {} as RNComponentContext
  public tag: number = 0
  // ----------------------------------------
  @State private descriptor: GENERATED.DescriptorWrapper =
    {} as GENERATED.DescriptorWrapper
  private eventEmitter: GENERATED.EventEmitter | undefined = undefined
  private cleanUpCallbacks: (() => void)[] = []
  // ----------------------------------------
  private rootViewColor: "beige" | "purple" = "beige"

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
  }

  build() {
    RNViewBase({ ctx: this.ctx, tag: this.tag }) {
      Column() {
        Button("change color").onClick(() => {
          this.rootViewColor = this.rootViewColor === "beige" ? "purple" : "beige";
          this.ctx.rnInstance.getSurfaceHandleByAppKey("SetPropertiesExampleApp")?.setProps({
            color: this.rootViewColor
          })
        })
          .height(32)
        RNSurface({
          ctx: this.ctx,
          surfaceConfig: { initialProps: { color: this.rootViewColor }, appKey: "SetPropertiesExampleApp" }
        })
          .height(this.descriptor.height - 32)
      }
      .width("100%")
      .height("100%")
    }
  }
}

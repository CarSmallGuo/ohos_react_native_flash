/**
 * MIT License
 *
 * Copyright (C) 2025 Huawei Device Co., Ltd.
 *
 * Permission is hereby granted, free of charge, to any person obtaining a copy
 * of this software and associated documentation files (the "Software"), to deal
 * in the Software without restriction, including without limitation the rights
 * to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
 * copies of the Software, and to permit persons to whom the Software is
 * furnished to do so, subject to the following conditions:
 *
 * The above copyright notice and this permission notice shall be included in all
 * copies or substantial portions of the Software.
 *
 * THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
 * IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
 * FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
 * AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
 * LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
 * OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
 * SOFTWARE.
 */

import {
  RNOHContext, RNViewBase, RNOHLogger, Color as RNOHColor
} from '@rnoh/react-native-openharmony'
import {
  MaterialProgressBar, MaterialProgressStyle, MaterialProgress,
} from "@ohos/materialprogressbar";

import { RNProgressBar as GENERATED } from "../generated/components/RNProgressBar";

function makeBgColor(color: RNOHColor): RNOHColor {
  const segments = color.toSegments();
  const r = segments[0];
  const g = segments[1];
  const b = segments[2];
  const a = segments[3];

  return new RNOHColor({
    r: Math.round(r * 255),
    g: Math.round(g * 255),
    b: Math.round(b * 255),
    a: Math.round(a * 255 * 0.15)
  });
}

@Component
export struct RNProgressBar {
  public static NAME: string = GENERATED.NAME;
  // ----------------------------------------
  public ctx: RNOHContext = {} as RNOHContext;
  public tag: number = 0;
  // ----------------------------------------
  private logger: RNOHLogger = {} as RNOHLogger;
  @State descriptor: GENERATED.Descriptor = {} as GENERATED.Descriptor;
  @State private descriptorWrapper: GENERATED.DescriptorWrapper = {} as GENERATED.DescriptorWrapper;
  private cleanUpCallbacks: (() => void)[] = [];
  private barModel: MaterialProgress.MaterialModel = new MaterialProgress.MaterialModel();
  @State private progress: number = 30;

  aboutToAppear() {
    this.logger = this.ctx.logger.clone(RNProgressBar.NAME);

    this.descriptor = this.ctx.descriptorRegistry.getDescriptor<GENERATED.Descriptor>(this.tag);
    this.onDescriptorWrapperChange(new GENERATED.DescriptorWrapper(this.descriptor));

    this.cleanUpCallbacks.push(this.ctx.descriptorRegistry.subscribeToDescriptorChanges(this.tag,
      (newDescriptor, newDescriptorWrapper) => {
        this.descriptor = newDescriptor as GENERATED.Descriptor;
        if (newDescriptorWrapper instanceof GENERATED.DescriptorWrapper) {
          this.onDescriptorWrapperChange(newDescriptorWrapper);
        }
      }
    ));
  }

  private onDescriptorWrapperChange(descriptorWrapper: GENERATED.DescriptorWrapper) {
    this.logger.debug(`onDescriptorWrapperChange, props: ${JSON.stringify(this.descriptorWrapper.props)}`);
    this.descriptorWrapper = descriptorWrapper;

    // HACK: Setting style once is not enough for some reason,
    // and the progress will revert to circular style.
    // Hence this line
    this.barModel.style = MaterialProgressStyle.MaterialHorizontal;

    this.barModel.indeterminateAngle = this.descriptorWrapper.props.indeterminate;
    this.barModel.indeterminate = false;

    const color = this.descriptorWrapper.props.color;
    this.barModel.color = color.toRGBAString();
    this.barModel.bgColor = makeBgColor(color).toRGBAString();

    if (!this.descriptorWrapper.props.indeterminate) {
      // HACK: a small enough value of `progress` (like 0) prevents the bar from rendering properly
      this.progress = Math.max(Math.floor(this.descriptorWrapper.props.progress * 100), 0.1);
      this.barModel.setProgress?.(this.progress);
    }
  }

  aboutToDisappear() {
    this.cleanUpCallbacks.forEach(cb => cb())
  }

  build() {
    RNViewBase({
      ctx: this.ctx,
      tag: this.tag,
    }) {
      Flex({ direction: FlexDirection.Column }) {
        MaterialProgressBar({
          // IMPORTANT: creating the model here directly might cause rendering issues,
          // It is more stable to just make it a member field of the component.
          modelBuild: this.barModel
        })
          .width('100%')
          .height('100%')
          .id(this.descriptorWrapper.props.testID)
      }
      .width('100%')
      .height('100%')
      .margin(2)
    }
  }
}
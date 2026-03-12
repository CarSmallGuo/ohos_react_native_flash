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
  RNOHContext,
  RNViewBase,
  convertColorSegmentsToString,
  RNOHLogger
} from '@rnoh/react-native-openharmony'
import { ComWheel, Model } from './ComWheel'

import { RNProgressWheel as GENERATED } from "../../generated/components/RNProgressWheel";

@Component
export struct RNProgressWheel {
  public static NAME: string = GENERATED.NAME;
  // ----------------------------------------
  public ctx: RNOHContext = {} as RNOHContext;
  public tag: number = 0;
  // ----------------------------------------
  private logger: RNOHLogger = {} as RNOHLogger;
  @State descriptor: GENERATED.Descriptor = {} as GENERATED.Descriptor;
  @State private descriptorWrapper: GENERATED.DescriptorWrapper = {} as GENERATED.DescriptorWrapper;
  private cleanUpCallbacks: (() => void)[] = [];
  // ----------------------------------------
  @State private comWheelModel: Model = new Model();

  aboutToAppear() {
    this.logger = this.ctx.logger.clone(RNProgressWheel.NAME);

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
    this.cleanUpCallbacks.push(() => {
      this.comWheelModel?.closeTimer()
    });
  }

  private onDescriptorWrapperChange(descriptorWrapper: GENERATED.DescriptorWrapper) {
    this.logger.debug(`onDescriptorWrapperChange, props: ${JSON.stringify(this.descriptorWrapper.props)}`);
    this.descriptorWrapper = descriptorWrapper;

    let diameter =
      Math.min(this.descriptor.layoutMetrics.frame.size.width, this.descriptor.layoutMetrics.frame.size.height);
    this.comWheelModel.setCircleRadius(diameter * 1.5)
      .setBarWidth(diameter / 16)
      .setRimWidth(0)
      .init();

    this.comWheelModel.barColor =
      convertColorSegmentsToString(this.descriptorWrapper.props.color.toSegments()) as ResourceColor;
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
        ComWheel({ model: $comWheelModel })
          .id(this.descriptorWrapper.props.testID)
      }
      .width('100%')
      .margin(2)
    }
  }
}
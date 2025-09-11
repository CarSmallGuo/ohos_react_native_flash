/**
 * Copyright (c) 2025 Huawei Technologies Co., Ltd.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE-MIT file in the root directory of this source tree.
 */

import { Descriptor, RNComponentContext, } from '@rnoh/react-native-openharmony';
import { RNC } from "@rnoh/react-native-openharmony/generated"
import { DrawerLayoutAndroidProps } from './types';

export type DrawerLayoutAndroidDescriptor = Descriptor<"AndroidDrawerLayout", DrawerLayoutAndroidProps>

@Component
export struct DrawerLayoutAndroid {
  @State arr: number[] = [1, 2, 3];
  @State current: number = 1;
  public static readonly NAME = "AndroidDrawerLayout";
  public ctx!: RNComponentContext
  public tag: number = 0
  @State descriptor: DrawerLayoutAndroidDescriptor = {} as DrawerLayoutAndroidDescriptor
  private cleanUpCallbacks: (() => void)[] = []

  aboutToAppear() {
    this.ctx.logger.info('Here: rendering DrawerLayoutAndroid.ets')
    this.descriptor = this.ctx.descriptorRegistry.getDescriptor<DrawerLayoutAndroidDescriptor>(this.tag)
    this.cleanUpCallbacks.push(this.ctx.descriptorRegistry.subscribeToDescriptorChanges(this.tag,
      (newDescriptor) => {
        this.descriptor = (newDescriptor as DrawerLayoutAndroidDescriptor)
      }
    ))
  }

  aboutToDisappear() {
    this.cleanUpCallbacks.forEach(cb => cb())
  }

  build() {
    //   SideBarContainer(SideBarContainerType.Overlay) {
    //     Column() {
    //       ForEach(this.arr, (item: number) => {
    //         Column({ space: 5 }) {
    //           Text("Index0" + item)
    //             .fontSize(25)
    //             .fontColor(this.current === item ? '#0A59F7' : '#999')
    //             .fontFamily('source-sans-pro,cursive,sans-serif')
    //         }
    //         .onClick(() => {
    //           this.current = item;
    //         })
    //       }, (item: string) => item)
    //     }.width('100%')
    //     .justifyContent(FlexAlign.SpaceEvenly)
    //     .backgroundColor('red')
    //
    //   }
    //   .sideBarWidth(300)
    //   .minSideBarWidth(50)
    //   .maxSideBarWidth(300)
    //   .minContentWidth(0)
    //   .onChange((value: boolean) => {
    //     console.info('status:' + value);
    //   })
    //   .divider({
    //     strokeWidth: '1vp',
    //     color: Color.Gray,
    //     startMargin: '4vp',
    //     endMargin: '4vp'
    //   })
    // }
  }
}

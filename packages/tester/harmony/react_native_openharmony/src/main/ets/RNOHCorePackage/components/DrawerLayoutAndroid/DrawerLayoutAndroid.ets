/**
 * Copyright (c) 2025 Huawei Technologies Co., Ltd.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE-MIT file in the root directory of this source tree.
 */

import {
  ComponentBuilderContext,
  Descriptor,
  RNComponentContext,
  RNViewBase,
  Tag,
} from '@rnoh/react-native-openharmony';
import { RNC } from "@rnoh/react-native-openharmony/generated"
import { DrawerLayoutAndroidProps } from './types';

export type DrawerLayoutAndroidDescriptor = Descriptor<"AndroidDrawerLayout", DrawerLayoutAndroidProps>

@Builder
export function buildDrawerLayoutAndroid(ctx: ComponentBuilderContext) {
  DrawerLayoutAndroid({
    ctx: ctx.rnComponentContext,
    tag: ctx.tag,
  })
}


@Component
export struct DrawerLayoutAndroid {
  @State arr: number[] = [1, 2, 3];
  @State current: number = 1;
  @State showSideBar: boolean = false;
  public static readonly NAME = "AndroidDrawerLayout";
  public ctx!: RNComponentContext
  public tag: number = 0
  @State descriptor: DrawerLayoutAndroidDescriptor = {} as DrawerLayoutAndroidDescriptor
  private cleanUpCallbacks: (() => void)[] = []

  @Builder
  buildIndexedComponent(ctx: RNComponentContext, parentTag: Tag, index: number) {
    Stack() {
      ctx.wrappedRNComponentBuilder.builder(ctx, ctx.createComponentDataSource({ tag: parentTag }).getData(index).tag)
    }
  }

  aboutToAppear() {
    this.descriptor = this.ctx.descriptorRegistry.getDescriptor<DrawerLayoutAndroidDescriptor>(this.tag)
    this.ctx.logger.info("here: childrenTags: " + JSON.stringify(this.descriptor.childrenTags))
    this.cleanUpCallbacks.push(this.ctx.descriptorRegistry.subscribeToDescriptorChanges(this.tag,
      (newDescriptor) => {
        this.descriptor = (newDescriptor as DrawerLayoutAndroidDescriptor)
        this.ctx.logger.info("here: childrenTags: " + JSON.stringify(this.descriptor.childrenTags))
      }
    ))
    this.cleanUpCallbacks.push(this.ctx.componentCommandReceiver.registerCommandCallback(
      this.tag,
      (command, args: Object[]) => {
        if (command === 'closeDrawer') {
          this.ctx.logger.info("here: closeDrawer")
          this.showSideBar = false;
        } else if (command === 'openDrawer') {
          this.showSideBar = true;
        }
      }));

  }

  aboutToDisappear() {
    this.cleanUpCallbacks.forEach(cb => cb())
  }

  /**
   * SideBarContainer expects exactly two ArkTS children. Because of that we can't use ContentSlot for the C-API
   * children directly here. We also have to use wrappedRNComponentBuilder instead of wrappedRNChildrenBuilder,
   * because of the same requirement.
   */

  build() {
    SideBarContainer(SideBarContainerType.Overlay) {
      RNViewBase({ ctx: this.ctx, tag: this.tag }) {
        if (this.descriptor.childrenTags.length == 2) {
          this.ctx.wrappedRNComponentBuilder.builder((this.ctx as RNComponentContext), this.descriptor.childrenTags[0])
        }
      }

      if (this.descriptor.childrenTags.length == 2) {
        this.ctx.wrappedRNComponentBuilder.builder((this.ctx as RNComponentContext), this.descriptor.childrenTags[1])
      }
    }
    .sideBarWidth(300)
    .minSideBarWidth(50)
    .maxSideBarWidth(300)
    .minContentWidth(0)
    .onChange((value: boolean) => {
      console.info('status:' + value);
    })
    .showSideBar(this.showSideBar)
    .divider({
      strokeWidth: '1vp',
      color: Color.Gray,
      startMargin: '4vp',
      endMargin: '4vp'
    })
  }
}


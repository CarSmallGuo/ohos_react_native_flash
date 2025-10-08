/**
 * Copyright (c) 2025 Huawei Technologies Co., Ltd.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE-MIT file in the root directory of this source tree.
 */

import {
  ComponentBuilderContext, RNComponentContext, RNViewBase, Tag,
} from '@rnoh/react-native-openharmony';
import { DrawerLayoutAndroidDescriptor, DrawerLayoutAndroidDescriptorWrapper, DrawerPosition } from './types';


@Builder
export function buildDrawerLayoutAndroid(ctx: ComponentBuilderContext) {
  DrawerLayoutAndroid({
    ctx: ctx.rnComponentContext,
    tag: ctx.tag,
  })
}

function getSideBarPosition(position: DrawerPosition | undefined): SideBarPosition {
  if (position === "right") {
    return SideBarPosition.End
  } else {
    return SideBarPosition.Start
  }
}

/**
 * Native component of DrawerLayoutAndroid, Due to platform limitations, not all RN props are supported.
 *
 * Currently working:
 * - drawerPosition
 * - drawerWidth
 * - drawerBackgroundColor
 * - renderNavigationView
 * - openDrawer/closeDrawer methods
 * - onDrawerOpen/onDrawerClose callbacks
 * - children
 * - styles
 *
 *  NOTE: unlike the original DrawerLayoutAndroid, the Side Bar Container can't currently be opened using swipe gestures, only programmatically using openDrawer() method.
 */

@Component
export struct DrawerLayoutAndroid {
  @State arr: number[] = [1, 2, 3];
  @State current: number = 1;
  @State showSideBar: boolean = false;
  public static readonly NAME = "AndroidDrawerLayout";
  public ctx!: RNComponentContext
  public tag: number = 0
  @State descriptor: DrawerLayoutAndroidDescriptor = {} as DrawerLayoutAndroidDescriptor
  @State private descriptorWrapper: DrawerLayoutAndroidDescriptorWrapper | undefined = undefined
  private cleanUpCallbacks: (() => void)[] = []

  aboutToAppear() {
    this.descriptor = this.ctx.descriptorRegistry.getDescriptor<DrawerLayoutAndroidDescriptor>(this.tag)
    this.descriptorWrapper = new DrawerLayoutAndroidDescriptorWrapper(this.descriptor);
    this.cleanUpCallbacks.push(this.ctx.descriptorRegistry.subscribeToDescriptorChanges(this.tag,
      (newDescriptor) => {
        this.descriptor = (newDescriptor as DrawerLayoutAndroidDescriptor)
        this.descriptorWrapper = new DrawerLayoutAndroidDescriptorWrapper(this.descriptor);
      }
    ))
    this.cleanUpCallbacks.push(this.ctx.componentCommandReceiver.registerCommandCallback(
      this.tag,
      (command, args: Object[]) => {
        if (command === 'closeDrawer') {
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
      if (this.descriptor.childrenTags.length == 2) {
        this.ctx.wrappedRNComponentBuilder.builder((this.ctx as RNComponentContext), this.descriptor.childrenTags[0])
      }
      RNViewBase({ ctx: this.ctx, tag: this.tag }) {
        if (this.descriptor.childrenTags.length == 2) {
          this.ctx.wrappedRNComponentBuilder.builder((this.ctx as RNComponentContext), this.descriptor.childrenTags[1])
        }
      }
    }
    .sideBarWidth(this.descriptorWrapper?.drawerWidth)
    .minSideBarWidth(this.descriptorWrapper?.drawerWidth)
    .maxSideBarWidth(this.descriptorWrapper?.drawerWidth)
    .minContentWidth(0)
    .showControlButton(false)
    .sideBarPosition(getSideBarPosition(this.descriptorWrapper?.drawerPosition))
    .onChange((isOpen: boolean) => {
      if (isOpen) {
        this.ctx.rnInstance.emitComponentEvent(this.tag, "drawerOpen", {})
      } else {
        this.ctx.rnInstance.emitComponentEvent(this.tag, "drawerClose", {})
      }
    })
    .showSideBar($$this.showSideBar)
  }
}


import { Descriptor } from '../../../RNOH/ts'
import type { ViewBaseProps, ViewRawProps } from '../RNViewBase/types'
import { ViewDescriptorWrapperBase, ViewPropsSelector } from '../ts'

export interface DrawerLayoutAndroidProps extends ViewBaseProps {}

export type DrawerPosition = "left" | "right";

export interface DrawerLayoutAndroidRawProps extends ViewRawProps {
  drawerWidth: number,
  drawerPosition: DrawerPosition
}

export interface DrawerLayoutAndroidState {}

export type DrawerLayoutAndroidDescriptor = Descriptor<"AndroidDrawerLayout", DrawerLayoutAndroidProps, DrawerLayoutAndroidState, DrawerLayoutAndroidRawProps>

export class DrawerLayoutAndroidDescriptorWrapper extends ViewDescriptorWrapperBase<string,
DrawerLayoutAndroidProps,
DrawerLayoutAndroidState,
DrawerLayoutAndroidRawProps> {
  public get drawerWidth(): number | undefined {
    return this.rawProps.drawerWidth;
  }

  public get drawerPosition(): DrawerPosition {
    return this.rawProps.drawerPosition;
  }
}


interface DrawerLayoutChildWrapperViewProps extends ViewBaseProps {
  postTouches: boolean
}

export type DrawerLayoutChildWrapperViewDescriptor = Descriptor<"DrawerLayoutChildWrapperView", DrawerLayoutChildWrapperViewProps>
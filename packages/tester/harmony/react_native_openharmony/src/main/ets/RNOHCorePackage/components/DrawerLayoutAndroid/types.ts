import { Descriptor } from '../../../RNOH/ts'
import type { ViewBaseProps } from '../RNViewBase/types'

export interface DrawerLayoutAndroidProps extends ViewBaseProps {
  drawerWidth: number,
}

interface DrawerLayoutChildWrapperViewProps extends ViewBaseProps {
  postTouches: boolean
}

export type DrawerLayoutChildWrapperViewDescriptor = Descriptor<"DrawerLayoutChildWrapperView", DrawerLayoutChildWrapperViewProps>

export type DrawerLayoutAndroidDescriptor = Descriptor<"AndroidDrawerLayout", DrawerLayoutAndroidProps>
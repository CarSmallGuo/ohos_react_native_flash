import type { Descriptor } from '../../../RNOH/DescriptorBase'
import type { ViewBaseProps } from '../RNViewBase/types'

export type TextDescriptor = Descriptor<"AndroidDrawerLayout", DrawerLayoutAndroidProps>

export interface DrawerLayoutAndroidProps extends ViewBaseProps {
  fontColor?: number,
  drawerWidth: number,
}


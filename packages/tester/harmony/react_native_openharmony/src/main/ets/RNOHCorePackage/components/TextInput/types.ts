import type { ColorSegments, Descriptor, Tag } from '../../../RNOH/DescriptorBase'
import type { ViewBaseProps } from '../RNViewBase/types'

export type AttributedFragment = {
  text?: string
  fontColor?: ColorSegments
  fontWeight?: number
  fontSize?: number
  fontStyle?: string
  textDecorationLine?: number
  textDecorationColor?: ColorSegments
  textTransform?: string
  lineHeight?: number
  backgroundColor?: ColorSegments
  letterSpacing?: number
  textShadowProps?: TextShadowProps
  parentShadowView?: {
    tag: Tag,
    layoutMetrics: {
      frame: {
        size: {
          width: number,
          height: number
        }
      }
    }
  }
}

export type TextDescriptor = Descriptor<"TextInput", TextInputProps, TextInputState>

export type TextShadowProps = {
  textShadowColor?: ColorSegments,
  textShadowOffset?: {
    width: number,
    height: number
  },
  textShadowRadius?: number,
}

export interface TextInputProps extends ViewBaseProps {
  fontColor?: ColorSegments
  fontSize?: number
  text?: string
  multiline?: boolean
  editable?: boolean
  caretHidden?: boolean
  selectionColor?: ColorSegments
  secureTextEntry?: boolean
  placeholder?: string
  placeholderTextColor?: ColorSegments
  returnKeyType?: string
  textAlign?: string
  autoFocus?: boolean
}

export type TextInputState = {
  fragments: AttributedFragment[]
}

export enum EllipsizeMode {
  Clip,
  Head,
  Tail,
  Middle,
}

export interface TextInputEvent {
  text: string,
  eventCount: number,
  selectionRange: {
    location: number,
    length: number,
  }
}
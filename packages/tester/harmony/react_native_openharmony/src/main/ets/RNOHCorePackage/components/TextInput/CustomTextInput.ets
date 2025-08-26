import {
  Descriptor,
  ViewBaseProps,
  RNViewBase,
  RNComponentContext,
  ColorSegments,
} from '@rnoh/react-native-openharmony';



import { convertColorSegmentsToString } from '../../../RNOH'

import {
  stringToFontStyle,
  getTextDecorationLine,
  stringToAlignment,
  stringToVerticalAlign,
  stringToTextTransform,
  getLetterSpacing,
  getMaxLines,
  ellipsizeModeToTextOverflow,
  getTextShadow,
  capitalizeTextIfNecessary
} from './conversions'


import { TextInputState, TextInputProps } from './types'

const DEFAULT_LINE_SPACING = 0.15;

export type CustomTextInputDescriptor = Descriptor<"CustomTextInput", TextInputProps, TextInputState>

@Component
export struct CustomTextInput {
  public static readonly NAME = "TextInput"
  public ctx!: RNComponentContext
  public tag: number = 0

  controller: RichEditorController = new RichEditorController();
  options: RichEditorOptions = { controller: this.controller };

  @State descriptor: CustomTextInputDescriptor = {} as CustomTextInputDescriptor
  private cleanUpCallbacks: (() => void)[] = []

  aboutToAppear() {
    this.descriptor = this.ctx.descriptorRegistry.getDescriptor<CustomTextInputDescriptor>(this.tag)
    this.cleanUpCallbacks.push(this.ctx.descriptorRegistry.subscribeToDescriptorChanges(this.tag,
      (newDescriptor) => {
        this.descriptor = (newDescriptor as CustomTextInputDescriptor)
      }
    ))
  }

  aboutToDisappear() {
    this.cleanUpCallbacks.forEach(cb => cb())
  }

  build() {
    Stack() {
      RNViewBase({ tag: this.tag, ctx: this.ctx }) {
        RichEditor(this.options)
          .onReady(() => {
            for (const fragment of this.descriptor.state.fragments) {
              this.controller.addTextSpan(capitalizeTextIfNecessary(fragment.text ?? "", fragment.textTransform ?? ""),
                {
                  style:
                  {
                    fontColor: convertColorSegmentsToString(fragment.fontColor),
                    fontWeight: fragment.fontWeight,
                    fontSize: fragment.fontSize,
                    fontStyle: stringToFontStyle(fragment.fontStyle),
                    decoration: {
                      type: getTextDecorationLine(fragment.textDecorationLine),
                      color: convertColorSegmentsToString(fragment.textDecorationColor)
                    },
                    lineHeight: fragment.lineHeight ?? (fragment.fontSize ?? 16) * DEFAULT_LINE_SPACING,
                    textBackgroundStyle: {color: convertColorSegmentsToString(fragment.backgroundColor)},
                    letterSpacing: getLetterSpacing(fragment.letterSpacing),
                    // text case???
                  },
                  paragraphStyle:
                  {
                    // textAlign:
                  }
                }
              )
            }
          })
          .width("100%")
          .height("100%")
          .maxLines(1)
          // .maxLength(this.descriptor.props.)
          // .backgroundColor
          // .padding(this.descriptor.pro)
          // .maxLines(getMaxLines(this.descriptor.props.))
          // .textshadow()
          // text overflow
          // text align
          // .align(stringToVerticalAlign(this.descriptor.props.textAlign))
          // .padding(this.descriptor.props.)
          // .copyOptions(this.descriptor.props.sec)
          //enabled
        }
      }
    }
  }

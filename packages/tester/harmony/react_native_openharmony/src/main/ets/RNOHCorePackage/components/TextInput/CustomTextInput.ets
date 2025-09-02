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
  applyTransformIfNecessary
} from './conversions'


import { TextInputState, TextInputProps, TextInputEvent } from './types'
import { LengthMetrics } from '@kit.ArkUI';

const DEFAULT_LINE_SPACING = 0.15;

export type CustomTextInputDescriptor = Descriptor<"CustomTextInput", TextInputProps, TextInputState>

@Component
export struct CustomTextInput {
  public static readonly NAME = "TextInput"
  public ctx!: RNComponentContext
  public tag: number = 0

  controller: RichEditorController = new RichEditorController();
  new_controller: RichEditorStyledStringController = new RichEditorStyledStringController();
  options: RichEditorStyledStringOptions = { controller: this.new_controller };
  styledString: MutableStyledString = new MutableStyledString("");



  @State descriptor: CustomTextInputDescriptor = {} as CustomTextInputDescriptor
  private cleanUpCallbacks: (() => void)[] = []

  private wasAlreadyRendered: boolean = false;

  handleChangeEvent(value: string) {
    // this.new_control
    // this.value = value
    // this.ctx.rnInstanceManager.emitComponentEvent(this.descriptor.tag, RNOHEventEmitRequestHandlerName.TextInputChange, value)
  }

  createTextInputEvent(): TextInputEvent {
    const event: TextInputEvent = {
      text: "",
      eventCount: 0,
      selectionRange: {
        location: 0,
        length: 0,
      }
    };
    return event;
  }

  aboutToAppear() {
    this.descriptor = this.ctx.descriptorRegistry.getDescriptor<CustomTextInputDescriptor>(this.tag)
    this.cleanUpCallbacks.push(this.ctx.descriptorRegistry.subscribeToDescriptorChanges(this.tag,
      (newDescriptor) => {
        this.descriptor = (newDescriptor as CustomTextInputDescriptor)

        this.styledString = new MutableStyledString("")
        for (const fragment of this.descriptor.state.fragments) {
          this.styledString.appendStyledString(new MutableStyledString(applyTransformIfNecessary(fragment.text, fragment.textTransform), [
            {
              styledKey: StyledStringKey.FONT,
              styledValue: new TextStyle({
                fontColor: convertColorSegmentsToString(fragment.fontColor),
                fontSize: new LengthMetrics(fragment.fontSize),
                fontStyle: stringToFontStyle(fragment.fontStyle),
                fontWeight: fragment.fontWeight,
              })
            },
            {
              styledKey: StyledStringKey.LINE_HEIGHT,
              styledValue: new LineHeightStyle(new LengthMetrics(fragment.lineHeight))
            },
            {
              styledKey: StyledStringKey.DECORATION,
              styledValue: new DecorationStyle({type: getTextDecorationLine(fragment.textDecorationLine)})
            },
            {
              styledKey: StyledStringKey.LETTER_SPACING,
              styledValue: new LetterSpacingStyle(new LengthMetrics(fragment.letterSpacing))
            },
            {
              styledKey: StyledStringKey.TEXT_SHADOW,
              styledValue: new TextShadowStyle(
                {
                  color: convertColorSegmentsToString(fragment.textShadowProps?.textShadowColor),
                  radius: fragment.textShadowProps?.textShadowRadius,
                  offsetX: fragment.textShadowProps?.textShadowOffset?.width,
                  offsetY: fragment.textShadowProps?.textShadowOffset?.height,
                })
            },
            ]));

          this.styledString.setStyle(
            {
              start: 0,
              length: this.styledString.length,
              styledKey: StyledStringKey.PARAGRAPH_STYLE,
              styledValue: new ParagraphStyle({textAlign: stringToAlignment(this.descriptor.props.textAlign)})
            })
        }
        this.new_controller.setStyledString(this.styledString)
      }
    ))
  }

  onSubmitEditing(): void {
    console.log("[MYLOG] on sumbit here...");
    this.ctx.rnInstance.emitComponentEvent(this.descriptor.tag, "onSubmitEditing", this.createTextInputEvent());
  }

  // autofocus
  maybeFocusOnAppear(): void {
    if (this.descriptor.props.autoFocus && !this.wasAlreadyRendered) {
      focusControl.requestFocus(`TextInput@${this.tag}`);
    }
    this.wasAlreadyRendered = true
  }

  aboutToDisappear() {
    this.cleanUpCallbacks.forEach(cb => cb())
  }

  build() {
    Stack() {
      RNViewBase({ tag: this.tag, ctx: this.ctx }) {
        RichEditor(this.options)
          .id(`TextInput@${this.tag}`)
          .width("100%")
          .height("100%")
          .enabled(this.descriptor.props.editable)
          .defaultFocus(true)
          .placeholder(this.descriptor.props.placeholder)
          .onAppear(() => this.maybeFocusOnAppear())
          .onSubmit(() => this.onSubmitEditing())
          // .maxLength(this.descriptor.props.)
          // .focusable(this.descripto)
          // .selection
          // .aboutToIMEInput()
          // .style
          // .enterKeyType()
          // .bindSelectionMenu()
          // .maxLength()
          // .menu
        }
      }
    }
  }

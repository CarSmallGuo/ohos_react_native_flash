import {
  Descriptor,
  ViewBaseProps,
  RNViewBase,
  RNComponentContext,
  ColorSegments,
} from '@rnoh/react-native-openharmony';

import {TextInputState, TextInputProps} from './types'

export type CustomTextInputDescriptor = Descriptor<"CustomTextInput", TextInputProps, TextInputState>

@Component
export struct CustomTextInput {
  public static readonly NAME = "TextInput"
  public ctx!: RNComponentContext
  public tag: number = 0


  mutableStyledString: MutableStyledString = new MutableStyledString("");

  controller: RichEditorStyledStringController = new RichEditorStyledStringController();
  options: RichEditorStyledStringOptions = {controller: this.controller};

  @State descriptor: CustomTextInputDescriptor = {} as CustomTextInputDescriptor
  private cleanUpCallbacks: (() => void)[] = []

  aboutToAppear() {
    this.descriptor = this.ctx.descriptorRegistry.getDescriptor<CustomTextInputDescriptor>(this.tag)
    this.cleanUpCallbacks.push(this.ctx.descriptorRegistry.subscribeToDescriptorChanges(this.tag,
      (newDescriptor) => {
        this.descriptor = (newDescriptor as CustomTextInputDescriptor)
        for (const fragment of this.descriptor.state.fragments) {
          this.mutableStyledString.appendStyledString(new StyledString(fragment.text, [
            {
              styledKey: StyledStringKey.FONT,
              styledValue: new TextStyle({ fontColor: Color.Red})
            }
          ]));
        }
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
          .width("100%")
          .height("100%")
          .onReady(() => {
           this.controller.setStyledString(this.mutableStyledString);
         })

      }
    }
  }
}

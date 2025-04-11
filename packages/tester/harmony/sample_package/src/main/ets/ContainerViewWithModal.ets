import {
  Descriptor,
  ViewBaseProps,
  RNViewBase,
  RNComponentContext,
} from '@rnoh/react-native-openharmony';

interface ContainerViewWithModalProps extends ViewBaseProps {}

export type ContainerViewWithModalDescriptor = Descriptor<"ContainerViewWithModal", ContainerViewWithModalProps>

@Component
export struct ContainerViewWithModal {
  public static readonly NAME = "ContainerViewWithModal"
  public ctx!: RNComponentContext
  public tag: number = 0

  @State descriptor: ContainerViewWithModalDescriptor = {} as ContainerViewWithModalDescriptor
  private cleanUpCallbacks: (() => void)[] = []

  aboutToAppear() {
    this.descriptor = this.ctx.descriptorRegistry.getDescriptor<ContainerViewWithModalDescriptor>(this.tag)
    this.cleanUpCallbacks.push(this.ctx.descriptorRegistry.subscribeToDescriptorChanges(this.tag,
      (newDescriptor) => {
        this.descriptor = (newDescriptor as ContainerViewWithModalDescriptor)
      }
    ))
  }

  aboutToDisappear() {
    this.cleanUpCallbacks.forEach(cb => cb())
  }

  @Builder
  myBuilder() {
    Column(){
      ContentSlot(this.ctx.getContentForTag(this.tag))
    }
    .width('100%')
    .height('100%')
    .onTouch((event: TouchEvent) => {this.ctx.rnInstance.postTouchEventMessageToCpp(this.tag, event)})
  }

  build() {
    RNViewBase({ tag: this.tag, ctx: this.ctx }) {
      Stack(){}.bindSheet(true, this.myBuilder())
    }
  }
}

import {
  RNViewBase, RNComponentContext, ComponentBuilderContext,
} from '@rnoh/react-native-openharmony';
import { DrawerLayoutChildWrapperViewDescriptor } from './types';


@Builder
export function buildDrawerLayoutChildWrapperView(ctx: ComponentBuilderContext) {
  DrawerLayoutChildWrapperView({
    ctx: ctx.rnComponentContext,
    tag: ctx.tag,
  })
}

@Component
export struct DrawerLayoutChildWrapperView {
  public static readonly NAME = "DrawerLayoutChildWrapperView"
  public ctx!: RNComponentContext
  public tag: number = 0
  @State descriptor: DrawerLayoutChildWrapperViewDescriptor = {} as DrawerLayoutChildWrapperViewDescriptor
  private cleanUpCallbacks: (() => void)[] = []

  aboutToAppear() {
    this.descriptor = this.ctx.descriptorRegistry.getDescriptor<DrawerLayoutChildWrapperViewDescriptor>(this.tag)
    this.cleanUpCallbacks.push(this.ctx.descriptorRegistry.subscribeToDescriptorChanges(this.tag,
      (newDescriptor) => {
        this.descriptor = (newDescriptor as DrawerLayoutChildWrapperViewDescriptor)
      }
    ))
  }

  aboutToDisappear() {
    this.cleanUpCallbacks.forEach(cb => cb())
  }

  build() {
    Column() {
      RNViewBase({ tag: this.tag, ctx: this.ctx }) {
        ContentSlot(this.ctx.getContentForTag(this.tag))
      }
    }
    .width('100%')
    .height('100%')
    .onTouch((event: TouchEvent) => {
      if (this.descriptor.props.postTouches) {
        this.ctx.rnInstance.postTouchEventMessageToCpp(this.tag, event)
      }
    })
  }
}

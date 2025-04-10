import {
  RNComponentContext
} from '@rnoh/react-native-openharmony';

@Component
export struct RNSheet {
  public ctx!: RNComponentContext
  public tagForComponentHandlingTouches!: number
  @BuilderParam renderChildren!: () => void

  @Builder
  myBuilder() {
    Column() {
      this.renderChildren()
    }
    .onTouch((event) => {
      this.ctx.rnInstance.postMessageToCpp("RNOH::ARKTS_TOUCH_EVENT", {
        tag: this.tagForComponentHandlingTouches,
        touchEvent: event
      })
    })
  }

  build() {
    Stack() {}
    .bindSheet(true,
      this.myBuilder())
  }
}

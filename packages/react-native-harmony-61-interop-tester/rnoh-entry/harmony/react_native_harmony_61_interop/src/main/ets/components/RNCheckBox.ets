import { RNComponentContext, RNViewBase } from "@rnoh/react-native-openharmony"
import { RNCCheckbox } from "../generated/components/RNCCheckbox"

@Component
export struct RNCheckBox {
  public static NAME: string = RNCCheckbox.NAME;
  @Require public ctx!: RNComponentContext
  @Require public tag: number = 0

  build() {
    RNViewBase({ ctx: this.ctx, tag: this.tag }) {
      Text("Not implemented")
    }
  }
}

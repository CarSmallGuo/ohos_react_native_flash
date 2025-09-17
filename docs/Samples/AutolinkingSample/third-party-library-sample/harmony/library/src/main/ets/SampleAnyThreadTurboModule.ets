import { AnyThreadTurboModule } from "@rnoh/react-native-openharmony";
import { TM } from "./generated/ts"

export class SampleAnyThreadTurboModule extends AnyThreadTurboModule implements TM.SampleAnyThreadTurboModule.Spec {
  public static readonly NAME = TM.SampleAnyThreadTurboModule.NAME;

  power(a: number, b: number): Promise<number> {
    this.ctx.logger.info("AutoLinkSample.AnyThreadTurboModule.power");
    return new Promise(resolve => {
      setTimeout(() => resolve(Math.pow(a, b)), 3000)
    })
  }
}
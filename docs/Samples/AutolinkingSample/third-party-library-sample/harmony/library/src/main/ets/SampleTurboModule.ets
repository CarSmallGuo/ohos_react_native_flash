import { EtsUITurboModule } from '@rnoh/react-native-openharmony/ets';
import { TM } from "./generated/ts"

export class SampleTurboModule extends EtsUITurboModule implements TM.SampleTurboModule.Spec {
  public static readonly NAME = TM.SampleTurboModule.NAME;

  add(a: number, b: number): number {
    this.ctx.logger.info("AutoLinkSample.SampleTurboModule.add");
    return a + b;
  }
}
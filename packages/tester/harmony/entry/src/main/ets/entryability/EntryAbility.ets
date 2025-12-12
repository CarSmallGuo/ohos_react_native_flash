import {RNAbility,RNInstancesCoordinator} from '@rnoh/react-native-openharmony';
import type { RNInstanceError } from '@rnoh/react-native-openharmony';

export function reportRNOHError(err: RNInstanceError) {
  console.log('RNInstanceError from instance', err.getExtraData(), err.getMessage());
}

export default class EntryAbility extends RNAbility {
  override getPagePath() {
    return 'pages/Index';
  }

  override getRNOHWorkerScriptUrl() {
    return "entry/ets/workers/RNOHWorker.ets"
  }

  protected override getRNInstanceErrorHandler(): ((err: RNInstanceError) => void) | undefined {
    return (err: RNInstanceError) => {
      console.log(
        'hhd RNInstanceError from instance',
        err.getMessage?.(),
        JSON.stringify(err.getStack())
      );
    };
  }

}
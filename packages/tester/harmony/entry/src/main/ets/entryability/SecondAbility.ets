import {RNAbility} from '@rnoh/react-native-openharmony';

export default class SecondAbility extends RNAbility {
  override getPagePath() {
    return 'pages/Index2';
  }

  override getRNOHWorkerScriptUrl() {
    return "entry/ets/workers/RNOHWorker.ets"
  }

  override onShouldDisableCleaningRNInstances() {
    return true;
  }
}

import { AbilityConstant, Want } from '@kit.AbilityKit';
import { window } from '@kit.ArkUI';
import dataPreferences from '@ohos.data.preferences'
import { RNAbility } from '@rnoh/react-native-openharmony/src/main/ets/RNOH/RNAbility';

export let preferences: dataPreferences.Preferences | null = null

export default class EntryAbility extends RNAbility {
  protected getPagePath(): string {
    return 'pages/NativePageA';
  }

  onCreate(want: Want): void {
    super.onCreate(want);
  }

  onWindowStageCreate(windowStage: window.WindowStage) {
    super.onWindowStageCreate(windowStage)
    try {
      let options: dataPreferences.Options = {
        name: 'test'
      };
      preferences = dataPreferences.getPreferencesSync(this.context, options)
    } catch (err) {
      console.error('Failed to get preferences')
    }

    AppStorage.setOrCreate('RNAbility', this);
  }

  onMemoryLevel(level: AbilityConstant.MemoryLevel): void {
    super.onMemoryLevel(level);
  }

  onForeground(): void {
    super.onForeground();
  }

  onBackground(): void {
    super.onBackground();
  }
}
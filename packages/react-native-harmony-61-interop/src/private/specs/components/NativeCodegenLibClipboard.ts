import type { TurboModule } from '@rnoh/react-native-openharmony/ts';
import { TurboModuleRegistry } from '@rnoh/react-native-openharmony/ts';

export interface Spec extends TurboModule {
  getString(): Promise<string>;
  getStrings(): Promise<string[]>;
  setString(content: string): void;
  hasString(): Promise<boolean>;
  hasNumber(): Promise<boolean>;
  getImagePNG(): Promise<string>;
  getImageJPG(): Promise<string>;
  setImage(content: string): void;
  hasImage(): Promise<boolean>;
  hasURL(): Promise<boolean>;
  hasWebURL(): Promise<boolean>;
  requestPermission(): Promise<boolean>;
  setStrings(content: string[]): void;
}

export default TurboModuleRegistry.getEnforcing<Spec>(
  'RNCClipboardTurboModule',
);
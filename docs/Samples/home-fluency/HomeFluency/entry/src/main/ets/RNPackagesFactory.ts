import { RNPackageContext, RNPackage } from '@rnoh/react-native-openharmony/ts';
import { RNCVideoPackage } from '@react-native-oh-tpl/react-native-video/ts';
import { GestureHandlerPackage } from 'rnoh-gesture-handler/ts';
import { SafeAreaViewPackage } from '@react-native-oh-tpl/react-native-safe-area-context/ts';

export function createRNPackages(ctx: RNPackageContext): RNPackage[] {
  return [new RNCVideoPackage(ctx), new GestureHandlerPackage(ctx), new SafeAreaViewPackage(ctx)];
}

import { RNPackageContext, RNPackage } from '@rnoh/react-native-openharmony/ts';
import NavigationTurboModulePackage from '../TurboModule/NavigationTurboModulePackage'

export function createRNPackages(ctx: RNPackageContext): RNPackage[] {
  return [
    new NavigationTurboModulePackage(ctx)
  ];
}

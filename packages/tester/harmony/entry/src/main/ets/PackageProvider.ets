import type { RNPackageContext, RNOHPackage, RNPackage } from '@rnoh/react-native-openharmony';
import { createRNOHPackages as createRNOHPackagesAutolinking } from "./RNOHPackagesFactory"
import SamplePackage from '@rnoh/react-native-harmony-sample-package/src/main/ets/SamplePackage';
import { SvgPackage } from '@react-native-oh-tpl/react-native-svg/ts';

export function getRNOHPackages(ctx: RNPackageContext): (RNOHPackage | RNPackage)[] {
  return [
    ...createRNOHPackagesAutolinking(ctx),
    new SamplePackage(ctx), // comment this line out when testing SamplePackage autolinking
    new SvgPackage(ctx),
  ]
}

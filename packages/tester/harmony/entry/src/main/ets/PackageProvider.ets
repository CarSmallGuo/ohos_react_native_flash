import type { RNPackageContext, RNPackage } from '@rnoh/react-native-openharmony';
import { createRNOHPackages as createRNOHPackagesAutolinking } from "./RNOHPackagesFactory"
import SamplePackage from '@rnoh/react-native-harmony-sample-package/src/main/ets/SamplePackage';
import { RNHttpBridgePackage } from "@react-native-oh-tpl/react-native-http-bridge/ts";
import { FsPackage } from '@react-native-oh-tpl/react-native-fs/ts';

export function getRNOHPackages(ctx: RNPackageContext): RNPackage[] {
  return [
    ...createRNOHPackagesAutolinking(ctx),
    new SamplePackage(ctx), // comment this line out when testing SamplePackage autolinking
    new RNHttpBridgePackage(ctx),
    new FsPackage(ctx)
  ]
}

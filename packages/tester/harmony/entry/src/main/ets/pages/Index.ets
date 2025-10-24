import {
  AnyJSBundleProvider,
  ComponentBuilderContext,
  FileJSBundleProvider,
  MetroJSBundleProvider,
  ResourceJSBundleProvider,
  RNApp,
  RNOHErrorDialog,
  RNOHLogger,
  TraceJSBundleProviderDecorator,
  RNOHCoreContext
} from '@rnoh/react-native-openharmony';
import { getRNOHPackages } from '../PackageProvider';
// import { RNCSlider, SLIDER_TYPE } from "@react-native-oh-tpl/slider"
// import { RNCVideo, RNC_VIDEO_TYPE } from "@react-native-oh-tpl/react-native-video"
// import { RTNPdfView, PDF_VIEW_TYPE } from '@react-native-ohos/react-native-pdf';
import { abilityAccessCtrl, Permissions, bundleManager, common } from '@kit.AbilityKit';
import { BusinessError } from '@kit.BasicServicesKit';
import { router } from '@kit.ArkUI';

// 使用UIExtensionAbility：将common.UIAbilityContext 替换为common.UIExtensionContext
function reqPermissionsFromUser(permissions: Array<Permissions>, context: common.UIAbilityContext): void {
  let atManager: abilityAccessCtrl.AtManager = abilityAccessCtrl.createAtManager();
  // requestPermissionsFromUser会判断权限的授权状态来决定是否唤起弹窗
  atManager.requestPermissionsFromUser(context, permissions).then((data) => {
    let grantStatus: Array<number> = data.authResults;
    let length: number = grantStatus.length;
    for (let i = 0; i < length; i++) {
      if (grantStatus[i] === 0) {
        // 用户授权，可以继续访问目标操作
      } else {
        // 用户拒绝授权，提示用户必须授权才能访问当前页面的功能，并引导用户到系统设置中打开相应的权限
        return;
      }
    }
    // 授权成功
  }).catch((err: BusinessError) => {
    console.error(`Failed to request permissions from user. Code is ${err.code}, message is ${err.message}`);
  })
}

async function checkAccessToken(permission: Permissions): Promise<abilityAccessCtrl.GrantStatus> {
  let atManager: abilityAccessCtrl.AtManager = abilityAccessCtrl.createAtManager();
  let grantStatus: abilityAccessCtrl.GrantStatus = abilityAccessCtrl.GrantStatus.PERMISSION_DENIED;

  // 获取应用程序的accessTokenID
  let tokenId: number = 0;
  try {
    let bundleInfo: bundleManager.BundleInfo =
      await bundleManager.getBundleInfoForSelf(bundleManager.BundleFlag.GET_BUNDLE_INFO_WITH_APPLICATION);
    let appInfo: bundleManager.ApplicationInfo = bundleInfo.appInfo;
    tokenId = appInfo.accessTokenId;
  } catch (error) {
    const err: BusinessError = error as BusinessError;
    console.error(`Failed to get bundle info for self. Code is ${err.code}, message is ${err.message}`);
  }

  // 校验应用是否被授予权限
  try {
    grantStatus = await atManager.checkAccessToken(tokenId, permission);
  } catch (error) {
    const err: BusinessError = error as BusinessError;
    console.error(`Failed to check access token. Code is ${err.code}, message is ${err.message}`);
  }

  return grantStatus;
}

const permissions: Array<Permissions> = [
  'ohos.permission.ACCESS_BLUETOOTH',
  'ohos.permission.APPROXIMATELY_LOCATION',
  'ohos.permission.LOCATION',
  'ohos.permission.FILE_ACCESS_PERSIST',
];
@Builder
export function buildCustomRNComponent(ctx: ComponentBuilderContext) {
   // if (ctx.componentName === SLIDER_TYPE) {
   //    RNCSlider({
   //      ctx: ctx.rnComponentContext,
   //      tag: ctx.tag,
   //    })
   // }
   // if (ctx.componentName === RNC_VIDEO_TYPE) {
   //     RNCVideo({
   //       ctx: ctx.rnComponentContext,
   //       tag: ctx.tag
   //     })
   // }
   //  if (ctx.componentName === PDF_VIEW_TYPE) {
   //    RTNPdfView({
   //      ctx: ctx.rnComponentContext,
   //      tag: ctx.tag,
   //    })
   //   }
}

const wrappedCustomRNComponentBuilder = wrapBuilder(buildCustomRNComponent)

@Entry
@Component
struct Index {
  @StorageLink('RNOHCoreContext') private rnohCoreContext: RNOHCoreContext | undefined = undefined
  @State shouldShow: boolean = false
  private logger!: RNOHLogger

  async aboutToAppear() {
    console.log("DEBUG");
    this.logger = this.rnohCoreContext!.logger.clone("Index")
    const stopTracing = this.logger.clone("aboutToAppear").startTracing();

    this.shouldShow = true
    stopTracing();
    // const context: common.UIAbilityContext = getContext(this) as common.UIAbilityContext;
    // let grantStatus1: abilityAccessCtrl.GrantStatus = await checkAccessToken(permissions[0]);
    // let grantStatus2: abilityAccessCtrl.GrantStatus = await checkAccessToken(permissions[1]);
    // let grantStatus3: abilityAccessCtrl.GrantStatus = await checkAccessToken(permissions[2]);
    // let grantStatus4: abilityAccessCtrl.GrantStatus = await checkAccessToken(permissions[3]);
    // if (grantStatus1 === abilityAccessCtrl.GrantStatus.PERMISSION_GRANTED &&
    //   grantStatus2 === abilityAccessCtrl.GrantStatus.PERMISSION_GRANTED &&
    //   grantStatus3 === abilityAccessCtrl.GrantStatus.PERMISSION_GRANTED &&
    //   grantStatus4 === abilityAccessCtrl.GrantStatus.PERMISSION_GRANTED
    // ) {
    //   // 已经授权，可以继续访问目标操作
    // } else {
    //   // 申请权限
    //   reqPermissionsFromUser(permissions, context);
    // }
  }

  onBackPress(): boolean | undefined {
    // NOTE: this is required since `Ability`'s `onBackPressed` function always
    // terminates or puts the app in the background, but we want Ark to ignore it completely
    // when handled by RN
    this.rnohCoreContext!.dispatchBackPress()
    return true
  }

  build() {
    Column() {
      if (this.rnohCoreContext && this.shouldShow) {
        if (this.rnohCoreContext?.isDebugModeEnabled) {
          RNOHErrorDialog({ ctx: this.rnohCoreContext })
        }
        Button('Go to RNHsp Page')
          .margin(50)
          .onClick(()=>{
            router.pushUrl({url:'pages/HSPRNPageWrapper'})
          })
        RNApp({
          rnInstanceConfig: {
            createRNPackages: getRNOHPackages,
            enableNDKTextMeasuring: true, // 该项必须为true，用于开启NDK文本测算
            enableBackgroundExecutor: false,
            enableCAPIArchitecture: true, // 该项必须为true，用于开启CAPI
            arkTsComponentNames: [],
            fontResourceByFontFamily: {
              // 'antoutline': $rawfile("fonts/antoutline.ttf"),
              // "antfill": $rawfile('fonts/antfill.ttf'),
            }
          },
          initialProps: { "foo": "bar" } as Record<string, string>,
          appKey: "app_name",
          wrappedCustomRNComponentBuilder: wrappedCustomRNComponentBuilder,
          onSetUp: (rnInstance) => {
            rnInstance.enableFeatureFlag("ENABLE_RN_INSTANCE_CLEAN_UP")
          },
          jsBundleProvider: new TraceJSBundleProviderDecorator(
            new AnyJSBundleProvider([
              MetroJSBundleProvider.fromServerIp("localhost", 8081),
              new MetroJSBundleProvider(),
              // NOTE: to load the bundle from file, place it in
              // `/data/app/el2/100/base/com.rnoh.tester/files/bundle.harmony.js`
              // on your device. The path mismatch is due to app sandboxing on OpenHarmony
              new FileJSBundleProvider('/data/storage/el2/base/files/bundle.harmony.js'),
              new ResourceJSBundleProvider(this.rnohCoreContext.uiAbilityContext.resourceManager, 'hermes_bundle.hbc'),
              new ResourceJSBundleProvider(this.rnohCoreContext.uiAbilityContext.resourceManager, 'bundle.harmony.js')
            ]),
            this.rnohCoreContext.logger),
        })
      }
    }
    .height('100%')
    .width('100%')
  }
}
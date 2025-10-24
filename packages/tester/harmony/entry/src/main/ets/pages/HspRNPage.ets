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
  RNOHCoreContext,
  RNInstancesCoordinator,
  StandardRNOHLogger,
} from '@rnoh/react-native-openharmony';
import { getRNOHPackages } from '../PackageProvider';
import common from '@ohos.app.ability.common';
import { HttpClient, DefaultHttpClient } from "@rnoh/react-native-openharmony/src/main/ets/HttpClient"
import { router } from '@kit.ArkUI';
@Builder
export function buildCustomRNComponent(ctx: ComponentBuilderContext) {

}

const wrappedCustomRNComponentBuilder = wrapBuilder(buildCustomRNComponent)
@Entry
@Component
export struct HspRNPage {
  // @StorageLink('RNOHCoreContext') private rnohCoreContext: RNOHCoreContext | undefined = undefined
  private rnohCoreContext: RNOHCoreContext | undefined = undefined
  @State shouldShow: boolean = false
  private rnInstancesCoordinator!: RNInstancesCoordinator
  private logger!: RNOHLogger
  private context!: common.UIAbilityContext

  aboutToAppear() {
    this.initContext();
    this.logger = this.rnohCoreContext!.logger.clone("HspRNPage")
    const stopTracing = this.logger.clone("aboutToAppear").startTracing();
    this.shouldShow = true
    stopTracing();
  }

  initContext() {
    console.log("zkc initContext");
    this.context = getContext() as common.UIAbilityContext;
    this.logger = this.createLogger().clone("initContext")
    this.rnInstancesCoordinator = RNInstancesCoordinator.create({
      fontSizeScale: this.context.config.fontSizeScale,
      logger: this.createLogger(),
      uiAbilityContext: this.context,
      defaultBackPressHandler: () => {
        this.defaultBackPressHandler()
      },
    }, {
      disableCleaningRNInstances: false,
      onGetPackagerClientConfig: (buildMode) => buildMode === "DEBUG" ? {
        host: "localhost",
        port: 8081
      } : undefined,
      defaultHttpClient: this.onCreateDefaultHttpClient()
    })
    this.rnohCoreContext = this.rnInstancesCoordinator.getRNOHCoreContext();
    AppStorage.setOrCreate('RNOHCoreContext', this.rnohCoreContext)
  }

  protected defaultBackPressHandler() {
    this.context.terminateSelf()
  }

  protected onCreateDefaultHttpClient(): undefined | HttpClient {
    return new DefaultHttpClient({ logger: this.logger });
  }

  protected createLogger(): RNOHLogger {
    return new StandardRNOHLogger();
  }
  onBackPress(): boolean | undefined {
    // NOTE: this is required since `Ability`'s `onBackPressed` function always
    // terminates or puts the app in the background, but we want Ark to ignore it completely
    // when handled by RN
    this.rnohCoreContext!.dispatchBackPress()
    return true;
  }


  build() {
    Column() {
      if (this.rnohCoreContext && this.shouldShow) {
        if (this.rnohCoreContext?.isDebugModeEnabled) {
          RNOHErrorDialog({ ctx: this.rnohCoreContext })
        }
        Button('back to RN Page')
          .margin(50)
          .onClick(()=>{
            router.back()
          })
        RNApp({
          rnInstanceConfig: {
            createRNPackages: getRNOHPackages,
            enableNDKTextMeasuring: true, // 该项必须为true，用于开启NDK文本测算
            enableBackgroundExecutor: false,
            enableCAPIArchitecture: true, // 该项必须为true，用于开启CAPI
            arkTsComponentNames: [],
            fontResourceByFontFamily: {
            }
          },
          initialProps: { "foo": "bar" } as Record<string, string>,
          appKey: "AwesomeProject4",
          wrappedCustomRNComponentBuilder: wrappedCustomRNComponentBuilder,
          onSetUp: undefined,
          jsBundleProvider: new TraceJSBundleProviderDecorator(
            new AnyJSBundleProvider([
              new MetroJSBundleProvider(),
              // NOTE: to load the bundle from file, place it in
              // `/data/app/el2/100/base/com.rnoh.tester/files/bundle.harmony.js`
              // on your device. The path mismatch is due to app sandboxing on OpenHarmony
              new ResourceJSBundleProvider(this.rnohCoreContext.uiAbilityContext.resourceManager, 'bundle.harmony.js'),
              new ResourceJSBundleProvider(this.rnohCoreContext.uiAbilityContext.resourceManager, 'hermes_bundle.hbc'),
              new ResourceJSBundleProvider(this.rnohCoreContext.uiAbilityContext.resourceManager, 'other.bundle.harmony.js')
            ]),
            this.rnohCoreContext.logger),
        })
      }
    }
    .height('100%')
    .width('100%')
  }
}
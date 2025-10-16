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
  JSVM_INIT_OPTIONS_PRESET,
  StandardRNOHLogger,
  RNInstancesCoordinator
} from '@rnoh/react-native-openharmony';
import { GeneratedSampleView } from '@rnoh/react-native-harmony-sample-package';
import { getRNOHPackages } from '../PackageProvider';
import { HttpClient, DefaultHttpClient } from "@rnoh/react-native-openharmony/src/main/ets/HttpClient"
import common from '@ohos.app.ability.common';


@Builder
export function buildCustomRNComponent(ctx: ComponentBuilderContext) {
  /**
   * NOTE: This approach of registering components is no longer recommended.
   * Libraries are expected to use RNOHPackage.ets and register components there.
   * If a library doesn't use RNOHPackage, then this approach needs to be used.
   */
  if (ctx.componentName === GeneratedSampleView.NAME) {
    GeneratedSampleView({
      ctx: ctx.rnComponentContext,
      tag: ctx.tag
    })
  }

}

const wrappedCustomRNComponentBuilder = wrapBuilder(buildCustomRNComponent)

@Entry
@Component
struct Index {
  @StorageLink('RNOHCoreContext') private rnohCoreContext: RNOHCoreContext | undefined = undefined
  @State shouldShow: boolean = false
  private logger!: RNOHLogger

  private rnInstancesCoordinator!: RNInstancesCoordinator
  private context!: common.UIAbilityContext

  // initContext() {
  //   console.log("zkc initContext");
  //   this.context = getContext() as common.UIAbilityContext;
  //   this.logger = this.createLogger().clone("initContext")
  //   this.rnInstancesCoordinator = RNInstancesCoordinator.create({
  //     fontSizeScale: this.context.config.fontSizeScale,
  //     logger: this.createLogger(),
  //     uiAbilityContext: this.context,
  //     defaultBackPressHandler: () => {
  //       this.defaultBackPressHandler()
  //     },
  //   }, {
  //     disableCleaningRNInstances: false,
  //     onGetPackagerClientConfig: (buildMode) => buildMode === "DEBUG" ? {
  //       host: "localhost",
  //       port: 8081
  //     } : undefined,
  //     defaultHttpClient: this.onCreateDefaultHttpClient()
  //   })
  //   this.rnohCoreContext = this.rnInstancesCoordinator.getRNOHCoreContext();
  //   AppStorage.setOrCreate('RNOHCoreContext', this.rnohCoreContext)
  // }

  protected defaultBackPressHandler() {
    this.context.terminateSelf()
  }

  protected createLogger(): RNOHLogger {
    return new StandardRNOHLogger();
  }
  protected onCreateDefaultHttpClient(): undefined | HttpClient {
    return new DefaultHttpClient({ logger: this.logger });
  }

  aboutToAppear() {
    this.logger = this.rnohCoreContext!.logger.clone("Index")
    const stopTracing = this.logger.clone("aboutToAppear").startTracing()
    this.shouldShow = true
    stopTracing()
  }

  onBackPress(): boolean | undefined {
    // NOTE: this is required since `Ability`'s `onBackPressed` function always
    // terminates or puts the app in the background, but we want Ark to ignore it completely
    // when handled by RN
    this.rnohCoreContext!.dispatchBackPress()
    return true
  }

  startFirstAbility() {
    this.rnohCoreContext!.uiAbilityContext.startAbility({
      bundleName: 'com.rnoh.tester',
      abilityName: 'EntryAbility'
    });
  }

  build() {
    Column() {
      if (this.rnohCoreContext && this.shouldShow) {
        if (this.rnohCoreContext?.isDebugModeEnabled) {
          RNOHErrorDialog({ ctx: this.rnohCoreContext })
        }
        Button('Go to RNHsp Page')
          .margin(50)
          .onClick(()=>this.startFirstAbility())
        RNApp({
          rnInstanceConfig: {
            name: "app_name",
            createRNPackages: getRNOHPackages,
            fontResourceByFontFamily: {
              // NOTE: you can provide fonts in `RNInstanceConfig` ahead of time, when creating the RN application
              "StintUltraCondensed-Regular": $rawfile('fonts/StintUltraCondensed-Regular.ttf'),
            },
            enableDebugger: this.rnohCoreContext?.isDebugModeEnabled,
          },
          initialProps: { "foo": "bar" },
          appKey: "app_name",
          wrappedCustomRNComponentBuilder: wrappedCustomRNComponentBuilder,
          onSetUp: (rnInstance) => {
            // NOTE: you can provide fonts dynamically at runtime by calling `RNInstance.registerFont`
            rnInstance.registerFont('Pacifico-Regular', $rawfile("fonts/Pacifico-Regular.ttf"))
            // rnInstance.registerFont('Pacifico-Regular', "/data/storage/el2/base/files/Pacifico-Regular.ttf");
          },
          jsBundleProvider: new TraceJSBundleProviderDecorator(
            new AnyJSBundleProvider([
              MetroJSBundleProvider.fromServerIp("localhost", 8081), // used during E2E testing
              new MetroJSBundleProvider(),
              /**
               * NOTE: to load the bundle from file, place it in
               * `/data/app/el2/100/base/com.rnoh.tester/files/bundle.harmony.js`
               * on your device. The path mismatch is due to app sandboxing on HarmonyOS
               */
              // new FileJSBundleProvider('/data/storage/el2/base/files/bundle.harmony.js'),
              /**
               * NOTE: The HBC format is recommended in a production environment. HBC is optimized pre-compiled bytecode.
               */
              // new ResourceJSBundleProvider(this.rnohCoreContext.uiAbilityContext.resourceManager, 'hermes_bundle.hbc'),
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

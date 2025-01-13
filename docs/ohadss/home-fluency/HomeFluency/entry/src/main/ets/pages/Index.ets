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
} from '@rnoh/react-native-openharmony'
// import { SampleView, PropsDisplayer, GeneratedSampleView } from 'rnoh-sample-package'
import font from '@ohos.font';
import { createRNPackages } from '../RNPackagesFactory'
import { RNCVideo, RNC_VIDEO_TYPE } from '@react-native-oh-tpl/react-native-video'
import { RNGestureHandlerButton, RNGestureHandlerModule, RNGestureHandlerRootView } from 'rnoh-gesture-handler';
import { LottieAnimationView, LOTTIE_TYPE } from '@react-native-oh-tpl/lottie-react-native';
import { MarqueeView } from '../customView/MarqueeView'

@Builder
export function buildCustomRNComponent(ctx: ComponentBuilderContext) {
  if (ctx.componentName === RNC_VIDEO_TYPE) {
    RNCVideo({
      ctx: ctx.rnComponentContext,
      tag: ctx.tag
    })
  }
  if (ctx.componentName == RNGestureHandlerRootView.NAME) {
    RNGestureHandlerRootView({
      ctx: ctx.rnComponentContext,
      tag: ctx.tag,
      buildCustomComponent: buildCustomRNComponent
    })
  }
  if (ctx.componentName == RNGestureHandlerButton.NAME) {
    RNGestureHandlerButton({
      ctx: ctx.rnComponentContext,
      tag: ctx.tag,
      buildCustomComponent: buildCustomRNComponent
    })
  }
  if (ctx.componentName === LOTTIE_TYPE) {
    LottieAnimationView({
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

  aboutToAppear() {
    this.logger = this.rnohCoreContext!.logger.clone('Index')
    const stopTracing = this.logger.clone('aboutToAppear').startTracing()
    this.shouldShow = true
    stopTracing()
  }

  onBackPress(): boolean | undefined {
    this.rnohCoreContext!.dispatchBackPress()
    return true

  }

  arkTsComponentNames = [];

  build() {
    Column() {
      if (this.rnohCoreContext && this.shouldShow) {
        if (this.rnohCoreContext?.isDebugModeEnabled) {
          RNOHErrorDialog({ ctx: this.rnohCoreContext })
        }
        RNApp({
          onSetUp: (rnInstance) => { // 1.x
            rnInstance.bindComponentNameToDescriptorType(RNGestureHandlerRootView.NAME, 'RootView') // 1.x
            rnInstance.getTurboModule<RNGestureHandlerModule>(RNGestureHandlerModule.NAME).install() // 1.x
          }, // 1.x
          rnInstanceConfig: {
            createRNPackages,
            enableNDKTextMeasuring: true,
            enableBackgroundExecutor: false,
            enableCAPIArchitecture: true,
            arkTsComponentNames: [MarqueeView.NAME, RNC_VIDEO_TYPE]
          },
          initialProps: { 'foo': 'bar' } as Record<string, string>,
          appKey: 'AwesomeProject',
          wrappedCustomRNComponentBuilder: wrappedCustomRNComponentBuilder,
          jsBundleProvider: new TraceJSBundleProviderDecorator(
            new AnyJSBundleProvider([
              new MetroJSBundleProvider(),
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
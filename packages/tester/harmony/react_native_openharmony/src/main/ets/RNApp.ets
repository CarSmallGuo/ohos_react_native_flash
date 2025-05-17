/**
 * Copyright (c) 2024 Huawei Technologies Co., Ltd.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

import { LogBoxTurboModule, buildRNComponent } from './RNOHCorePackage';
import {
  Tag,
  RNOHError,
  JSBundleProvider,
  RNInstance,
  RNInstanceOptions,
  RNOHLogger,
  CustomComponentBuilder,
  RNDevLoadingView,
  RNComponentContext,
  WrappedCustomRNComponentBuilder,
  RNOHCoreContext,
  RNOHContext,
  ComponentBuilderContext,
} from './RNOH';
import { RNSurface } from './RNSurface';
import { LogBoxDialog } from "./LogBoxDialog"
import { RNPauseInDebuggerDialog } from "./RNOH/RNPauseInDebuggerDialog"

/**
 * @api: RN_APP_DEVELOPER
 * RN_APP_DEVELOPER is responsible for creating and deleting an RNInstance.
 */
interface UnmanagedRNInstanceConfig {
  rnInstance: RNInstance
}

/**
 * @api: RN_APP_DEVELOPER
 * RNOH is responsible for creating and deleting an RNInstance.
 */
type ManagedRNInstanceConfig = RNInstanceOptions

/**
 * @api RN_APP_DEVELOPER
 *
 * Represents the configuration for a React Native instance.
 * This type is a union of two modes:
 *
 * - `UnmanagedRNInstanceConfig`: The RN_APP_DEVELOPER is responsible for creating
 *   and deleting the RNInstance. This provides more control over the instance lifecycle.
 *
 * - `ManagedRNInstanceConfig`: The RNInstance is managed by RNOH, which handles the
 *   creation and deletion internally. This simplifies usage for most scenarios.
 *
 * Use this type when you need to configure how the RNInstance is initialized and managed.
 */
export type RNInstanceConfig = UnmanagedRNInstanceConfig | ManagedRNInstanceConfig

@Builder
export function buildRNComponentForTag(ctx: RNComponentContext, tag: Tag) {
  buildRNComponent(ctx, ctx.descriptorRegistry.findDescriptorWrapperByTag(tag)!)
}


@Builder
export function buildCustomRNComponent(ctx: ComponentBuilderContext) {
  if (ctx.customRNComponentWrappedBuilderByName.has(ctx.componentName)) {
    ctx.customRNComponentWrappedBuilderByName.get(ctx.componentName)!.builder(ctx)
  } else if (ctx.rnComponentContext.customWrappedCustomRNComponentBuilder !== undefined) {
    ctx.rnComponentContext.customWrappedCustomRNComponentBuilder!.builder(ctx)
  }
}

const wrappedCustomRNComponentBuilder = wrapBuilder(buildCustomRNComponent)


/**
 * @api: RN_APP_DEVELOPER
 * The RNApp component renders a React Native application. It is recommended for use when the application consists of a single
 * surface. For applications with multiple surfaces, consider using RNSurface instead.
 */
@Component
@Preview
export struct RNApp {
  /**
   * RNInstance or RNInstanceOptions used to create RNInstance.
   * If RNInstanceOptions is provided, this component takes the responsibility for creating and managing RNInstance.
   */
  @Require public rnInstanceConfig!: RNInstanceConfig
  /**
   * App name. Check react-native/Libraries/AppRegistry for more info.
   */
  @Require public appKey: string = ''
  /**
   * If provided, runs JS Bundle in the rnInstance. Creates a surface after bundle has been loaded.
   */
  public jsBundleProvider: JSBundleProvider | undefined = undefined
  /**
   * Initial properties for the main component of the React Native app.
   */
  public initialProps: Record<string, string> = {}
  /**
   * @deprecated: register custom components using RNOHPackage instead (latestRNOHVersion: 0.75.1)
   *
   * Builds custom fabric components.
   *
   * It's possible now for library devs to register custom components in RNOHPackage
   * and RNApp handles extracting those components.
   *
   * Previously, app developers had to provide those components manually to RNOH using this property.
   * Once the RNOH ecosystem migrates to the RNOHPackage, then this property becomes deprecated.
   *
   * NOTE: RNComponentContext::wrappedCustomRNComponentBuilder is a different builder.
   * This property should be renamed to customWrappedCustomRNComponentBuilder in order to match its equivalent in
   * RNComponentContext, however it's not to avoid creating breaking changes.
   *
   */
  public wrappedCustomRNComponentBuilder: WrappedCustomRNComponentBuilder | undefined = undefined
  /**
   * Called before a surface is visible, and rnInstance is available.
   */
  public onSetUp: (rnInstance: RNInstance) => Promise<void> | void = () => Promise.resolve()
  // -------------------------------------------------------------------------------------------------------------------
  @StorageLink('RNOHCoreContext') private rnohCoreContext: RNOHCoreContext | undefined = undefined
  private rnInstance!: RNInstance
  @State private shouldShow: boolean = false
  private logBoxDialogController!: CustomDialogController
  private pauseDebuggerDialogController!: CustomDialogController
  private shouldDestroyRNInstance: boolean = false
  private cleanUpCallbacks: (() => void)[] = []
  private logger!: RNOHLogger
  private ctx!: RNComponentContext

  aboutToAppear(): void {
    this.init()
  }

  aboutToDisappear() {
    this.cleanUp()
  }

  async reloadApp() {
    await this.cleanUp();
    this.init();
  }

  private async init() {
    this.logger = this.rnohCoreContext!.logger.clone("RNApp")
    const stopTracing = this.logger.clone("init").startTracing()

    try {
      await (async () => {
        this.rnInstance = await this.getOrCreateRNInstance()
        this.ctx = new RNComponentContext(
          RNOHContext.fromCoreContext(
            this.rnohCoreContext,
            this.rnInstance
          ),
          wrappedCustomRNComponentBuilder,
          wrapBuilder(buildRNComponentForTag),
          new Map(),
          this.wrappedCustomRNComponentBuilder// customWrappedCustomRNComponentBuilder
        )
        this.logBoxDialogController = new CustomDialogController({
          cornerRadius: 0,
          customStyle: true,
          alignment: DialogAlignment.TopStart,
          backgroundColor: Color.Transparent,
          builder: LogBoxDialog({
            ctx: this.ctx,
            rnInstance: this.rnInstance,
            initialProps: this.initialProps
          })
        })
        this.cleanUpCallbacks.push(this.rnInstance.getTurboModule<LogBoxTurboModule>(LogBoxTurboModule.NAME).eventEmitter.subscribe("SHOW",
          () => {
            this.logBoxDialogController.open()
          }))
        this.cleanUpCallbacks.push(this.rnInstance.getTurboModule<LogBoxTurboModule>(LogBoxTurboModule.NAME).eventEmitter.subscribe("HIDE",
          () => {
            this.logBoxDialogController.close()
          }))
        this.cleanUpCallbacks.push(this.ctx.devToolsController.eventEmitter.subscribe("RELOAD", async () => {
          await this.reloadApp();
        }))
        this.cleanUpCallbacks.push(this.ctx.rnInstance.cppEventEmitter.subscribe("RNOH::ON_RELOAD", async () => {
          await this.reloadApp();
        }))

        await this.onSetUp(this.rnInstance)
        const jsBundleExecutionStatus = this.rnInstance.getBundleExecutionStatus(this.jsBundleProvider?.getURL())
        if (this.jsBundleProvider && jsBundleExecutionStatus === undefined) {
          await this.rnInstance.runJSBundle(this.jsBundleProvider)
          this.shouldShow = true
          return;
        }
        if (jsBundleExecutionStatus !== "DONE") {
          this.cleanUpCallbacks.push(this.rnInstance.subscribeToLifecycleEvents("JS_BUNDLE_EXECUTION_FINISH",
            (args) => {
              if (args.appKeys.includes(this.appKey)) {
                this.shouldShow = true
              }
            }))
        } else {
          this.shouldShow = true
        }
      })()
      stopTracing()
    } catch (err) {
      if (err instanceof RNOHError) {
        this.rnohCoreContext!.reportRNOHError(err)
      } else if (typeof err === "string") {
        this.rnohCoreContext!.logger.error(err)
      } else if (err instanceof Error) {
        this.rnohCoreContext!.logger.error(err.message)
      } else {
        this.rnohCoreContext!.logger.error("Fatal exception")
      }
      stopTracing()
    }
  }

  private async cleanUp() {
    const stopTracing = this.logger.clone("cleanUp").startTracing()
    this.shouldShow = false
    if (this.shouldDestroyRNInstance) {
      await this.rnohCoreContext!.destroyAndUnregisterRNInstance(this.rnInstance)
    }
    this.cleanUpCallbacks.forEach(cleanUp => cleanUp())
    stopTracing()
  }

  private getOrCreateRNInstance(): Promise<RNInstance> {
    if (Object.keys(this.rnInstanceConfig).includes("rnInstance")) {
      return Promise.resolve((this.rnInstanceConfig as UnmanagedRNInstanceConfig).rnInstance)
    } else {
      const options = this.rnInstanceConfig
      this.shouldDestroyRNInstance = true
      return this.rnohCoreContext!.createAndRegisterRNInstance(options as ManagedRNInstanceConfig)
    }
  }

  build() {
    Stack() {
      if (this.shouldShow && this.rnohCoreContext!.isDebugModeEnabled) {
        RNPauseInDebuggerDialog({ ctx: this.ctx })
      }
      if (this.shouldShow) {
        RNSurface({
          ctx: this.ctx,
          surfaceConfig: {
            initialProps: this.initialProps ?? {},
            appKey: this.appKey,
          },
        })
      }
      if (this.rnohCoreContext!.isDebugModeEnabled) {
        RNDevLoadingView({ useSafeAreaInsets: true, ctx: this.rnohCoreContext }).position({ x: 0, y: 0 })
      }
    }
    .expandSafeArea([SafeAreaType.KEYBOARD])
    .hitTestBehavior(HitTestMode.Transparent)
    .width("100%")
    .height("100%")
  }
}

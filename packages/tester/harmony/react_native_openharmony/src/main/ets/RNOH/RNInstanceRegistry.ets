/**
 * Copyright (c) 2024 Huawei Technologies Co., Ltd.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

import font from '@ohos.font';
import { RNInstance, RNInstanceOptions, JSVM_INIT_OPTIONS_PRESET } from './RNInstance';
import { RNInstanceImpl } from './RNInstance';
import type { NapiBridge } from './NapiBridge';
import type { UITurboModuleContext } from './TurboModule'
import type { RNOHLogger } from './RNOHLogger';
import type { DevToolsController } from './DevToolsController';
import { HttpClient, DefaultHttpClient } from '../HttpClient';
import { DisplayMetricsManager } from "./DisplayMetricsManager"
import resourceManager from '@ohos.resourceManager';
import { WorkerThread } from "./WorkerThread"
import common from '@ohos.app.ability.common'
import { RNOHCorePackage } from '../RNOHCorePackage/Package'
import { RNOHErrorEventEmitter } from './RNOHError';
import { JSEngineName } from './types';

const DEFAULT_ASSETS_DEST: string = "assets/"; // assets destination path "assets/subpath/"

interface CreateWorkerRNInstanceAckPayload {
  rnInstanceId: number
}

interface DestroyWorkerRNInstanceAckPayload {
  rnInstanceId: number
}

export class RNInstanceRegistry {
  private instanceMap: Map<number, RNInstanceImpl> = new Map();
  private unregisterMessageListeners: (() => void)[] = []
  private uiAbilityContext: common.UIAbilityContext
  private envId: number
  private isDebugModeEnabled: boolean
  private jsEngineName: JSEngineName
  private logger: RNOHLogger
  private globalRNOHErrorEventEmitter: RNOHErrorEventEmitter;
  private napiBridge: NapiBridge
  private devToolsController: DevToolsController
  private createUITurboModuleContext: (rnInstance: RNInstanceImpl) => UITurboModuleContext
  private defaultHttpClient: HttpClient
  private resourceManager: resourceManager.ResourceManager
  private workerThreadPromise: Promise<WorkerThread> | undefined

  constructor(
    uiAbilityContext: common.UIAbilityContext,
    envId: number,
    isDebugModeEnabled: boolean,
    jsEngineName: JSEngineName,
    logger: RNOHLogger,
    rnohErrorEventEmitter: RNOHErrorEventEmitter,
    napiBridge: NapiBridge,
    devToolsController: DevToolsController,
    createUITurboModuleContext: (rnInstance: RNInstanceImpl) => UITurboModuleContext,
    defaultHttpClient: HttpClient,
    resourceManager: resourceManager.ResourceManager,
    workerThreadPromise: Promise<WorkerThread> | undefined,
  ) {
    this.uiAbilityContext = uiAbilityContext
    this.envId = envId
    this.isDebugModeEnabled = isDebugModeEnabled
    this.jsEngineName = jsEngineName
    this.logger = logger
    this.globalRNOHErrorEventEmitter = rnohErrorEventEmitter
    this.napiBridge = napiBridge
    this.devToolsController = devToolsController
    this.createUITurboModuleContext = createUITurboModuleContext
    this.defaultHttpClient = defaultHttpClient
    this.resourceManager = resourceManager
    this.workerThreadPromise = workerThreadPromise
  }

  public async createInstance(options: RNInstanceOptions): Promise<RNInstance> {
    const id = this.napiBridge.getNextRNInstanceId();
    const workerThread = await this.workerThreadPromise
    if (workerThread !== undefined) {
      await this.createRNInstanceEnvOnWorker(workerThread, id, options)
    }
    const fontPathByFontFamily: Record<string, string> = {}
    for (const fontFamilyAndResource of Object.entries(options.fontResourceByFontFamily ?? {})) {
      const fontFamily = fontFamilyAndResource[0]
      const fontResource = fontFamilyAndResource[1]
      if (typeof fontResource == 'string') {
        fontPathByFontFamily[fontFamily] = fontResource
        font.registerFont({ familyName: fontFamily, familySrc: `file://${fontResource}` })
      } else {
        fontPathByFontFamily[fontFamily] = fontResource.params![0]
        font.registerFont({ familyName: fontFamily, familySrc: fontResource })
      }
    }
    const rnInstance = new RNInstanceImpl(
      this.envId,
      this.isDebugModeEnabled,
      this.jsEngineName,
      id,
      options?.name,
      this.logger,
      this.globalRNOHErrorEventEmitter,
      this.napiBridge,
      options.disableConcurrentRoot,
      this.devToolsController,
      this.createUITurboModuleContext,
      workerThread,
      options.enableDebugger ?? false,
      options?.disablePartialSyncOfDescriptorRegistryInCAPI ?? false,
      options.assetsDest ?? DEFAULT_ASSETS_DEST,
      this.resourceManager,
      fontPathByFontFamily,
      options?.httpClient ?? this.defaultHttpClient,
      options.jsvmInitOptions ?? JSVM_INIT_OPTIONS_PRESET.DEFAULT,
      options.backPressHandler,
    );
    const packages = options.createRNPackages({})
    packages.unshift(new RNOHCorePackage({}));
    await rnInstance.initialize(packages);
    this.instanceMap.set(id, rnInstance);
    return rnInstance;
  }

  private async createRNInstanceEnvOnWorker(workerThread: WorkerThread, rnInstanceId: number,
    options: RNInstanceOptions) {
    const logger = this.logger.clone(["RNInstanceRegistry", "createRNInstanceEnvOnWorker"])
    logger.info("waiting for worker's rnInstance environment")
    setTimeout(() => {
      workerThread.postMessage("RNOH_CREATE_WORKER_RN_INSTANCE", {
        rnInstanceId,
        rnInstanceName: options.name,
        uiAbilityContext: this.uiAbilityContext,
        architecture: "C_API",
        assetsDest: options.assetsDest ?? DEFAULT_ASSETS_DEST
      })
    }, 0)
    await workerThread.waitForMessage("RNOH_CREATE_WORKER_RN_INSTANCE_ACK",
      (payload: CreateWorkerRNInstanceAckPayload) => payload.rnInstanceId === rnInstanceId)
  }

  public getInstance(id: number): RNInstance {
    return this.instanceMap.get(id)!;
  }

  public async deleteInstance(id: number): Promise<boolean> {
    if (this.instanceMap.has(id)) {
      this.instanceMap.delete(id);
      if (this.workerThreadPromise !== undefined) {
        const worker = await this.workerThreadPromise;
        const ack =
          worker.waitForMessage("RNOH_DESTROY_WORKER_RN_INSTANCE_ACK",
            (payload: DestroyWorkerRNInstanceAckPayload) => payload.rnInstanceId === id)
        worker.postMessage("RNOH_DESTROY_WORKER_RN_INSTANCE", { rnInstanceId: id })
        await ack;
      }
      return true;
    }
    return false;
  }

  public forEach(cb: (rnInstance: RNInstanceImpl) => void) {
    this.instanceMap.forEach(cb);
  }

  onDestroy() {
    this.unregisterMessageListeners.forEach(unregister => unregister())
  }
}

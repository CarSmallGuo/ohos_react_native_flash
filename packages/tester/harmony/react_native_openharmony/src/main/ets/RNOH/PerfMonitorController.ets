import { UIFPSMonitor } from './UIFPSMonitor'
import { EventEmitter } from './EventEmitter'
import { RNOHMarker, RNOHMarkerListener, RNOHMarkerId } from './RNOHMarker'
import { RNOHLogger } from './RNOHLogger'
import type { NapiBridge } from './NapiBridge';
import type { RNInstanceRegistry } from "./RNInstanceRegistry"

const PERF_MONITOR_CONTROLLER_LOG_TAG = 'PerfMonitorController'


// ArkTS has stricter types and does not support object literals,
// so we have to extend the Record to satisfy it
export interface MarkerMetrics extends Record<number, number>{
  appStartupTime?: number;
}

interface FpsMetrics {
  uiFPS: number;
  jsFPS: number;
}

export class PerfMonitorController implements RNOHMarkerListener {
  private perfMonitor: UIFPSMonitor
  private UIFPS: number = 0
  private JSFPS: number = 0
  private rnInstanceRegistry: RNInstanceRegistry
  private napiBridge: NapiBridge
  private logger: RNOHLogger
  private isStarted: boolean = false
  private activeInstanceId: number | null = null

  private markerMetrics: MarkerMetrics = {}
  private markerTimestamps = new Map<RNOHMarkerId, number>()

  constructor(logger: RNOHLogger, rnInstanceRegistry: RNInstanceRegistry, napiBridge: NapiBridge) {
    this.perfMonitor = new UIFPSMonitor(logger)
    this.rnInstanceRegistry = rnInstanceRegistry;
    this.napiBridge = napiBridge;
    this.logger = logger.clone(PERF_MONITOR_CONTROLLER_LOG_TAG);
    RNOHMarker.addListener(this);
  }

  public getActiveInstanceId(): number | null {
    return this.rnInstanceRegistry.getActiveRNInstanceId();
  }

  public start(instanceId?: number): void {
    const targetInstanceId = instanceId ?? this.getActiveInstanceId()
    
    // Guard against duplicate starts
    if (this.isStarted) {
      return
    }
    
    this.perfMonitor.setOnFpsUpdate((uiFps: number) => {
      this.UIFPS = uiFps
    })
    this.perfMonitor.start()
    this.isStarted = true

    // Start JS monitor via NAPI for active instance
    if (targetInstanceId !== null) {
      // Guard against duplicate instance monitoring
      if (this.activeInstanceId === targetInstanceId) {
        return
      }
      
      try {
        this.napiBridge.startJsFpsMonitor(targetInstanceId, (fps: number) => {
          this.JSFPS = fps
        })
        this.activeInstanceId = targetInstanceId
      } catch (error) {
        this.logger.error(`Failed to start JS FPS monitor for instance ${targetInstanceId}: ${JSON.stringify(error, null, 2)}`)
      }
    }
  }

  public stop(instanceId?: number): void {
    const targetInstanceId = instanceId ?? this.getActiveInstanceId()
    
    // Guard against duplicate stops
    if (!this.isStarted) {
      return
    }

    this.perfMonitor.stop()
    this.isStarted = false

    if (targetInstanceId !== null && this.activeInstanceId === targetInstanceId) {
      try {
        this.napiBridge.stopJsFpsMonitor(targetInstanceId)
        this.activeInstanceId = null
      } catch (error) {
        this.logger.error(`Failed to stop JS FPS monitor for instance ${targetInstanceId}: ${JSON.stringify(error, null, 2)}`)
      }
    }
  }

  private destroy(): void {
    this.stop()
    RNOHMarker.removeListener(this)
  }

  public logMarker(markerId: RNOHMarkerId, tag: string, timestamp: number): void {
    if (!this.markerTimestamps || !this.markerMetrics) {
      return
    }

    switch (markerId) {
      case RNOHMarkerId.APP_STARTUP_START:
        this.markerTimestamps.set(RNOHMarkerId.APP_STARTUP_START, timestamp)
        break

      case RNOHMarkerId.APP_STARTUP_STOP:
        const startTime = this.markerTimestamps.get(RNOHMarkerId.APP_STARTUP_START)
        if (startTime) {
          this.markerMetrics.appStartupTime = timestamp - startTime
        }
        break

    }
  }

  public getFpsMetrics(): FpsMetrics {
    return { uiFPS: this.UIFPS, jsFPS: this.JSFPS }
  }

  public getMarkerMetrics(): MarkerMetrics {
    return this.markerMetrics;
  }
}

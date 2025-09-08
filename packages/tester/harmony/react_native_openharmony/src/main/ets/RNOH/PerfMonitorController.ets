import { UIFpsMonitor } from './UIFpsMonitor'
import { RNOHMarker, RNOHMarkerListener, RNOHMarkerId } from './RNOHMarker'
import { RNOHLogger } from './RNOHLogger'
import type { NapiBridge } from './NapiBridge';
import type { RNInstanceRegistry } from "./RNInstanceRegistry"



// ArkTS has stricter types and does not support object literals,
// so we have to extend the Record to satisfy it
export interface MarkerMetrics extends Record<number, number>{
  appStartupTime?: number;
}

export interface FpsMetrics {
  uiFps: number;
  jsFps: number;
}

/**
 * Interface for performance monitoring controller
 */
export interface PerfMonitorController {
  getActiveInstanceId(): number | null;
  start(rnInstanceId?: number): void;
  stop(rnInstanceId?: number): void;
  getFpsMetrics(): FpsMetrics;
  getMarkerMetrics(): MarkerMetrics;
}

export class InternalPerfMonitorController implements RNOHMarkerListener, PerfMonitorController {
  private uiFpsMonitor: UIFpsMonitor
  private uiFps: number = 0
  private jsFps: number = 0
  private rnInstanceRegistry: RNInstanceRegistry
  private napiBridge: NapiBridge
  private logger: RNOHLogger
  private isStarted: boolean = false
  private activeInstanceId: number | null = null

  private markerMetrics: MarkerMetrics = {}
  private markerTimestamps = new Map<RNOHMarkerId, number>()

  constructor(logger: RNOHLogger, rnInstanceRegistry: RNInstanceRegistry, napiBridge: NapiBridge) {
    this.uiFpsMonitor = new UIFpsMonitor(logger)
    this.rnInstanceRegistry = rnInstanceRegistry;
    this.napiBridge = napiBridge;
    this.logger = logger.clone('PerfMonitorController');
    RNOHMarker.addListener(this);
  }

  public getActiveInstanceId(): number | null {
    return this.rnInstanceRegistry.getActiveRNInstanceId();
  }

  public start(rnInstanceId?: number): void {
    const targetInstanceId = rnInstanceId ?? this.getActiveInstanceId()
    
    // Guard against duplicate starts
    if (this.isStarted) {
      return
    }
    
    this.uiFpsMonitor.setOnFpsUpdate((uiFps: number) => {
      this.uiFps = uiFps
    })
    this.uiFpsMonitor.start()
    this.isStarted = true

    // Start JS monitor via NAPI for active instance
    if (targetInstanceId !== null) {
      // Guard against duplicate instance monitoring
      if (this.activeInstanceId === targetInstanceId) {
        return
      }
      
      try {
        this.napiBridge.startJsFpsMonitor(targetInstanceId, (fps: number) => {
          this.jsFps = fps
        })
        this.activeInstanceId = targetInstanceId
      } catch (error) {
        this.logger.error(`Failed to start JS FPS monitor for instance ${targetInstanceId}: ${JSON.stringify(error, null, 2)}`)
      }
    }
  }

  public stop(rnInstanceId?: number): void {
    const targetInstanceId = rnInstanceId ?? this.getActiveInstanceId()
    
    // Guard against duplicate stops
    if (!this.isStarted) {
      return
    }

    this.uiFpsMonitor.stop()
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
    return { uiFps: this.uiFps, jsFps: this.jsFps }
  }

  public getMarkerMetrics(): MarkerMetrics {
    return this.markerMetrics;
  }
}

/**
 * Noop implementation of PerfMonitorController for release builds
 */
export class NoopPerfMonitorController implements PerfMonitorController {
  public getActiveInstanceId(): number | null {
    return null;
  }

  public start(rnInstanceId?: number): void {
  }

  public stop(rnInstanceId?: number): void {
  }

  public getFpsMetrics(): FpsMetrics {
    return { uiFps: 0, jsFps: 0 };
  }

  public getMarkerMetrics(): MarkerMetrics {
    return {};
  }
}

import { UIFpsMonitor } from './UIFpsMonitor'
import { RNOHLogger } from './RNOHLogger'
import type { RNInstance } from './RNInstance';
import { RNInstanceImpl } from './RNInstance';
import { hidebug } from '@kit.PerformanceAnalysisKit';

export interface FpsMetrics {
  uiFps: number;
  jsFps: number;
}

export type PerformanceMetrics = Record<string, number>

const performanceMetrics: PerformanceMetrics = Object({
    BUNDLE_SIZE : 3002,
    REACT_INSTANCE_INIT: 1221
  })

export class PerfMonitorController {
  private uiFpsMonitor: UIFpsMonitor
  private rnInstance: RNInstanceImpl
  private uiFps: number = 0
  private jsFps: number = 0
  private logger: RNOHLogger
  private isStarted: boolean = false
  private uiFpsCallback: (fps :number) => void

  constructor(logger: RNOHLogger, rnInstance: RNInstance, uiFpsMonitor: UIFpsMonitor) {
    this.uiFpsMonitor = uiFpsMonitor;
    this.rnInstance = rnInstance as RNInstanceImpl;
    this.logger = logger.clone('PerfMonitorController');
    this.uiFpsCallback = (uiFps: number) => {
      this.uiFps = uiFps;
    };
  }

  public start(): void {
    // Guard against duplicate starts
    if (this.isStarted) {
      return
    }
    
    this.uiFpsMonitor.addOnFpsUpdateCallback(this.uiFpsCallback)
    this.isStarted = true

      try {
        this.rnInstance.startJSFpsMonitor((fps: number) => {
          this.jsFps = fps
        })
      } catch (error) {
        this.logger.error(`Failed to start JS FPS monitor for instance ${this.rnInstance.getId()}: ${JSON.stringify(error, null, 2)}`)
      }
  }

  public stop(): void {
    // Guard against duplicate stops
    if (!this.isStarted) {
      return
    }

    this.uiFpsMonitor.removeOnFpsUpdateCallback(this.uiFpsCallback)
    this.isStarted = false

    try {
    this.rnInstance.stopJsFpsMonitor();
    } catch (error) {
      this.logger.error(`Failed to stop JS FPS monitor for instance ${this.rnInstance.getId()}: ${JSON.stringify(error, null, 2)}`)
    }
  }

  public getAppPssInMB(): number{
   return Number(hidebug.getPss() / 1000n)
  }

  public getFpsMetrics(): FpsMetrics {
    return { uiFps: this.uiFps, jsFps: this.jsFps }
  }

  public getComponentsCount(): number {
    try {
     return this.rnInstance.getComponentInstancesCount();
    } catch (error) {
      this.logger.error(`Failed to get component instance count: ${error}`);
      return 0;
    }
  }

  public getJSRuntimeHeapUsageInMB(): number {
    try {
      return this.rnInstance.getJSRuntimeHeapUsage() / 1000000
    } catch (error) {
      this.logger.error(`Failed to get runtime heap usage: ${error}`);
      return 0;
    }
  }

  public getPerformanceMetrics() {
    return performanceMetrics;
  }

}

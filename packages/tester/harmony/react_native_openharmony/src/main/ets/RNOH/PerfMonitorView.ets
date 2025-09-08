import { RNOHCoreContext } from './RNOHContext'
import { SafeAreaInsets } from "./SafeAreaInsetsProvider"
import {MarkerMetrics} from "./PerfMonitorController"

const METRICS_POLLING_INTERVAL_MS = 500;

@Component
export struct RNPerfMonitorView {
  @Require public ctx: RNOHCoreContext | undefined
  @Require public instanceId: number| undefined
  @State private visible: boolean = false;
  @State private showDetails: boolean = false;
  @State private jsFPS: number = 0;
  @State private uiFPS: number = 0;
  @State private safeAreaInsets: SafeAreaInsets | undefined = undefined
  @State private markerMetrics: MarkerMetrics = {}
  private cleanUpCallbacks: (() => void)[] = []
  private metricsPollingInterval: number | null = null


  aboutToAppear() {
    if (!this.ctx) {
      this.ctx = AppStorage.get('RNOHCoreContext')
    }
    this.setupSafeAreaInsets()
    this.setupPerfMonitorSubscriptions()
  }

  private setupSafeAreaInsets() {
    if (this.ctx!.safeAreaInsetsProvider !== undefined) {
      this.safeAreaInsets = this.ctx!.safeAreaInsetsProvider.safeAreaInsets
      this.cleanUpCallbacks.push(
        this.ctx!.safeAreaInsetsProvider.eventEmitter.subscribe(
          "SAFE_AREA_INSETS_CHANGE",
          (insets) => {
            this.safeAreaInsets = insets
          }))
    } else {
      this.safeAreaInsets = { top: 0, bottom: 0, left: 0, right: 0 }
    }
  }

  private setupPerfMonitorSubscriptions() {
    const controller = this.ctx!.perfMonitorController;
    const emitter = this.ctx!.devToolsController.eventEmitter;

    this.cleanUpCallbacks.push(emitter.subscribe('STOP_PERF_MONITOR', (targetInstanceId) => {
      if (this.instanceId !== targetInstanceId || !this.visible) {
        return
      }
      this.stopMetricsPolling()
      controller.stop(this.instanceId)
      this.visible = false
    }))

    this.cleanUpCallbacks.push(emitter.subscribe('TOGGLE_PERF_MONITOR', () => {
      const activeInstanceId = controller.getActiveInstanceId();
      if (activeInstanceId !== this.instanceId) {
        return;
      }
      this.handleVisibilityToggle()
    }))
  }

  aboutToDisappear() {
    this.stopMetricsPolling();
    const controller = this.ctx!.perfMonitorController;
    controller.stop()
    this.cleanUpCallbacks.forEach(cb => cb())
  }

  private startMetricsPolling() {
    if (this.metricsPollingInterval !== null) {
      return; // Already polling, prevent duplicate intervals
    }

    const controller = this.ctx!.perfMonitorController;
    this.metricsPollingInterval = setInterval(() => {
      const metrics = controller.getFpsMetrics()
      this.uiFPS = Math.round(metrics.uiFPS)
      this.jsFPS = Math.round(metrics.jsFPS)
      this.markerMetrics = controller.getMarkerMetrics()
    }, METRICS_POLLING_INTERVAL_MS)
  }

  private stopMetricsPolling(): void {
    if (this.metricsPollingInterval !== null) {
      clearInterval(this.metricsPollingInterval)
      this.metricsPollingInterval = null
    }
  }

  private handleVisibilityToggle(): void {
    const controller = this.ctx!.perfMonitorController;
    this.visible = !this.visible;
    
    if (this.visible) {
      controller?.start(this.instanceId)
      this.startMetricsPolling()
    } else {
      this.stopMetricsPolling()
      controller.stop(this.instanceId)
    }
  }

  private formatTime(ms ?: number): string {
    if (!ms) return 'N/A'
    return `${(ms / 1000).toFixed(2)}s`
  }

  build() {
    if (this.safeAreaInsets && this.visible) {
      Column() {
        // Always visible FPS metrics
        Row() {
          Text(`JS: ${this.jsFPS}`)
            .fontColor(Color.White)
            .fontSize(16)

          Text(`UI: ${this.uiFPS}`)
            .fontColor(Color.White)
            .fontSize(16)
            .margin({ left: 16 })
        }

        // Expandable detailed metrics
        if (this.showDetails) {
          Column() {
            Divider()
              .color(Color.White)
              .opacity(0.3)
              .margin(8)

            // Marker Metrics Section
            Text('Markers')
              .fontColor(Color.Yellow)
              .fontSize(12)
              .fontWeight(FontWeight.Bold)
              .alignSelf(ItemAlign.Start)
              .margin({ bottom: 4 })

            Text(`App Startup: ${this.formatTime(this.markerMetrics.appStartupTime)}`)
              .fontColor(Color.White)
              .fontSize(12)

          }
          .alignItems(HorizontalAlign.Start)
            .margin({ left: 8 })
        }
      }
      .backgroundColor(Color.Black)
        .opacity(0.8)
        .borderRadius(8)
        .borderColor(Color.White)
        .borderWidth(1)
        .padding(8)
        .hitTestBehavior(HitTestMode.Transparent)
        .position({
          right: 8,
          top: (this.safeAreaInsets?.top ?? 0) + 8 
        })
        .zIndex(1000)
        .width(160)
        .onClick(() => {
          this.showDetails = !this.showDetails
        })
    }
  }
}

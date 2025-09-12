import { InternalRNOHCoreContext, RNOHCoreContext } from './RNOHContext'
import { SafeAreaInsets } from "./SafeAreaInsetsProvider"
import { PerfMonitorController, PerformanceMetrics } from "./PerfMonitorController"
import { RNInstance } from "./RNInstance"

const METRICS_POLLING_INTERVAL_MS = 500;

const PADDING = 4;
const MARGIN = 8;
const FONT_SIZE = 12;
const FONT_COLOR = Color.White;

@Component
export struct RNPerfMonitorView {
  @Require public ctx: RNOHCoreContext
  @Require public rnInstance: RNInstance
  @State private visible: boolean = false;
  @State private showDetails: boolean = false;
  @State private jsFps: number = 0;
  @State private uiFps: number = 0;
  @State private performanceMetrics: PerformanceMetrics = {}
  @State private appPss: number = 0
  @State private componentsCount: number = 0;
  @State private jsRuntimeHeapUsage: number = 0;
  @State private safeAreaInsets: SafeAreaInsets | undefined = undefined
  private cleanUpCallbacks: (() => void)[] = []
  private metricsPollingInterval: number | null = null
  private perfMonitorController!: PerfMonitorController;

  aboutToAppear() {
    this.perfMonitorController =
      new PerfMonitorController(this.ctx.logger, this.rnInstance, (this.ctx as InternalRNOHCoreContext).uiFpsMonitor);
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
      this.safeAreaInsets = {
        top: 0,
        bottom: 0,
        left: 0,
        right: 0
      }
    }
  }

  private setupPerfMonitorSubscriptions() {
    const emitter = this.ctx!.devToolsController.eventEmitter;

    this.cleanUpCallbacks.push(emitter.subscribe('STOP_PERF_MONITOR', () => {
      if (!this.visible) {
        return
      }
      this.stopMetricsPolling()
      this.perfMonitorController.stop();
      this.visible = false
    }))

    this.cleanUpCallbacks.push(emitter.subscribe('TOGGLE_PERF_MONITOR', () => {
      this.handleVisibilityToggle()
    }))
  }

  aboutToDisappear() {
    this.stopMetricsPolling();
    this.perfMonitorController.stop()
    this.cleanUpCallbacks.forEach(cb => cb())
  }

  private startMetricsPolling() {
    if (this.metricsPollingInterval !== null) {
      return; // Already polling, prevent duplicate intervals
    }

    this.metricsPollingInterval = setInterval(() => {
      const metrics = this.perfMonitorController.getFpsMetrics()
      this.uiFps = Math.round(metrics.uiFps)
      this.jsFps = Math.round(metrics.jsFps)
      this.appPss= this.perfMonitorController.getAppPssInMB()
      this.componentsCount = this.perfMonitorController.getComponentsCount()
      this.jsRuntimeHeapUsage = this.perfMonitorController.getJSRuntimeHeapUsageInMB()
    }, METRICS_POLLING_INTERVAL_MS)

    this.performanceMetrics = this.perfMonitorController.getPerformanceMetrics();
  }

  private stopMetricsPolling(): void {
    if (this.metricsPollingInterval !== null) {
      clearInterval(this.metricsPollingInterval)
      this.metricsPollingInterval = null
    }
  }

  private handleVisibilityToggle(): void {
    this.visible = !this.visible;

    if (this.visible) {
      this.perfMonitorController.start()
      this.startMetricsPolling()
    } else {
      this.stopMetricsPolling()
      this.perfMonitorController.stop()
    }
  }

  private formatValue(name: string, value?: number): string {
    if(!value) return "N/A"
    let suffix = "ms"
    if(name.toLowerCase().includes("size")){
      suffix = "MB"
    }else if (name.toLowerCase().includes("count")){
      suffix = ""
    }
    return `${value} ${suffix}`
  }

  // EXAMPLE_VALUE -> ExampleValue
  private formatName(name: string): string {
    return name.split("_")
      .map(word => word[0].toUpperCase() +
      word.slice(1).toLowerCase())
      .join("");
  }

  build() {
    if (this.safeAreaInsets && this.visible) {
      Column() {
        // Always visible
        Row() {
          PrimaryMetric({ name: "JS", value: this.jsFps.toString() })
          PrimaryMetric({ name: "UI", value: this.uiFps.toString() })
          PrimaryMetric({ name: "JS VM", value: this.jsRuntimeHeapUsage.toFixed(2), suffix: "MB", minWidth: 60})
          PrimaryMetric({ name: "PSS", value: this.appPss.toString(), suffix: "MB"})
          PrimaryMetric({ name: "Views", value: this.componentsCount.toString() })
        }

        if (this.showDetails) {
          // Toggled onClick
          Column() {
            Divider()
              .color(FONT_COLOR)
              .opacity(0.3)
              .margin(MARGIN)
            ForEach(Object.keys(this.performanceMetrics), (name: string) => {
              SecondaryMetric({ name: this.formatName(name), value: this.formatValue(name, this.performanceMetrics[name]) })
            }, (name: string) => name)
          }
          .alignItems(HorizontalAlign.Start)
          .margin({ left: PADDING })
          .constraintSize({maxWidth: 200})

        }
      }
        .backgroundColor(Color.Black)
        .opacity(0.8)
        .borderRadius(8)
        .borderColor(FONT_COLOR)
        .borderWidth(1)
        .padding(PADDING)
        .hitTestBehavior(HitTestMode.Transparent)
        .position({
          right: MARGIN,
          top: (this.safeAreaInsets?.top ?? 0) + MARGIN
        })
        .zIndex(1000)
        .onClick(() => {
          this.showDetails = !this.showDetails
        })
      }
    }
}

@Component
struct PrimaryMetric {
  @Prop name: string;
  @Prop value: string
  @Prop minWidth: number = 32
  @Prop suffix: string = ""

  build() {
    Column() {
      Text(this.name)
        .fontColor(FONT_COLOR)
        .fontWeight(FontWeight.Bold)
        .fontSize(FONT_SIZE)

      Text(`${this.value} ${this.suffix}`)
        .fontColor(FONT_COLOR)
        .fontSize(FONT_SIZE)
    }.padding(PADDING).constraintSize(({minWidth: this.minWidth}))
  }
}

@Component
struct SecondaryMetric {
  @Prop name: string;
  @Prop value: string

  build() {
    Text(`${this.name}: ${this.value}`)
      .fontColor(Color.White)
      .fontSize(FONT_SIZE)
  }
}

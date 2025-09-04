import type { RNOHLogger } from './RNOHLogger'
import { displaySync } from '@kit.ArkGraphics2D'

const UI_FPS_LOG_TAG = 'UIFPSMonitor'

/**
 * UI FPS Monitor using displaySync API
 *
 * Measures UI FPS via HarmonyOS displaySync. Keeps responsibility focused on
 * UI timing only; higher-level coordination is handled elsewhere.
 */
export class UIFPSMonitor {
  private logger: RNOHLogger
  private isRunning: boolean = false
  private displaySync: displaySync.DisplaySync
  private frameInfoBuffer: Array<displaySync.IntervalInfo> = []
  private onFpsUpdateCallback?: (fps: number) => void

  constructor(parentLogger: RNOHLogger) {
    this.logger = parentLogger.clone(UI_FPS_LOG_TAG)
    this.displaySync = displaySync.create()
  }

  public setOnFpsUpdate(callback: (fps: number) => void) {
    this.onFpsUpdateCallback = callback
  }

  public start() {
    if (this.isRunning) {
      this.logger.warn('UIFPSMonitor already running')
      return
    }
    try {
      this.displaySync.on('frame', (frameInfo: displaySync.IntervalInfo) => this.handleFrame(frameInfo));
      this.displaySync.start();
      this.isRunning = true
      this.logger.info('UIFPSMonitor started successfully')
    } catch (error) {
      this.logger.error('Failed to start UIFPSMonitor: ', JSON.stringify(error, null, 2))
    }
  }

  public stop() {
    if (!this.isRunning) {
      return
    }
    try {
      this.displaySync.stop()
      this.frameInfoBuffer = []
      this.isRunning = false
      this.logger.info('UIFPSMonitor stopped successfully')
    } catch (error) {
      this.logger.error('Failed to stop UIFPSMonitor: ', JSON.stringify(error, null, 2))
    }
  }

  private handleFrame(frameInfo: displaySync.IntervalInfo) {
    this.frameInfoBuffer.push(frameInfo)
    // Calculate FPS using the last two frames
    if (this.frameInfoBuffer.length >= 2) {
      const timeDiff = this.frameInfoBuffer[1].timestamp - this.frameInfoBuffer[0].timestamp
      const fps = 1000000000 / Number.parseInt(timeDiff.toString())
      if (this.onFpsUpdateCallback) {
        this.onFpsUpdateCallback(fps)
      }
      // Keep only the most recent frame for next calculation
      this.frameInfoBuffer.shift()
    }
  }
}



/**
 * Copyright (c) 2024 Huawei Technologies Co., Ltd.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

import vibrator from '@ohos.vibrator'
import { RNOHLogger } from "./RNOHLogger"

let _vibrating: boolean = false;
let _id: number = 0; // _id is necessary to prevent race condition.

export class VibrationController {
  private logger: RNOHLogger

  constructor(logger: RNOHLogger) {
    this.logger = logger.clone("Vibration")
  }

  public vibrate(pattern: number) {
    vibrator.startVibration({
      type: 'time',
      duration: pattern,
    }, {
      id: 0,
      usage: 'simulateReality'
    }, (error) => {
      const logger = this.logger.clone('vibrate');
      if (error) {
        if (error.code === 201) {
          logger?.error('Permission denied. Check if \'ohos.permission.VIBRATE\' has been granted');
        }
        logger.error(error);
      }
    });
  }

  public vibrateByPattern(pattern: Array<number>, repeat: number): void{
    if (_vibrating) {
      return;
    }
    _vibrating = true;
    if (pattern.length === 0) {
      _vibrating = false;
      return;
    }
    this.vibrateScheduler(++_id, pattern, repeat, 0);
  }

  public vibrateScheduler(
    id: number,
    pattern: Array<number>,
    repeat: number,
    nextIndex: number,
    shouldVibrate: boolean = false, // first value in pattern is delay
    ): void{
      if (!_vibrating || id !== _id) {
        return;
      }
      if (shouldVibrate && nextIndex < pattern.length) {
        this.vibrate(pattern[nextIndex]);
      }
      if (nextIndex >= pattern.length) {
        if (repeat + 1) {
          // $FlowFixMe[reassign-const]
          nextIndex = 0;
          shouldVibrate = false;
        } else {
          _vibrating = false;
          return;
        }
      }
      setTimeout(
        () => this.vibrateScheduler(id, pattern, repeat, nextIndex + 1, !shouldVibrate),
        pattern[nextIndex],
      );
    }

  public cancel() {
    _vibrating = false;
    vibrator.stopVibration();
  }
}
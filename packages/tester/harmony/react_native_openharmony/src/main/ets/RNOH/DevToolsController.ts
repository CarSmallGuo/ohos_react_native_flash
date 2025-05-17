/**
 * Copyright (c) 2024 Huawei Technologies Co., Ltd.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

import { EventEmitter } from './EventEmitter'
import { DevServerHelper } from './DevServerHelper'
import { RNOHLogger } from './RNOHLogger'
import { RNOHError } from './RNOHError'

interface DevMenuItem {
  title: string
}

/**
 * @api
 *
 * DevToolsController manages developer tool functionalities for RNOH,
 * including error dialogs, element inspector, dev menu interactions,
 * and opening tools like Flipper or debugger.
 */
export class DevToolsController {
  /**
   * Event emitter for dev tool-related events such as reload, error dialogs,
   * loading views, and developer menu actions.
   */
  public eventEmitter = new EventEmitter<{
    "RELOAD": [{ reason: string | undefined }],
    "DISMISS_RNOH_ERROR_DIALOG",
    "SHOW_DEV_LOADING_VIEW": [
      rnInstanceId: number,
      message: string,
      color?: number,
      backgroundColor?: number
    ],
    "HIDE_DEV_LOADING_VIEW": [rnInstanceId: number],
    "NEW_ERROR": [RNOHError],
    "TOGGLE_ELEMENT_INSPECTOR",
    "DEV_MENU_SHOWN",
    "DID_PRESS_MENU_ITEM": [item: DevMenuItem],
    "OPEN_URL": [url: string, onError: () => void],
  }>();

  /**
   * Logger instance used for recording dev tool-related events.
   */
  private logger: RNOHLogger;

  /**
   * Stores the last error received by the system, used for error recovery or UI feedback.
   */
  protected lastError: RNOHError | null = null;

  /**
   * Constructs a new DevToolsController.
   * @param logger - A logger instance used for internal logging.
   */
  constructor(logger: RNOHLogger) {
    this.logger = logger.clone("DevMenu");
  }

  /**
   * Triggers a reload of the current RNInstance, optionally with a reason.
   * Disables the debugger first to avoid thread locking issues.
   */
  reload(reason: string | undefined = undefined): void {
    DevServerHelper.disableDebugger();
    this.eventEmitter.emit("RELOAD", { reason });
  }

  /**
   * Emits an event to toggle the element inspector overlay.
   */
  toggleElementInspector(): void {
    this.eventEmitter.emit("TOGGLE_ELEMENT_INSPECTOR");
  }

  /**
   * Emits an event indicating the dev menu was shown.
   */
  emitDevMenuShown(): void {
    this.eventEmitter.emit("DEV_MENU_SHOWN");
  }

  /**
   * Emits an event when a dev menu item is pressed.
   * @param title - The title of the menu item selected.
   */
  emitDidPressMenuItem(title: string): void {
    this.eventEmitter.emit("DID_PRESS_MENU_ITEM", { title });
  }

  /**
   * Emits an event to dismiss the RNOH error dialog.
   */
  dismissRNOHErrorDialog(): void {
    this.eventEmitter.emit("DISMISS_RNOH_ERROR_DIALOG");
  }

  /**
   * Attempts to open the Hermes debugger via Flipper.
   * Logs an error if the operation fails.
   */
  openDebugger(): void {
    this.eventEmitter.emit(
      "OPEN_URL",
      "flipper://null/Hermesdebuggerrn?device=React%20Native",
      () => this.logger.error("Failed to open Flipper. Please check that Metro is running.")
    );
  }

  /**
   * Attempts to open the main React DevTools via Flipper.
   * Logs an error if the operation fails.
   */
  openDevTools(): void {
    this.eventEmitter.emit(
      "OPEN_URL",
      "flipper://null/React?device=React%20Native",
      () => this.logger.error("Failed to open Flipper. Please check that Metro is running.")
    );
  }

  /**
   * Returns the last error recorded by the system.
   */
  getLastError(): RNOHError | null {
    return this.lastError;
  }

  /**
   * Sets the last error. Intended for internal use.
   * @internal
   */
  setLastError(error: RNOHError): void {
    this.lastError = error;
  }
}

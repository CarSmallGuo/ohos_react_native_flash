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
import http from '@ohos.net.http';
import { MetroJSBundleProvider } from './JSBundleProvider'

interface DevMenuItem {
  title: string
}

/**
 * @api
 *
 * @brief DevToolsController manages developer tool functionalities for RNOH,
 * including error dialogs, element inspector, dev menu interactions,
 * and opening tools like Flipper or debugger.
 */
export class DevToolsController {
  /**
   * @brief Event emitter for dev tool-related events.
   * Events include reload, error dialogs, loading views,
   * and developer menu actions.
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
   * @brief Logger instance used to record internal DevTools-related logs.
   */
  private logger: RNOHLogger;

  /**
   * @brief The last recorded RNOH error.
   */
  protected lastError: RNOHError | null = null;

  /**
   * @brief Constructs a DevToolsController.
   * @param logger - Logger instance for logging internal events.
   */
  constructor(logger: RNOHLogger) {
    this.logger = logger.clone("DevMenu");
  }

  /**
   * @brief Triggers reload of the current RNInstance.
   * Disables the debugger before reload to avoid lock issues.
   * @param reason - Optional reason for the reload.
   */
  reload(reason: string | undefined = undefined): void {
    DevServerHelper.disableDebugger();
    this.eventEmitter.emit("RELOAD", { reason });
  }

  /**
   * @brief Toggles the element inspector overlay.
   */
  toggleElementInspector(): void {
    this.eventEmitter.emit("TOGGLE_ELEMENT_INSPECTOR");
  }

  /**
   * @brief Emits an event indicating that the dev menu was shown.
   */
  emitDevMenuShown(): void {
    this.eventEmitter.emit("DEV_MENU_SHOWN");
  }

  /**
   * @brief Emits an event when a dev menu item is selected.
   * @param title — title Title of the selected menu item.
   */
  emitDidPressMenuItem(title: string): void {
    this.eventEmitter.emit("DID_PRESS_MENU_ITEM", { title });
  }

  /**
   * @brief Emits an event to dismiss the RNOH error dialog.
   */
  dismissRNOHErrorDialog(): void {
    this.eventEmitter.emit("DISMISS_RNOH_ERROR_DIALOG");
  }

  /**
   * @brief Opens the React DevTools via Flipper.
   * Logs an error if it fails to open.
   */
  async openDevTools(): Promise<any> {
    let httpRequest = http.createHttp();
    try {
      const baseUrlPart = MetroJSBundleProvider.baseUrlPart;
      let response = await httpRequest.request(
        baseUrlPart+ "/json/list",
        {
          method: http.RequestMethod.POST,
          readTimeout: 60000,
          connectTimeout: 60000
        }
      );
      let result = await response.result
      let targets
      if (typeof result ==="string") {
        targets = JSON.parse(result);
      } else if (typeof result === "object" && result!== null) {
        // 如果 result 是对象，先将其转换为字符串再解析
        targets = JSON.parse(JSON.stringify(result));
      } else {
        console.error("无法解析 response.result，因为它既不是字符串也不是对象。");
        return null;
      }
      let id
      if(targets.length === 0) {
        console.error("No connected targets");
      }else if(targets.length === 1){
        id = targets[0].id
      }else {
        console.error("more debug targets available");
      }
      httpRequest.request(
        baseUrlPart + "/open-debugger?target=" + id,
        {
          method: http.RequestMethod.POST,
          // 设置读取超时时间（毫秒）
          readTimeout: 60000,
          // 设置连接超时时间（毫秒）
          connectTimeout: 60000
        }
      );
    } catch (error) {
      console.error("请求失败，错误信息:", error);
    } finally {
      // 销毁请求实例
      httpRequest.destroy();
    }
  }

  /**
   * @brief Returns the last error recorded by the system.
   * @return The last RNOHError or null if none.
   */
  getLastError(): RNOHError | null {
    return this.lastError;
  }

  /**
   * @brief Sets the last error encountered.
   * Intended for internal use only.
   * @param error - The error to record.
   * @internal
   */
  setLastError(error: RNOHError): void {
    this.lastError = error;
  }
}

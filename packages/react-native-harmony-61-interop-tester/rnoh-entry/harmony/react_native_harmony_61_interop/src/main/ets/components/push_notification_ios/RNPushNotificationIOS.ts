// Copyright (c) 2024 Huawei Device Co., Ltd. All rights reserved
// Use of this source code is governed by a MIT license that can be
// found in the LICENSE file.

import {
  AnyThreadTurboModule,
  AnyThreadTurboModuleContext,
} from "@rnoh/react-native-openharmony/ts";
import notificationManager from "@ohos.notificationManager";
import { ConvertUtils } from "./ConvertUtils";
import { RNPushNotificationIOS as GENERATED } from "../../generated/turboModules/RNPushNotificationIOS";

export class RNPushNotificationIOS
  extends AnyThreadTurboModule
  implements GENERATED.Spec
{
  static NAME = GENERATED.NAME;
  utils: ConvertUtils = new ConvertUtils();

  constructor(protected ctx: AnyThreadTurboModuleContext) {
    super(ctx);
  }

  addNotificationRequest(request: GENERATED.NotificationRequest) {
    this.utils.convertNotification(request).then((data) => {
      if (data) {
        notificationManager.publish(data, (err) => {
          if (err) {
            console.error(
              `RNPushNotificationIOS: publish failed, code is ${err.code}, message is ${err.message}`
            );
          }
        });
      } else {
        console.error("RNPushNotificationIOS: publish failed");
      }
    });
  }

  removeDeliveredNotifications(identifiers: string[]) {
    for (let i = 0; i < identifiers.length; i++) {
      let data = identifiers[i];
      let id = parseInt(data);

      notificationManager.cancel(id, (err) => {
        console.error(
          `RNPushNotificationIOS: cancel failed, code is ${err.code}, message is ${err.message}`
        );
      });
    }
  }

  removeAllDeliveredNotifications() {
    notificationManager.cancelAll((err) => {
      if (err) {
        console.error(
          `RNPushNotificationIOS: cancelAll failed, code is ${err.code}, message is ${err.message}`
        );
      }
    });
  }

  setApplicationIconBadgeNumber(badgeNumber: number) {
    notificationManager.setBadgeNumber(badgeNumber, (err) => {
      if (err) {
        console.error(
          `RNPushNotificationIOS: setBadge fail: ${JSON.stringify(err)}`
        );
      }
    });
  }

  getDeliveredNotifications(callback: (result: unknown[]) => void) {
    notificationManager.getActiveNotifications().then((data) => {
      let newArray = this.utils.transformArray(data);
      callback(newArray);
    });
  }

  addListener(): void {}
  removeListeners(): void {}
}

// Copyright (c) 2024 Huawei Device Co., Ltd. All rights reserved
// Use of this source code is governed by a MIT license that can be
// found in the LICENSE file.

import notificationManager from '@ohos.notificationManager';

type NotificationItem = {
  /**
   * identifier of the notification.
   * Required in order to retrieve specific notification.
   */
  id: number;
  /**
   * A short description of the reason for the alert.
   */
  title: string;
  /**
   * The message displayed in the notification alert.
   */
  body: string;
  /**
   * Optional data to be added to the notification
   */
  userInfo?: any;
}

export class ConvertUtils {
  private id?: number;
  private title?: string;
  private subtitle?: string;
  private body?: string;
  private deliverTime?: number;
  private badge?: number;
  private localContent?: notificationManager.NotificationContent;
  private slotType?: notificationManager.SlotType;
  private notificationRequest: notificationManager.NotificationRequest;
  private extraInfo: { [key: string]: any; }

  constructor() {
    this.notificationRequest = {
      content: {}
    };
    this.extraInfo = {};
  }

  convertNotification(request: any): Promise<notificationManager.NotificationRequest> {
    return new Promise((resolve, reject) => {
      try {
        this.getLocalRequest(request);
        resolve(this.notificationRequest);
        this.clearState();
      } catch (err) {
        console.error('Error', err);
        reject(err);
      }
    });
  }

  getLocalRequest(request: any) {
    if (!this.isNullOrUndefined(request.title) && !this.isNullOrUndefined(request.body)) {
      this.title = request.title;
      this.body = request.body;
    } else {
      throw new Error('The parameter cannot be null or undefined');
    }

    this.localContent = this.getContentType(request.subtitle);
    this.notificationRequest = { ...this.notificationRequest, content: this.localContent };

    if (!this.isNullOrUndefined(request.id)) {
      this.id = this.parsePositiveInteger(request.id);
      this.notificationRequest = { ...this.notificationRequest, id: this.id };
    }

    if (!this.isNullOrUndefined(request.fireDate)) {
      const date = new Date(request.fireDate);
      this.deliverTime = date.getTime();
      this.notificationRequest = { ...this.notificationRequest, deliveryTime: this.deliverTime };
    }

    if (!this.isNullOrUndefined(request.badge)) {
      this.badge = request.badge
      this.notificationRequest = { ...this.notificationRequest, badgeNumber: this.badge };
    }

    if (!this.isNullOrUndefined(request.userInfo)) {
      this.convertUserInfo(request.userInfo);
      this.notificationRequest = { ...this.notificationRequest, extraInfo: this.extraInfo };
    }

    if (!this.isNullOrUndefined(request.isSilent)) {
      if (request.isSilent) {
        this.slotType = notificationManager.SlotType.CONTENT_INFORMATION;
        this.notificationRequest = { ...this.notificationRequest, notificationSlotType: this.slotType };
      } else {
        this.slotType = notificationManager.SlotType.SOCIAL_COMMUNICATION;
        this.notificationRequest = { ...this.notificationRequest, notificationSlotType: this.slotType };
      }
    } else {
      this.slotType = notificationManager.SlotType.SERVICE_INFORMATION;
      this.notificationRequest = { ...this.notificationRequest, notificationSlotType: this.slotType };
    }

    if (!this.isNullOrUndefined(request.repeats)) {
      this.notificationRequest = { ...this.notificationRequest, isAlertOnce: !request.repeats };
    }
  }

  isNullOrUndefined(value: any): boolean {
    return value === null || value === undefined || value === "";
  }

  stringToAsciiArray(str: string): number[] {
    return str.split('').map((char) => char.charCodeAt(0));
  }

  parsePositiveInteger(str: string): number {
    let num = parseInt(str);
    if (!isNaN(num) && num > 0 && num.toString() === str) {
      return num;
    }
    let asciiCodes = this.stringToAsciiArray(str)
    num = asciiCodes.length + asciiCodes[0] + asciiCodes[asciiCodes.length - 1];
    return num;
  }

  convertUserInfo(obj: object) {
    Object.keys(obj).forEach(key => {
      this.extraInfo[key] = String(obj[key]);
    });
  }

  clearState() {
    this.id = undefined;
    this.title = undefined;
    this.subtitle = undefined;
    this.body = undefined;
    this.deliverTime = undefined;
    this.badge = undefined;
    this.localContent = undefined;
    this.slotType = undefined;
    this.extraInfo = {};
    this.notificationRequest = {
      content: undefined
    }
  }

  getContentType(subtitle: string): notificationManager.NotificationContent {
    if (subtitle) {
      this.subtitle = subtitle;
      return {
        notificationContentType: notificationManager.ContentType.NOTIFICATION_CONTENT_MULTILINE,
        multiLine: {
          title: this.title,
          text: this.body,
          briefText: this.subtitle,
          longTitle: this.title,
          lines: [this.subtitle, this.body]
        }
      }
    } else {
      return {
        notificationContentType: notificationManager.ContentType.NOTIFICATION_CONTENT_BASIC_TEXT,
        normal: {
          title: this.title,
          text: this.body,
        }
      }
    }
  }

  transformArray(items: notificationManager.NotificationRequest[]): NotificationItem[] {
    return items.reduce((acc, item) => {
      const content = item.content.multiLine ?? item.content.normal;
      acc.push({
        id: item.id,
        title: content?.title,
        body: content?.text,
        userInfo: item.extraInfo
      });
      return acc;
    }, [] as NotificationItem[]);
  }
}

/*
 * Copyright (C) 2024. Huawei Technologies Co., Ltd.
 * SPDX-License-Identifier: MIT License
 *
 * Permission is hereby granted, free of charge, to any person obtaining a copy
 * of this software and associated documentation files (the "Software"), to deal
 * in the Software without restriction, including without limitation the rights
 * to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
 * copies of the Software, and to permit persons to whom the Software is
 * furnished to do so, subject to the following conditions:
 *
 * The above copyright notice and this permission notice shall be included in all
 * copies or substantial portions of the Software.
 *
 * THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
 * IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
 * FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
 * AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
 * LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
 * OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
 * SOFTWARE.
 */
import webSocket from '@ohos.net.webSocket';
import { RNOHError } from './ts';

type OnMessageCallback = (message: string | ArrayBuffer) => void;
type OnDisconnectedCallback = (err: unknown) => void;

const RECONNECT_DELAY_MS: number = 2000;

interface ReconnectingWebSocketOptions {
  onMessage: OnMessageCallback,
  onDisconnected?: OnDisconnectedCallback,
}

export class ReconnectingWebSocket {
  private ws: webSocket.WebSocket | undefined
  private closed: boolean = false
  private onMessage?: OnMessageCallback
  private onDisconnected?: OnDisconnectedCallback

  constructor(
    private url: string,
    options: ReconnectingWebSocketOptions) {
    this.onMessage = options.onMessage;
    this.onDisconnected = options.onDisconnected;
    this.connect();
  }

  public sendMessage(message: string | ArrayBuffer) {
    if (!this.ws) {
      throw new RNOHError({ whatHappened: "WebSocket is disconnected", howCanItBeFixed: [] });
    }
    this.ws.send(message);
  }

  public close() {
    this.closed = true;
    this.onMessage = undefined;
    this.ws?.close({
      code: 1000,
      reason: "End of session",
    }, this.onDisconnected);
    this.ws = undefined;
  }

  private connect() {
    const ws = webSocket.createWebSocket();
    ws.connect(this.url, (err, connected) => {
      this.ws = ws;
    });
    ws.on("error", (err) => {
      this.onClosed(err)
    });
    ws.on("message", (_err, data) => this.onMessage?.(data));
  }

  private reconnect() {
    if (this.closed) {
      throw new RNOHError({ whatHappened: "Can't reconnect a closed ReconnectingWebSocket", howCanItBeFixed: [] });
    }

    setTimeout(() => {
      if (!this.closed) {
        this.connect()
      }
    }, RECONNECT_DELAY_MS);
  }

  private onClosed(err: unknown) {
    this.ws = undefined;
    if (!this.closed) {
      this.onDisconnected?.(err);
      this.reconnect();
    }
  }
}
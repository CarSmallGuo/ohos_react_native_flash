/**
 * Copyright (c) 2024 Huawei Technologies Co., Ltd.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

import http from '@ohos.net.http';
import { process } from '@kit.ArkTS';
import { webview } from '@kit.ArkWeb';
import type { RNOHLogger } from '../RNOH/RNOHLogger';
import type { UITaskRunnable, UITaskRunner } from '../RNOH/UITaskRunner';
import { mergeObjects } from './utils'
import {
  HttpErrorResponse,
  HttpResponse,
  RequestInterceptor,
  RequestOptions,
  ResponseInterceptor,
  RequestHandle,
  HttpClient,
} from './types';

interface DefaultHttpClientDependencies {
  baseRequestOptions?: RequestOptions;
  responseInterceptors?: ResponseInterceptor[];
  requestInterceptors?: RequestInterceptor[];
  logger?: RNOHLogger;
  uiTaskRunner?: UITaskRunner;
}

type Headers = Record<string, Object>;

@Sendable class InitializeWebEngineRunnable implements UITaskRunnable {
  run() {
    webview.WebviewController.initializeWebEngine();
  }
}

export class DefaultHttpClient implements HttpClient {
  protected responseInterceptors: ResponseInterceptor[];
  protected requestInterceptors: RequestInterceptor[];
  protected baseRequestOptions: RequestOptions;
  private logger: RNOHLogger | undefined;
  private uiTaskRunner: UITaskRunner | undefined;
  private static isWebEngineInit: boolean = false;

  constructor(deps: DefaultHttpClientDependencies = {}) {
    this.baseRequestOptions = deps.baseRequestOptions ?? {};
    this.responseInterceptors = deps.responseInterceptors ?? [];
    this.requestInterceptors = deps.requestInterceptors ?? [];
    this.logger = deps.logger?.clone('DefaultHttpClient') ?? undefined;
    this.uiTaskRunner = deps.uiTaskRunner ?? undefined;
  }

  private async maybeInitWebEngine() {
    if (DefaultHttpClient.isWebEngineInit) {
      return;
    }
    if (process.pid !== process.tid && this.uiTaskRunner) {
      await this.uiTaskRunner.run(this.uiTaskRunner.createTask(new InitializeWebEngineRunnable(), undefined));
    }
    DefaultHttpClient.isWebEngineInit = true;
  }

  private async fetchCookies(url: string): Promise<string> {
    await this.maybeInitWebEngine();
    const cookies = webview.WebCookieManager.fetchCookieSync(url);
    return cookies;
  }

  private async setCookiesFromHeaders(url: string, headers: Headers) {
    const cookieHeaders = headers['set-cookie'] as Array<string>;
    if (!cookieHeaders) {
      return;
    }
    await this.maybeInitWebEngine();
    // each cookie has to be set separately because of a bug which happens when setting multiple cookies at once
    for (const cookie of cookieHeaders) {
      try {
        webview.WebCookieManager.configCookieSync(url, cookie)
      } catch (err) {
        this.logger?.error("ConfigCookieSync Error, Cookie: " + JSON.stringify(cookie));
      }
    }
    webview.WebCookieManager.saveCookieAsync();
  }

  async clearCookies(): Promise<boolean> {
    await this.maybeInitWebEngine();
    const didDeleteAnyCookies = webview.WebCookieManager.existCookie();
    await webview.WebCookieManager.clearAllCookies();
    return didDeleteAnyCookies;
  }

  addResponseInterceptor(interceptor: ResponseInterceptor) {
    this.responseInterceptors.push(interceptor);
  }

  addRequestInterceptor(interceptor: RequestInterceptor) {
    this.requestInterceptors.push(interceptor);
  }

  sendRequest(url: string, requestOptions: RequestOptions): RequestHandle {
    const httpRequest = http.createHttp();
    let timeoutId: number = 0;
    const cleanup = () => {
      httpRequest.destroy();
      clearTimeout(timeoutId);
    }
    const promise: Promise<HttpResponse> = new Promise(async (resolve, reject) => {

      let headers: Headers;
      let resultBody: ArrayBuffer;
      let responseCode: number;

      let currentLength = 0;
      let totalLength: null | number = null;
      const dataChunks: ArrayBuffer[] = [];

      const maybeResolve = () => {
        if (resultBody != undefined && headers != undefined && responseCode != undefined) {
          let response: HttpResponse = {
            statusCode: responseCode,
            headers: headers,
            body: resultBody
          }
          for (const interceptor of this.responseInterceptors) {
            if (interceptor.shouldIntercept(url, response)) {
              response = interceptor.intercept(url, response)
            }
          }
          resolve(response);
          cleanup();
        }
      }

      let finalRequestOptions: RequestOptions = mergeObjects(this.baseRequestOptions, requestOptions);
      if (finalRequestOptions.timeout) {
        timeoutId = setTimeout(() => {
          httpRequest.destroy();
          reject({ timeout: true, statusCode: 0, error: Error('Request timeout.') })
        }, finalRequestOptions.timeout)
      }

      for (const interceptor of this.requestInterceptors) {
        if (interceptor.shouldIntercept(url, finalRequestOptions)) {
          const result = interceptor.intercept(url, finalRequestOptions);
          finalRequestOptions = result.requestOptions;
        }
      }

      if (requestOptions.handleCookies) {
        const cookies = await this.fetchCookies(url);
        const cookiesForHeader = cookies.replace(/,/g, ';');
        if (!requestOptions.header) {
          return;
        }
        if (requestOptions.header["cookie"]) {
          requestOptions.header["cookie"] += "; " + cookiesForHeader;
        } else {
          requestOptions.header["cookie"] = cookiesForHeader;
        }
      }

      httpRequest.once('headersReceive', (data: Object) => {
        headers = data as Headers;
        totalLength = (headers['content-length'] as number) ?? -1;
        this.setCookiesFromHeaders(url, headers);
        maybeResolve();
      })

      httpRequest.on('dataReceive', (chunk) => {
        dataChunks.push(chunk);
        currentLength += chunk.byteLength;
        if (requestOptions.onReceiveProgress) {
          requestOptions.onReceiveProgress({
            totalLength: totalLength,
            lengthReceived: currentLength,
            bitsReceived: chunk,
          })
        }
      })

      httpRequest.on('dataSendProgress', (progress) => {
        if (requestOptions.onSendProgress) {
          requestOptions.onSendProgress(
            {
              totalLength: progress.totalSize,
              lengthSent: progress.sendSize
            }
          )
        }
      })

      httpRequest.on('dataEnd', () => {
        const totalLength = dataChunks.map(chunk => chunk.byteLength).reduce((acc, length) => acc + length, 0);
        const data = new Uint8Array(totalLength);
        let offset = 0;
        for (const chunk of dataChunks) {
          const chunkArray = new Uint8Array(chunk);
          data.set(chunkArray, offset);
          offset += chunk.byteLength;
        }
        resultBody = data.buffer as ArrayBuffer;
        maybeResolve();
      })

      try {
        httpRequest.requestInStream(
          url,
          finalRequestOptions,
          (err, data) => {
            responseCode = data;
            if (err) {
              if (err.code === 201) {
                this.logger?.clone('requestInStream').error('Permission denied. Check if \'ohos.permission.INTERNET\' has been granted');
              }
              cleanup();
              reject({
                error: err,
                statusCode: responseCode ?? 0
              } as HttpErrorResponse);
            } else {
              maybeResolve();
            }
          }
        );
      } catch (err) {
        cleanup();
        reject({
          error: err,
          statusCode: 0
        } as HttpErrorResponse);
      }

    });

    const cancel = cleanup;

    return { cancel, promise };
  }
}

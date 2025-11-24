/**
 * Created on 2025/9/11
 */
package reactnative_ohcj.HttpClient

import ohos.net.http

// TODO
public type RequestOptions = http.HttpRequestOptions

//export type RequestOptions = http.HttpRequestOptions & {
//  handleCookies?: boolean,
//  timeout?: number //in ms, maximum time the whole request can take
//  onReceiveProgress?: (receiveProgress: ReceivingProgress) => void,
//  onSendProgress?: (sendProgress: SendingProgress) => void
//}

public abstract class HttpResponse {
    public var statusCode: Int64
    public var headers: String
    public var body: String

    public init(statusCode: Int64, headers: String, body: String) {
        this.statusCode = statusCode
        this.headers = headers
        this.body = body
    }
}

public interface ResponseInterceptor {
  func shouldIntercept(url: String, response: HttpResponse): Bool

  func intercept(url: String, response: HttpResponse): HttpResponse
}
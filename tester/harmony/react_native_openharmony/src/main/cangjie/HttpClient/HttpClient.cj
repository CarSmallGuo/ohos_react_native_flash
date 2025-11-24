/**
 * Created on 2025/9/11
 */
package reactnative_ohcj.HttpClient

public interface HttpClient {
//    func addResponseInterceptor(interceptor: ResponseInterceptor);
//
//    func addRequestInterceptor(interceptor: RequestInterceptor)

    func sendRequest(url: String, requestOptions: RequestOptions): Unit

//    func sendRequest(url: String, requestOptions: RequestOptions): {
//        cancel: CancelRequestCallback,
//        promise: Promise<HttpResponse>
//    },

    //func clearCookies(): Promise<boolean>;
}


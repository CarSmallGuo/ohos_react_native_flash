/**
 * Created on 2025/9/11
 */
package reactnative_ohcj.RNOHCorePackage.turboModules.Networking

//import std.collection.{ArrayList, HashMap}
//import ohos.net.http.*
////import ohos.util.*
//
//import encoding.json.*
//
//import reactnative_ohcj.RNOH.*
//import reactnative_ohcj.HttpClient.*
//
//public abstract class Query {
//     var method: String
//     var url: String
//     var data: JsonObject
//     var headers: JsonObject
////  var responseType: ResponseType,
////  var incrementalUpdates: boolean,
////  var timeout: number,
////  var withCredentials: Bool,
//    public init(method: String, url: String, data: JsonObject, headers: JsonObject) {
//        this.method = method
//        this.url = url
//        this.data = data
//        this.headers = headers
//    }
//}
//
//public interface RequestBodyHandler {
//    func  supports(data: JsonObject): Bool;
//    func handleRequest(data: { blob: BlobMetadata }, contentType?: string) => {
//    body: string | ArrayBuffer | Object,
//    contentType?: string
//  };
//}
//
//public interface ResponseBodyHandler {
////  supports: (responseType: ResponseType) => boolean,
////  handleResponse: (response: string | Object | ArrayBuffer) => BlobMetadata
//}
//
//public interface UriHandler {
//  func supports(query: Query): Bool;
//  func fetch (query: Query): Unit //Promise<Object>;
//}
//
//type CancelRequestCallback = Any // TODO
//
//public class NetworkingTurboModule <: AnyThreadTurboModule {
//    public static let NAME = "Networking"
//    // private networkEventDispatcher: NetworkEventsDispatcher = NetworkEventsDispatcher()
//
//    // private let base64Helper = util.Base64Helper() // 暂时不需要，后续使用stdx的base64工具类
//    private let uriHandlers = ArrayList<UriHandler>()
//    private let requestCancellersById =  HashMap<Int64, CancelRequestCallback>()
//    private var nextId: Int64 = 0
//
//    private let requestBodyHandlers = ArrayList<RequestBodyHandler>();
//    private let responseBodyHandlers = ArrayList<ResponseBodyHandler>();
//
//    init(ctx: AnyThreadTurboModuleContext) {
//        super(ctx)
//    }
//
//    public func  addUriHandler(handler: UriHandler) {
//        this.uriHandlers.append(handler);
//    }
//
//    public func  removeUriHandler(handler: UriHandler) {
//        //this.uriHandlers.remove(handler);
//    }
//
//    public func addRequestBodyHandler(handler: RequestBodyHandler) {
//        this.requestBodyHandlers.append(handler)
//    }
//
//    public func removeRequestBodyHandler(handler: RequestBodyHandler) {
//        //this.requestBodyHandlers.remove(handler)
//    }
//
//    public func addResponseBodyHandler(handler: ResponseBodyHandler) {
//        this.responseBodyHandlers.append(handler)
//    }
//
//    public func removeResponseBodyHandler(handler: ResponseBodyHandler) {
//        //this.responseBodyHandlers.remove(handler)
//    }
//
//    public func decodeBufferToText(buf: Array<Byte>): String {
////        const textDecoder = util.TextDecoder.create();
////        const byteArray = new Uint8Array(buf);
////        return textDecoder.decodeWithStream(byteArray, { stream: false });
//        return String.fromUtf8(buf)
//    }
//
////    async encodeResponse(response: string | Object | ArrayBuffer, responseType: ResponseType): Promise<string | Object> {
////    if (responseType === 'text') {
////      if (typeof response === 'string') {
////        return response;
////      } else if (response instanceof ArrayBuffer) {
////        return this.decodeBufferToText(response);
////      } else {
////        // NOTE: Object responses have been long deprecated in Ark, we don't expect them here
////        throw new Error("INTERNAL: unexpected Object http response");
////      }
////    } else if (responseType === 'base64') {
////      let byteArray: Uint8Array;
////      if (typeof response === 'string') {
////        const textEncoder = new util.TextEncoder();
////        byteArray = textEncoder.encodeInto(response);
////      } else if (response instanceof ArrayBuffer) {
////        byteArray = new Uint8Array(response);
////      } else {
////        throw new Error("INTERNAL: unexpected Object http response");
////      }
////      return this.base64Helper.encodeToString(byteArray);
////    }
////
////    throw new Error("Unsupported query response type");
////  }
//
////      private func encodeBody(data: Object): string | ArrayBuffer | Object | undefined {
////    if ('trackingName' in data) {
////      delete data.trackingName;
////    }
////    if ('string' in data) {
////      return data.string as string
////    }
////    if ('base64' in data) {
////      const base64 = data.base64 as string;
////      const textEncoder = new util.TextEncoder();
////      const byteArray = textEncoder.encodeInto(base64);
////      return byteArray.buffer;
////    }
////    if (Object.keys(data).length === 0) {
////      return undefined;
////    }
////    return data;
////  }
//
////      private encodeFormData(jsFormData: JsFormData): Array<http.MultiFormData> {
////    const formData = jsFormData.formData.map((jsFormPart: JsFormPart): http.MultiFormData => {
////      const contentType = jsFormPart.headers['content-type'] ?? 'text/plain'
////      return {
////        name: jsFormPart.fieldName,
////        contentType: contentType,
////        data: jsFormPart.string,
////        filePath: jsFormPart.uri,
////        remoteFileName: jsFormPart.name,
////      }
////    })
////    return formData;
////  }
//
////      async clearCookies(callback: (didDeleteAnyCookies: boolean) => void) {
////    const didDeleteAnyCookies = await this.ctx.httpClient.clearCookies();
////    callback(didDeleteAnyCookies);
////  }
//
////      private func isEncodedURI(str: String): bool {
//////        try {
////            let decodedStr = decodeURI(str);
////            return decodedStr !== str;
//////        } catch (_: Exception) {
//////            return false;
//////        }
////    }
////
////    private func getEncodedURI(str: String): String {
////        if (this.isEncodedURI(str)) {
////            return str;
////        }
////        return str.replace(/[\u4e00-\u9fa5]/g, (char) => encodeURIComponent(char));
////    }
//
//    func sendRequest(query: Query, onRequestRegistered: (requestId: Int64) -> Unit) {
//        const httpClient = this.ctx.httpClient;
//        const requestId = this.createId();
//        onRequestRegistered(requestId);
//        for ( handler in this.uriHandlers) {
//            if (handler.supports(query)) {
//                try {
//                    let response = handler.fetch(query);
////                    this.networkEventDispatcher.dispatchDidReceiveNetworkResponse(requestId, 200, {}, query.url)
////                    this.networkEventDispatcher.dispatchDidReceiveNetworkData(requestId, response);
////                    this.networkEventDispatcher.dispatchDidCompleteNetworkResponse(requestId);
//                } catch (e: Exception) {
//                    // this.networkEventDispatcher.dispatchDidReceiveNetworkResponse(requestId, 400, {},query.url)
//                    // this.networkEventDispatcher.dispatchDidCompleteNetworkResponseWithError(requestId, error.toString(), false);
//                }
//                return;
//            }
//        }
//
//        var requestBodyHandler: ?RequestBodyHandler = Option<RequestBodyHandler>.None
//        if (query.data.size() != 0) {
//            for ( handler in this.requestBodyHandlers) {
//                if (handler.supports(query.data)) {
//                    requestBodyHandler = handler;
//                    break;
//                }
//            }
//        }
//
//        var extraData: String = String();
//        let headers: JsonObject = query.headers;
//        let multiFormDataList = ArrayList<MultiFormData>()
//
//        if (let Some(requestBodyHandler) <- requestBodyHandler) {
//            let requestData = requestBodyHandler.handleRequest(query.data as { blob: BlobMetadata }, query.responseType);
//            extraData = requestData.body;
//            headers['Content-Type'] = requestData.contentType;
//        } else if (query.data.cointains('formData')) {
//            headers['Content-Type'] = 'multipart/form-data'
//            multiFormDataList = this.encodeFormData(query.data as JsFormData);
//        } else {
//            extraData = this.encodeBody(query.data);
//        }
//    let onReceiveProgress: (receiveProgress: ReceivingProgress) => void | null = null;
//
//    if (query.incrementalUpdates) {
//      if (query.responseType === 'text') {
//        const textDecoder = util.TextDecoder.create('utf-8');
//        onReceiveProgress = (receiveProgress: ReceivingProgress) => {
//          const uintArray = new Uint8Array(receiveProgress.bitsReceived);
//          const decodedStr = textDecoder.decodeWithStream(uintArray,
//            { stream: true }); //we want to carry over bytes from incomplete characters
//          this.networkEventDispatcher.dispatchDidReceiveNetworkIncrementalData(requestId, decodedStr,
//            receiveProgress.lengthReceived, receiveProgress.totalLength)
//        }
//      } else {
//        onReceiveProgress = (partialProgress: ReceivingProgress) => {
//          this.networkEventDispatcher.dispatchDidReceiveNetworkDataProgress(requestId, partialProgress.lengthReceived,
//            partialProgress.totalLength)
//        }
//      }
//    }
//
//    let onSendProgress = (sendProgress: SendingProgress) => {
//      this.networkEventDispatcher.dispatchDidSendNetworkData(requestId, sendProgress.lengthSent,
//        sendProgress.totalLength)
//    };
//
//    const { cancel, promise } = httpClient.sendRequest(this.getEncodedURI(query.url),
//      {
//        method: this.REQUEST_METHOD_BY_NAME[query.method],
//        header: query.headers,
//        extraData: extraData,
//        timeout: query.timeout,
//        multiFormDataList: multiFormDataList,
//        onReceiveProgress: onReceiveProgress,
//        onSendProgress: onSendProgress,
//        handleCookies: query.withCredentials,
//      },)
//    this.requestCancellersById.set(requestId, cancel);
//
//    promise.then(async (httpResponse) => {
//      this.networkEventDispatcher.dispatchDidReceiveNetworkResponse(requestId, httpResponse.statusCode,
//        httpResponse.headers, query.url);
//      if (this.requestCancellersById[requestId]) {
//        this.requestCancellersById.delete(requestId);
//      }
//      for (const handler of this.responseBodyHandlers) {
//        if (handler.supports(query.responseType)) {
//          this.networkEventDispatcher.dispatchDidReceiveNetworkData(requestId,
//            handler.handleResponse(httpResponse.body));
//          this.networkEventDispatcher.dispatchDidCompleteNetworkResponse(requestId);
//          return;
//        }
//      }
//      this.networkEventDispatcher.dispatchDidReceiveNetworkData(requestId,
//        await this.encodeResponse(httpResponse.body, query.responseType));
//      this.networkEventDispatcher.dispatchDidCompleteNetworkResponse(requestId);
//    }).catch((errorResponse: HttpErrorResponse) => {
//      this.networkEventDispatcher.dispatchDidReceiveNetworkResponse(requestId, errorResponse.statusCode || 0, {},
//        query.url)
//      this.networkEventDispatcher.dispatchDidCompleteNetworkResponseWithError(requestId,
//        errorResponse.error.toString(), errorResponse.timeout ?? false);
//      if (this.requestCancellersById[requestId]) {
//        this.requestCancellersById.delete(requestId);
//      }
//    });
//
//
//  }
//
//    private func createId(): Int64 {
//        this.nextId++
//        return this.nextId
//    }
//}
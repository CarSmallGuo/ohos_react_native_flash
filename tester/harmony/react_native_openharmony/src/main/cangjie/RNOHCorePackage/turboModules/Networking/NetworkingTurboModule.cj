/**
 * Created on 2025/9/11
 */
package reactnative_ohcj.RNOHCorePackage.turboModules.Networking

import std.collection.{ArrayList, HashMap}
import net.http.*
import encoding.json.*
import reactnative_ohcj.RNOH.*

foreign {
 func set_callback_of_turboCreater(creator: CFunc<(Int64) -> Unit>): Unit
 func set_callback_of_turboDestoryer(creator: CFunc<(Int64) -> Unit>): Unit
 func set_callback_of_sendResquest(sendRequest: CFunc<(Int64, CString) -> Unit>): Unit
 func set_callback_of_abortRequest(abortRequest: CFunc<(Int64, Int64) -> Unit>): Unit
 func set_callback_of_clearCookies(clearCookies: CFunc<(Int64) -> Unit>): Unit
}

let moduleholder = HashMap<Int64, NetworkingTurboModule>()

@C
func createTurboMudule(id: Int64): Unit {
    let module = NetworkingTurboModule()
    moduleholder.put(id, module)
    return
}

@C
func destoryTurboMudule(id: Int64): Unit {
    moduleholder.remove(id) // let GC do it's work
    return
}

@C
func sendRequest(id: Int64, request: CString): Unit {
    if (let Some(instance) <- moduleholder.get(id)) {
        //instance.sendRequest()
    } else {

    }
}

public func networkingTurboModuleInit(): Unit {
    unsafe {
        set_callback_of_turboCreater(createTurboMudule)
        set_callback_of_turboDestoryer(destoryTurboMudule)
    }
}

public abstract class Query {
     var method: String
     var url: String
     var data: JsonObject
     var headers: JsonObject
//  var responseType: ResponseType,
//  var incrementalUpdates: boolean,
//  var timeout: number,
//  var withCredentials: Bool,
    public init(method: String, url: String, data: JsonObject, headers: JsonObject) {
        this.method = method
        this.url = url
        this.data = data
        this.headers = headers
    }
}

public interface RequestBodyHandler {
//    func  supports(data: JsonObject): Bool;
//    func handleRequest(data: { blob: BlobMetadata }, contentType?: string) => {
//    body: string | ArrayBuffer | Object,
//    contentType?: string
//  };
}

public interface ResponseBodyHandler {
//  supports: (responseType: ResponseType) => boolean,
//  handleResponse: (response: string | Object | ArrayBuffer) => BlobMetadata
}

public interface UriHandler {
  func supports(query: Query): Bool;
  func fetch (query: Query): Unit //Promise<Object>;
}

type CancelRequestCallback = Any // TODO

public class NetworkingTurboModule {
    public static let NAME = "Networking"

    // private networkEventDispatcher: NetworkEventsDispatcher = NetworkEventsDispatcher()
    // private let base64Helper = util.Base64Helper() // 暂时不需要，后续使用stdx的base64工具类

    private let uriHandlers = ArrayList<UriHandler>()
    private let requestCancellersById =  HashMap<Int64, CancelRequestCallback>()
    private var nextId: Int64 = 0

    private let requestBodyHandlers = ArrayList<RequestBodyHandler>();
    private let responseBodyHandlers = ArrayList<ResponseBodyHandler>();

    private let client: Client
    //private let cookie: CookieJar

    init() {
        //super(ctx)
        //this.cookie =
        this.client = ClientBuilder().build()
    }

    func sendRequest(query: Query, onRequestRegistered: (requestId: Int64) -> Unit) {

    }

    private func createId(): Int64 {
        this.nextId++
        return this.nextId
    }
}
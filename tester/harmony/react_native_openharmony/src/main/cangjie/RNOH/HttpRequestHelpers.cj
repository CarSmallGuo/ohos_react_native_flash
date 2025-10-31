/**
 * Created on 2025/10/14
 */
package reactnative_ohcj.RNOH

import std.collection.*
import ohos.net.http.*
import std.sync.*
import std.time.*
import ohos.hilog.*

public struct FetchOptions {
    let headers: ?HashMap<String, String>
    let usingCache: ?Bool

    public init(headers: ?HashMap<String, String>, usingCache: ?Bool) {
        this.headers = headers
        this.usingCache = usingCache
    }
}

public class FetchResult {
    public var headers: ?HashMap<String, String>
    public var result: ?Array<Byte>
    public var responseCode: ?UInt32

    public init(headers: ?HashMap<String, String>, result: ?Array<Byte>, responseCode: ?UInt32) {
        this.headers = headers
        this.result = result
        this.responseCode = responseCode
    }

    public init() {
        headers = None
        result = None
        responseCode = None
    }

    public prop resolved: Bool {
        get() {
            return headers.isSome() && result.isSome() && responseCode.isSome()
        }
    }
}

// Blocked
public func fetchDataFromUrl(url: String, options!: FetchOptions = FetchOptions(None, true)): FetchResult {
    let httpRequest = createHttp()
    let dataChunks = ArrayList<Byte>()
    let result = FetchResult()
    let Semp = Semaphore(1)
    Semp.acquire(amount: 1)

    // var result = Array<Byte>()
    // var headers: ?HashMap<String, String> = None
    // var responseCode: ?UInt32 = None
    let startTime = DateTime.now()

    func cleanUp() {
        httpRequest.destroy()
    }

    func maybeResolve() {
        if (result.resolved) {
            let endTime = DateTime.now()
            Hilog.error(0, "fetchDataFromUrl", "[fetchDataFromUrl] - [maybeResolve] prefetch time: ${endTime - startTime}")
            Semp.release(amount: 1)
            cleanUp();
        }
    }

    httpRequest.onHeadersReceive(
        {
            data =>
            result.headers = data
            maybeResolve()
        }
    )

    httpRequest.onDataReceive({
        data => dataChunks.add(all: data)
    })

    httpRequest.onDataEnd(
        {
            =>
            result.result = unsafe { dataChunks.getRawArray()[0..dataChunks.size] }
            maybeResolve();
        }
    );

    try {
        httpRequest.requestInStream(
            url,
            {
                err, code =>
                result.responseCode = code
                if (err.isSome()) {
                    // reject(new Error(`Couldn't fetch data from ${url}, ${err.message}`));
                    cleanUp();
                } else {
                    maybeResolve();
                }
            },
            options: HttpRequestOptions(
                header: options.headers,
                usingCache: options.usingCache.getOrThrow()
            )
        )
    } catch (err: Exception) {
        // reject(new Error(`Couldn't fetch data from ${url}, ${err.message}`));
        // cleanUp();
        throw err
    }
    // 等待执行结果
    Semp.acquire(amount: 1)
    let endTime = DateTime.now()
    Hilog.error(0, "fetchDataFromUrl", "[fetchDataFromUrl] - [end] prefetch time: ${endTime - startTime}")

    return result
}

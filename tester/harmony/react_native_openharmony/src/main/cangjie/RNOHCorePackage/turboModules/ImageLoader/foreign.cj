/*
 * Copyright (c) 2024 Huawei Technologies Co., Ltd.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE-MIT file in the root directory of this source tree.
 */
package reactnative_ohcj.RNOHCorePackage.turboModules.ImageLoader

type PromiseHolder = CPointer<Unit>

foreign {
    // 注册回调函数的接口
    func registerGetSizeCallback(callback: CFunc<(PromiseHolder, CString) -> Unit>): Unit
    func registerGetSizeWithHeadersCallback(callback: CFunc<(PromiseHolder, CString, CString) -> Unit>): Unit
    func registerPrefetchImageCallback(callback: CFunc<(PromiseHolder, CString, Int64) -> Unit>): Unit
    func registerAbortPrefetchCallback(callback: CFunc<(PromiseHolder, Int64) -> Unit>): Unit
    func registerQueryCacheCallback(callback: CFunc<(PromiseHolder, CString) -> Unit>): Unit

    func CJ_PromiseResolve_ImageSize(promise: PromiseHolder, value: ImageSize): Unit
}
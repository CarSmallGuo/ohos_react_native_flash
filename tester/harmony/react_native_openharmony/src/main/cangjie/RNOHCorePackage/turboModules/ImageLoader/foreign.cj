/*
 * Copyright (c) 2024 Huawei Technologies Co., Ltd.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE-MIT file in the root directory of this source tree.
 */

package reactnative_ohcj.RNOHCorePackage.turboModules.ImageLoader

foreign {
    // 注册回调函数的接口
    func registerGetSizeCallback(callback: CFunc<(CString) -> ImageSize>): Unit
    func registerGetSizeWithHeadersCallback(callback: CFunc<(CString, CString) -> ImageSize>): Unit
    func registerPrefetchImageCallback(callback: CFunc<(CPointer<Unit>, CString, Int64) -> Bool>): Unit
    func registerAbortPrefetchCallback(callback: CFunc<(Int64) -> Unit>): Unit
    func registerQueryCacheCallback(callback: CFunc<(CString) -> CPointer<Byte>>): Unit

    func promiseCallBack(promise: CPointer<Unit>, value: Bool): Unit
}
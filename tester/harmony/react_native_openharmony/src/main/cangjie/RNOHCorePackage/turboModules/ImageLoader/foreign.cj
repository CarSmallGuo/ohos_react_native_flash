/*
 * Copyright (c) 2024 Huawei Technologies Co., Ltd.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE-MIT file in the root directory of this source tree.
 */

package reactnative_ohcj.RNOHCorePackage.turboModules.ImageLoader

import reactnative_ohcj.Bridging.*

foreign {
    // 注册回调函数的接口
    func registerGetSizeCallback(callback: CFunc<(JsiRuntime, CString, JsiPromise) -> Unit>): Unit
    func registerGetSizeWithHeadersCallback(callback: CFunc<(JsiRuntime, CString, CString, JsiPromise) -> Unit>): Unit
    func registerPrefetchImageCallback(callback: CFunc<(JsiRuntime, CString, JsiPromise) -> Unit>): Unit
    func registerAbortPrefetchCallback(callback: CFunc<(JsiRuntime, Int64, JsiPromise) -> Unit>): Unit
    func registerPrefetchImageWithMetadataCallback(callback: CFunc<(JsiRuntime, CString, CString, JsiPromise) -> Unit>): Unit
    func registerQueryCacheCallback(callback: CFunc<(JsiRuntime, CString, JsiPromise) -> Unit>): Unit
}
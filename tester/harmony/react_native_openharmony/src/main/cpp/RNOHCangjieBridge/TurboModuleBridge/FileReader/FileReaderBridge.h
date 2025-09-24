/*
 * Copyright (c) 2024 Huawei Technologies Co., Ltd.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE-MIT file in the root directory of this source tree.
 */
#pragma once

#include <jsi/jsi.h>
#include <ReactCommon/TurboModule.h>
#include <../../RNOHCangjieBridge/Promise4cj.h>

using namespace facebook;

namespace rnoh {
namespace cangjie {


/**
 * FileReaderBridge 命名空间，包含 FileReader 相关的桥接函数
 */
namespace FileReaderBridge {
    
    /**
     * 读取文件内容为文本
     * 
     * @param rt JSI 运行时环境
     * @param turboModule TurboModule 实例
     * @param args 方法参数数组
     * @param count 参数数量
     * @return Promise 对象，表示异步操作的结果
     */
    jsi::Value readAsText(
        jsi::Runtime& rt,
        react::TurboModule& turboModule,
        const jsi::Value* args,
        size_t count);
    
} // namespace FileReaderBridge

} // namespace cangjie
} // namespace rnoh

extern "C" {
 struct BlobMetadata {
    const char* blobId;
    long long offset;
    long long size;
    const char * name;
    const char* type;
    long long lastModified;
};


// 定义回调函数类型
typedef char* (*ReadAsTextCallback)(const BlobMetadata args, JsiPromise promise);

// 注册回调函数的接口
extern "C" void registerReadAsTextCallback(ReadAsTextCallback callback);

// 提供给外部调用的C接口
extern "C" void readAsText(const BlobMetadata args, JsiPromise promise);
}
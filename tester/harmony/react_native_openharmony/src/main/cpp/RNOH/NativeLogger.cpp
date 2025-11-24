/**
 * Copyright (c) 2024 Huawei Technologies Co., Ltd.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE-MIT file in the root directory of this source tree.
 */

#include "NativeLogger.h"
#include <hilog/log.h>

#define LOG_DOMAIN 0xBEEF
#define LOG_TAG "#RNOH_JS"
#define LOG_PATTERN "__█__ %{public}s"

#include <stdio.h>
#include <time.h>  // 用于时间相关函数

#include "../../cangjie/cangjie_bridge/test_bridge.h"

extern "C" {
    void test_hiLogOfCJ(const char* data);
}

void rnoh::nativeLogger(const std::string& message, unsigned int logLevel) {
    
    clock_t start, end;
    double cpu_time_used;

    // 记录开始时间
    start = clock();
    test_hiLogOfCJ(message.c_str());
//  switch (logLevel) {
//    case 0:
//      OH_LOG_DEBUG(LOG_APP, LOG_PATTERN, message.c_str());
//      break;
//    case 1:
//      OH_LOG_INFO(LOG_APP, LOG_PATTERN, message.c_str());
//      break;
//    case 2:
//      OH_LOG_WARN(LOG_APP, LOG_PATTERN, message.c_str());
//      break;
//    case 3:
//      OH_LOG_ERROR(LOG_APP, LOG_PATTERN, message.c_str());
//      break;
//    default:
//      OH_LOG_INFO(LOG_APP, LOG_PATTERN, message.c_str());
//  }
    // 记录结束时间并计算耗时
    end = clock();
    cpu_time_used = ((double) (end - start)) / CLOCKS_PER_SEC;
    
    // 分配足够的缓冲区（例如20字节，足够存储小数点后6位的double值）
    char* time_str = (char*)malloc(20 * sizeof(char));
    if (time_str == NULL) {
        return; // 内存分配失败
    }
    
    // 格式化转换，保留6位小数
    snprintf(time_str, 20, "%.6f", cpu_time_used);
    OH_LOG_ERROR(LOG_APP, LOG_PATTERN, time_str);
}

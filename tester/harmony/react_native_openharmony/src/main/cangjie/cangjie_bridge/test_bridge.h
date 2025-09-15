//
// Created on 2025/9/15.
//
// Node APIs are not fully supported. To solve the compilation error of the interface cannot be found,
// please include "napi/native_api.h".

#ifndef HARMONY_TEST_BRIDGE_H
#define HARMONY_TEST_BRIDGE_H

#ifdef __cplusplus
extern "C" {
#endif
void test_hiLogOfCJ(const char* data);
#ifdef __cplusplus
}
#endif
#endif //HARMONY_TEST_BRIDGE_H

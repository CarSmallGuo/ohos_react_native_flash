# Copyright (c) Meta Platforms, Inc. and affiliates.
#
# This source code is licensed under the MIT license found in the
# LICENSE file in the root directory of this source tree.

cmake_minimum_required(VERSION 3.13)
set(CMAKE_VERBOSE_MAKEFILE on)

add_compile_options(
        -fexceptions
        -frtti
        -std=c++17
        -O3)

add_library(jsireact
        STATIC
        ./jsireact/JSIExecutor.cpp
        ${REACT_COMMON_DIR}/jsiexecutor/jsireact/JSINativeModules.cpp)

target_include_directories(jsireact PUBLIC .
${REACT_COMMON_DIR}/jsiexecutor
${REACT_COMMON_DIR}/jsiexecutor/jsireact)

target_link_libraries(jsireact
        reactnative
        reactperflogger
        folly_runtime
        glog
        jsi)

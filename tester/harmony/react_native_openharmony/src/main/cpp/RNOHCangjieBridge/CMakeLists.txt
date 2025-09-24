# Copyright (c) 2024 Huawei Technologies Co., Ltd.
#
# This source code is licensed under the MIT license found in the
# LICENSE-MIT file in the root directory of this source tree.
cmake_minimum_required(VERSION 3.4.1)

# 定义库名称 - 确保生成的产物为 react_cangjie_bridge.so
set(CANGJIE_BRIDGE_LIB_NAME "react_cangjie_bridge")

# 设置源文件
set(CANGJIE_BRIDGE_SOURCE
    "${CMAKE_CURRENT_SOURCE_DIR}/Promise4cj.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/JsiValue4cj.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/JsiObject4cj.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/TurboModuleBridge/FileReader/FileReaderBridge.cpp"
    #"${CMAKE_CURRENT_SOURCE_DIR}/TurboModuleBridge/NetworkingTurboModuleBridge.cpp"
    #"${CMAKE_CURRENT_SOURCE_DIR}/TurboModuleBridge/FileReaderTurboModuleBridge.cpp"
    #"${CMAKE_CURRENT_SOURCE_DIR}/TurboModuleBridge/FileReaderTurboModule.cpp"
)

# 设置头文件
set(CANGJIE_BRIDGE_HEADERS
    "${CMAKE_CURRENT_SOURCE_DIR}/Promise4cj.h"
    "${CMAKE_CURRENT_SOURCE_DIR}/JsiValue4cj.h"
    "${CMAKE_CURRENT_SOURCE_DIR}/TurboModuleBridge/FileReader/FileReaderBridge.h"
    #"${CMAKE_CURRENT_SOURCE_DIR}/JsiObject4cj.h"
    #"${CMAKE_CURRENT_SOURCE_DIR}/TurboModuleBridge/NetworkingTurboModuleBridge.h"
    #"${CMAKE_CURRENT_SOURCE_DIR}/TurboModuleBridge/FileReaderTurboModuleBridge.h"
    #"${CMAKE_CURRENT_SOURCE_DIR}/TurboModuleBridge/FileReaderTurboModule.h"
    #"${CMAKE_CURRENT_SOURCE_DIR}/TurboModuleBridge/FileReaderTurboModuleCppFactory.h"
)

# 创建动态库
add_library(${CANGJIE_BRIDGE_LIB_NAME} SHARED 
    ${CANGJIE_BRIDGE_SOURCE}
)

# 设置头文件包含路径
target_include_directories(${CANGJIE_BRIDGE_LIB_NAME} PUBLIC
    "${CMAKE_CURRENT_SOURCE_DIR}"
    "${REACT_COMMON_DIR}"
    "${REACT_COMMON_DIR}/react/nativemodule/core"
    "${REACT_COMMON_DIR}/callinvoker"
)

# 设置编译选项
target_compile_options(${CANGJIE_BRIDGE_LIB_NAME} PRIVATE
    -Wno-error=unused-command-line-argument
    -fexceptions
    -frtti
    -Wall
    -Wextra
    -Wno-unused-parameter
    -Wno-sign-compare
    -Wno-missing-field-initializers
)

# 设置C++标准
target_compile_features(${CANGJIE_BRIDGE_LIB_NAME} PUBLIC cxx_std_17)

# 动态链接到必要的库
target_link_libraries(${CANGJIE_BRIDGE_LIB_NAME} PRIVATE
    react_nativemodule_core
    jsi
)

# 确保头文件被正确处理
set_target_properties(${CANGJIE_BRIDGE_LIB_NAME} PROPERTIES
    PUBLIC_HEADER "${CANGJIE_BRIDGE_HEADERS}")

# 生成库文件后，将其拷贝到指定目录

set(BRIDGE_LIB_NAME "cangjie_bridge")

add_custom_command(
    TARGET ${CANGJIE_BRIDGE_LIB_NAME} POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy
            $<TARGET_FILE:${CANGJIE_BRIDGE_LIB_NAME}>
            "d:/ohos_react_cjnative/tester/harmony/react_native_openharmony/libs/$<TARGET_FILE_NAME:${CANGJIE_BRIDGE_LIB_NAME}>"
    COMMENT "Copying ${CANGJIE_BRIDGE_LIB_NAME} to libs directory"
)

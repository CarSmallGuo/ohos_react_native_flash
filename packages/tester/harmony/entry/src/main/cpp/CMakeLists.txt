# Copyright (c) 2024-2025 Huawei Technologies Co., Ltd.
#
# This source code is licensed under the MIT license found in the
# LICENSE-MIT file in the root directory of this source tree.

cmake_minimum_required(VERSION 3.11)
project(rnapp)
set(CMAKE_SKIP_BUILD_RPATH TRUE)

set(RNOH_APP_DIR "${CMAKE_CURRENT_SOURCE_DIR}")
set(NODE_MODULES "${CMAKE_CURRENT_SOURCE_DIR}/../../../../../node_modules")
set(RNOH_CPP_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../../../../oh_modules/@rnoh/react-native-openharmony/src/main/cpp")
set(RNOH_GENERATED_DIR "${CMAKE_CURRENT_SOURCE_DIR}/generated")
set(LOG_VERBOSITY_LEVEL 1)
set(CMAKE_ASM_FLAGS "-Wno-error=unused-command-line-argument -Qunused-arguments")
set(CMAKE_CXX_FLAGS "-fstack-protector-strong -Wl,-z,relro,-z,now,-z,noexecstack -fPIE -pie")
set(WITH_HITRACE_SYSTRACE ON)
set(WITH_HITRACE_REACT_MARKER ON)
set(OH_MODULES_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../../../../oh_modules") # required by 'autolink_libraries'

set(BUILD_PROFILE_PATH ${RNOH_APP_DIR}/../../../../build-profile.json5)
file(READ ${BUILD_PROFILE_PATH} BUILD_PROFILE_CONTENT)
string(REGEX MATCH "compatibleSdkVersion:[^'\"]*['\"]([^'\"]*\\(([0-9]+)\\))['\"]" MATCH_RESULT "${BUILD_PROFILE_CONTENT}")
if(CMAKE_MATCH_2)
    set(SDK_VERSION ${CMAKE_MATCH_2})
    # Check if the SDK version is greater than 20
    if(${SDK_VERSION} GREATER_EQUAL 20)
        add_compile_definitions(SDK_VERSION_GREATER_THAN_20)
    else()
    endif()
endif()

include("${CMAKE_CURRENT_SOURCE_DIR}/autolinking.cmake")
add_subdirectory("${RNOH_CPP_DIR}" ./rn)

# RNOH_BEGIN: manual_package_linking_1
add_subdirectory("../../../../sample_package/src/main/cpp" ./sample-package)
# RNOH_END: manual_package_linking_1

file(GLOB GENERATED_CPP_FILES "${CMAKE_CURRENT_SOURCE_DIR}/generated/*.cpp") # this line is needed by codegen v1
add_library(rnoh_app SHARED
    ${GENERATED_CPP_FILES}
    "./PackageProvider.cpp"
    "${RNOH_CPP_DIR}/RNOHAppNapiBridge.cpp"
)
target_link_libraries(rnoh_app PUBLIC rnoh)

autolink_libraries(rnoh_app)

# RNOH_BEGIN: manual_package_linking_2
target_link_libraries(rnoh_app PUBLIC rnoh__react_native_harmony_sample_package)
# RNOH_END: manual_package_linking_2
if(ENABLE_COMPILER_OPTS)
    target_link_libraries(rnoh_app PUBLIC RNProjectOptions)
endif()
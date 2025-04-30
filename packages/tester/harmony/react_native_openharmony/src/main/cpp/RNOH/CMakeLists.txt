# Copyright (c) 2024 Huawei Technologies Co., Ltd.
#
# This source code is licensed under the MIT license found in the
# LICENSE-MIT file in the root directory of this source tree.

file(GLOB_RECURSE RNOH_SRC_FILES "*.cpp")

add_library(
  rnoh_core SHARED
  ${RNOH_SRC_FILES})
target_include_directories(rnoh_core PUBLIC "${RNOH_CPP_DIR}" "${RNOH_APP_DIR}")

target_link_libraries(
  rnoh_core
  PUBLIC libace_napi.z.so
         libace_ndk.z.so
         libbundle_ndk.z.so
         libdeviceinfo_ndk.z.so
         libhilog_ndk.z.so
         librawfile.z.so
         libnative_vsync.so
         libnative_drawing.so
         libqos.so
         Boost::context
         Boost::stacktrace_addr2line
         Boost::locale
         glog
         uv
         folly
         reactnative
         )

target_compile_options(rnoh_core PUBLIC ${folly_FLAGS})
target_compile_features(rnoh_core PUBLIC cxx_std_20)

if(DEFINED LOG_VERBOSITY_LEVEL)
  message("LOG_VERBOSITY_LEVEL is set to: ${LOG_VERBOSITY_LEVEL}")
  target_compile_definitions(rnoh_core
                             PUBLIC LOG_VERBOSITY_LEVEL=${LOG_VERBOSITY_LEVEL})
endif()

if(USE_HERMES)
  target_link_libraries(rnoh_core
                        PUBLIC hermestooling)
  target_compile_definitions(rnoh_core
                             PUBLIC USE_HERMES=1)
else()
  target_link_libraries(rnoh_core PUBLIC jsvmtooling)
  target_compile_definitions(rnoh_core
                             PUBLIC USE_HERMES=0)
endif()

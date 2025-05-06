# Copyright (c) 2024 Huawei Technologies Co., Ltd.
#
# This source code is licensed under the MIT license found in the
# LICENSE-MIT file in the root directory of this source tree.

file(GLOB_RECURSE RNOH_CORE_PACKAGE_SRC_FILES "*.cpp")

add_library(
  rnoh_core_package SHARED
  ${RNOH_CORE_PACKAGE_SRC_FILES})

target_link_libraries(rnoh_core_package PRIVATE rnoh_core)

/**
 * Copyright (c) 2024 Huawei Technologies Co., Ltd.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#pragma once
#include <arkui/native_dialog.h>
#include <arkui/native_interface.h>

namespace rnoh {

/**
 * @api
 * A singleton class that provides access to the native dialog API.
 * This class acts as a wrapper for dialog-related operations, providing a
 * unified interface for creating, showing, and managing native dialogs.
 */
class NativeDialogApi {
 public:
  /**
   * @brief Gets the singleton instance of the NativeDialogApi.
   *
   * This method returns a pointer to the single instance of the
   * NativeDialogApi class, which can be used to interact with the native
   * dialog API (represented by ArkUI_NativeDialogAPI_1).
   *
   * @return ArkUI_NativeDialogAPI_1* A pointer to the NativeDialog API
   * instance.
   */
  static ArkUI_NativeDialogAPI_1* getInstance();

 private:
  /**
   * @brief Private constructor to prevent direct instantiation.
   *
   * The constructor is private to enforce the singleton pattern, ensuring
   * that only one instance of the NativeDialogApi class can exist throughout
   * the application.
   * This also prevents users from directly instantiating the class.
   */
  NativeDialogApi() {}

  /**
   * @brief Static pointer to the singleton instance of the native dialog API.
   *
   * This static variable holds the instance of the ArkUI_NativeDialogAPI_1,
   * which is used for managing dialogs. It ensures that the same instance of
   * the dialog API is used throughout the application.
   */
  static ArkUI_NativeDialogAPI_1* api;
};

} // namespace rnoh

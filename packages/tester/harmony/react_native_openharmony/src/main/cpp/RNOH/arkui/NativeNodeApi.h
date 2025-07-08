/**
 * Copyright (c) 2024 Huawei Technologies Co., Ltd.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#pragma once
#include <arkui/native_interface.h>
#include <arkui/native_node.h>

namespace rnoh {

/**
 * @actor RNOH_LIBRARY
 * A singleton class that provides access to the native API for handling Node
 * operations.
 * This class acts as an interface to the native system for performing
 * actions related to UI nodes
 */
class NativeNodeApi {
 public:
  /**
   * @brief Gets the singleton instance of the NativeNodeApi.
   * This method returns a pointer to the single instance of the NativeNodeApi
   * class.
   * The instance of this class is used to interact with the native node API
   * (represented by ArkUI_NativeNodeAPI_1).
   *
   * @return ArkUI_NativeNodeAPI_1* A pointer to the NativeNode API instance.
   */
  static ArkUI_NativeNodeAPI_1* getInstance();
  /**
   * @brief Sets the attribute of a node.
   * To address the issue of subwindow affecting the page presentation of the
   * mainwindow, it is necessary to use the OH_ArkUI_RunTaskInScope method and
   * pass in UIContext.
   *
   * @param uiContext Indicates the pointer to a UI instance.
   * @param node Indicates the node whose attribute needs to be set.
   * @param attribute Indicates the type of attribute to set.
   * @param item Indicates the attribute value.
   * @return Returns the error code.
   */
  static int32_t setAttributeWithUIContext(
      ArkUI_ContextHandle uiContext,
      ArkUI_NodeHandle node,
      ArkUI_NodeAttributeType attribute,
      const ArkUI_AttributeItem* item);
  /**
   * @brief Resets an attribute of a node.
   * To address the issue of subwindow affecting the page presentation of the
   * mainwindow, it is necessary to use the OH_ArkUI_RunTaskInScope method and
   * pass in UIContext.
   *
   * @param uiContext Indicates the pointer to a UI instance.
   * @param node Indicates the node whose attribute needs to be reset.
   * @param attribute Indicates the type of attribute to reset.
   * @return Returns the error code.
   */
  static int32_t resetAttributeWithUIContext(
      ArkUI_ContextHandle uiContext,
      ArkUI_NodeHandle node,
      ArkUI_NodeAttributeType attribute);
  /**
   * @brief Creates a component based on ArkUI_NodeType and returns the pointer
   * to the created component.
   * To address the issue of subwindow affecting the page presentation of the
   * mainwindow, it is necessary to use the OH_ArkUI_RunTaskInScope method and
   * pass in UIContext.
   *
   * @param uiContext Indicates the pointer to a UI instance.
   * @param nodeType Indicates the type of component to create.
   * @return Returns the pointer to the created component. If the component
   * fails to be created, NULL is returned.
   */
  static ArkUI_NodeHandle createNodeWithUIContext(
      ArkUI_ContextHandle uiContext,
      ArkUI_NodeType nodeType);

 private:
  NativeNodeApi() {}

  static ArkUI_NativeNodeAPI_1* api;
};

} // namespace rnoh
/**
 * Copyright (c) 2024 Huawei Technologies Co., Ltd.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#pragma once

#include <arkui/native_node.h>
#include <memory>
#include "NativeNodeApi.h"

namespace rnoh {

/**
 * @actor RNOH_LIBRARY
 * A non-singleton class for managing native node operations.
 * This class encapsulates UIContext and provides methods without requiring
 * uiContext to be passed each time. It serves as a higher-level wrapper
 * around the existing NativeNodeApi singleton.
 */
class NodeApi {
 public:
  NodeApi() : m_uiContext(nullptr) {}
  /**
   * @brief Constructor that accepts ArkUI_ContextHandle
   * @param context The context containing UIContext and other relevant
   * information
   */
  explicit NodeApi(ArkUI_ContextHandle uiContext);

  /**
   * @brief Destructor
   */
  ~NodeApi() = default;

  /**
   * @brief Create a new node of specified type
   * @param nodeType The type of node to create
   * @return ArkUI_NodeHandle
   */
  ArkUI_NodeHandle createNode(ArkUI_NodeType nodeType);

  /**
   * @brief Sets the attribute of a node using the encapsulated UIContext
   * @param node Indicates the node whose attribute needs to be set
   * @param attribute Indicates the type of attribute to set
   * @param item Indicates the attribute value
   * @return Returns the error code
   */
  int32_t setAttribute(
      ArkUI_NodeHandle node,
      ArkUI_NodeAttributeType attribute,
      const ArkUI_AttributeItem* item);

  /**
   * @brief Resets an attribute of a node using the encapsulated UIContext
   * @param node Indicates the node whose attribute needs to be reset
   * @param attribute Indicates the type of attribute to reset
   * @return Returns the error code
   */
  int32_t resetAttribute(
      ArkUI_NodeHandle node,
      ArkUI_NodeAttributeType attribute);

  /**
   * @brief the NodeApi is available if the UIContext is not null.
   *
   * @return Returns true if the NodeApi is available, otherwise false.
   */
  bool isAvailable() const {
    return m_uiContext != nullptr;
  }

 private:
  /**
   * @brief Creates a component based on ArkUI_NodeType using the encapsulated
   * UIContext
   * @param nodeType Indicates the type of component to create
   * @return Returns the pointer to the created component. If the component
   * fails to be created, NULL is returned.
   */
  ArkUI_NodeHandle createNodeWithUIContext(ArkUI_NodeType nodeType);
  /**
   * @brief Sets the attribute of a node.
   * To address the issue of subwindow affecting the page presentation of the
   * mainwindow, it is necessary to use the OH_ArkUI_RunTaskInScope method and
   * pass in UIContext.
   *
   * @param node Indicates the node whose attribute needs to be set.
   * @param attribute Indicates the type of attribute to set.
   * @param item Indicates the attribute value.
   * @return Returns the error code.
   */
  int32_t setAttributeWithUIContext(
      ArkUI_NodeHandle node,
      ArkUI_NodeAttributeType attribute,
      const ArkUI_AttributeItem* item);

  /**
   * @brief Resets an attribute of a node.
   * To address the issue of subwindow affecting the page presentation of the
   * mainwindow, it is necessary to use the OH_ArkUI_RunTaskInScope method and
   * pass in UIContext.
   *
   * @param node Indicates the node whose attribute needs to be reset.
   * @param attribute Indicates the type of attribute to reset.
   * @return Returns the error code.
   */
  int32_t resetAttributeWithUIContext(
      ArkUI_NodeHandle node,
      ArkUI_NodeAttributeType attribute);

  ArkUI_ContextHandle m_uiContext = nullptr;
};

} // namespace rnoh

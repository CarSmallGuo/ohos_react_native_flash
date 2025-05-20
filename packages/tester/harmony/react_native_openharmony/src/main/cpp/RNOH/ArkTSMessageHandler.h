/**
 * Copyright (c) 2024 Huawei Technologies Co., Ltd.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#pragma once
#include <folly/dynamic.h>
#include <string>

namespace rnoh {
class RNInstance;

/**
 * @api
 * @brief Handles messages sent from the ArkTS side within the context of an
 * RNInstance.
 * @details If a message needs to be handled by a specific component or turbo
 * module, ArkTSMessageHub::Observer should be used instead. This class is
 * expected to be instantiated in Package::createArkTSMessageHandlers.
 */
class ArkTSMessageHandler {
 public:
  /**
   * @brief Type alias for a shared pointer to ArkTSMessageHandler.
   * @details Used to manage the lifecycle of ArkTSMessageHandler instances
   * with shared ownership.
   */
  using Shared = std::shared_ptr<ArkTSMessageHandler>;

  /**
   * @brief Context structure that holds information about the ArkTS message.
   * @details Contains the message name, payload, and a weak reference to the
   * associated RNInstance.
   */
  struct Context {
    std::string messageName;
    folly::dynamic messagePayload;
    std::weak_ptr<RNInstance> rnInstance;
  };

  /**
   * @brief Pure virtual method to handle ArkTS messages.
   * @details This function must be overridden in subclasses to handle the
   * message appropriately.
   * @param ctx The context of the message, including the message name, 
   * payload, and associated RNInstance.
   */
  virtual void handleArkTSMessage(const Context& ctx) = 0;
};

} // namespace rnoh
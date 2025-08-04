/**
 * Copyright (c) 2024 Huawei Technologies Co., Ltd.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE-MIT file in the root directory of this source tree.
 */

#pragma once

#include <react/renderer/components/image/ImageEventEmitter.h>
#include <react/renderer/components/image/ImageShadowNode.h>
#include "RNOH/ArkTSBridge.h"
#include "RNOH/CppComponentInstance.h"
#include "RNOH/arkui/ImageNode.h"

namespace rnoh {
class ImageComponentInstance
    : public CppComponentInstancefacebook::react::ImageShadowNode,
      public ImageNodeDelegate,
      public ArkTSMessageHub::Observer {
 private:
  ImageNode m_imageNode;
  struct ImageRawProps {
    std::optionalstd::string resizeMethod;
    std::optional<bool> focusable;
    std::optionalstd::string alt;
    std::optionalstd::string loadingIndicatorSource;
    std::optional<int32_t> fadeDuration;
    static ImageRawProps getFromDynamic(folly::dynamic value);
  };
  ImageRawProps m_rawProps;
  // used for find local cache of uri, if not find return uri
  std::string FindLocalCacheByUri(std::string const& uri);

  std::string getBundlePath();
  std::string getAbsolutePathPrefix(std::string const& bundlePath);

 public:
  ImageComponentInstance(Context context);
  void onPropsChanged(SharedConcreteProps const& props) override;
  void onStateChanged(SharedConcreteState const& state) override;

  void onProgress(uint32_t loaded, uint32_t total) override;
  void onComplete(float width, float height) override;
  void onError(int32_t errorCode) override;
  void onLoadStart();

  void onMessageReceived(ArkTSMessage const& message) override;

  ImageNode& getLocalRootArkUINode() override;
};
} // namespace rnoh
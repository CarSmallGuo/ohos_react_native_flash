/**
 * Copyright (c) 2026 Huawei Technologies Co., Ltd.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#pragma once

#include <react/renderer/components/view/ConcreteViewShadowNode.h>
#include <react/renderer/components/view/ViewShadowNode.h>
#include <react/renderer/core/ConcreteComponentDescriptor.h>

namespace facebook {
namespace react {

inline constexpr char AVIFImageComponentName[] = "AVIFImage";

class AVIFImageProps : public ViewProps {
 public:
  AVIFImageProps() = default;

  AVIFImageProps(
      const PropsParserContext& context,
      const AVIFImageProps& sourceProps,
      const RawProps& rawProps)
      : ViewProps(context, sourceProps, rawProps) {}
};

using AVIFImageShadowNode =
    ConcreteViewShadowNode<AVIFImageComponentName, AVIFImageProps, ViewEventEmitter>;

class AVIFImageComponentDescriptor final
    : public ConcreteComponentDescriptor<AVIFImageShadowNode> {
 public:
  AVIFImageComponentDescriptor(ComponentDescriptorParameters const& parameters)
      : ConcreteComponentDescriptor(parameters) {}
};

} // namespace react
} // namespace facebook

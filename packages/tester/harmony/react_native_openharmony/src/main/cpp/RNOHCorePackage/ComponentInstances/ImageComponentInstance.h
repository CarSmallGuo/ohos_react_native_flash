/**
 * Copyright (c) 2024 Huawei Technologies Co., Ltd.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#pragma once

#include <react/renderer/components/image/ImageEventEmitter.h>
#include <react/renderer/components/image/ImageShadowNode.h>
#include "RNOH/CppComponentInstance.h"
#include "RNOH/ImageSourceResolver.h"
#include "RNOH/arkui/ImageNode.h"

struct ArkUI_DrawableDescriptor;
struct OH_PixelmapNative;

namespace rnoh {

class ImageComponentInstance
    : public CppComponentInstance<facebook::react::ImageShadowNode>,
      public ImageNodeDelegate,
      public ImageSourceResolver::ImageSourceUpdateListener {
 private:
  using ValueFactory = facebook::react::ValueFactory;
  using EventEmitter = facebook::react::EventEmitter;

  ImageNode m_imageNode;
  ::ArkUI_DrawableDescriptor* m_avifDrawableDescriptor = nullptr;
  ::OH_PixelmapNative* m_avifPixelmap = nullptr;
  struct ImageRawProps {
    std::optional<std::string> resizeMethod;
    std::optional<bool> focusable;
    std::optional<std::string> alt;
    std::optional<std::string> loadingIndicatorSource;
    std::optional<int32_t> fadeDuration;
    static ImageRawProps getFromDynamic(folly::dynamic value);
  };
  ImageRawProps m_rawProps;
  // This field keeps track of the original URI, ignoring caches
  facebook::react::ImageSource m_imageSource;

  void setSources(facebook::react::ImageSources const& sources);
  void clearAvifDrawable();
  bool trySetAvifSource(std::string const& uri, std::string const& prefix);
  std::string getBundlePath();
  std::string getHspModuleName();
  std::string getAssetsPrefix();

  enum class EventType {
    ON_LOAD_START,
    ON_LOAD,
    ON_LOAD_END,
    ON_PROGRESS,
    ON_ERROR,
    ON_PARTIAL_LOAD,
  };
  using EventType = ImageComponentInstance::EventType;
  struct ScheduledEvent {
    EventType eventType;
    const ValueFactory payloadFactory;
  };
  std::vector<ScheduledEvent> m_scheduledEvents;
  void dispatchOrScheduleEvent(
      EventType eventType,
      const ValueFactory& payloadFactory =
          EventEmitter::defaultPayloadFactory());
  void dispatchEvent(EventType eventType, const ValueFactory& payloadFactory);

 public:
  ImageComponentInstance(Context context);
  ~ImageComponentInstance() override;
  void onPropsChanged(SharedConcreteProps const& props) override;
  void onStateChanged(SharedConcreteState const& state) override;
  void onEventEmitterChanged(
      SharedConcreteEventEmitter const& eventEmitter) override;

  void onProgress(uint32_t loaded, uint32_t total) override;
  void onComplete(float width, float height) override;
  void onError(int32_t errorCode) override;

  ImageNode& getLocalRootArkUINode() override;

  // ImageSourceResolver::ImageSourceUpdateListener
  void onImageSourceCacheUpdate() override;
};
} // namespace rnoh

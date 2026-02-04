/**
 * Copyright (c) 2024 Huawei Technologies Co., Ltd.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE-MIT file in the root directory of this source tree.
 */

#pragma once

#include <react/renderer/components/image/ImageEventEmitter.h>
#include <react/renderer/components/image/ImageShadowNode.h>
#include <memory>
#include <vector>
#include "RNOH/TaskExecutor/TaskExecutor.h"
#include "third-party/avif/avif.h"
#include "RNOH/CppComponentInstance.h"
#include "RNOH/arkui/ImageNode.h"
#include "RNOH/ImageSourceResolver.h"

struct ArkUI_DrawableDescriptor;
struct OH_PixelmapNative;

namespace rnoh {

class ImageComponentInstance
    : public CppComponentInstance<facebook::react::ImageShadowNode>,
      public ImageNodeDelegate,
      public ImageSourceResolver::ImageSourceUpdateListener {
 private:
 ImageNode m_imageNode;
  ::ArkUI_DrawableDescriptor* m_avifDrawableDescriptor = nullptr;
  ::OH_PixelmapNative* m_avifPixelmap = nullptr;
  std::string m_pendingAvifRemoteUri;
  struct AvifFrame {
    std::vector<uint8_t> pixels;
    uint32_t width = 0;
    uint32_t height = 0;
    uint32_t stride = 0;
    uint32_t durationMs = 0;
  };
  std::vector<AvifFrame> m_avifFrames;
  size_t m_avifFrameIndex = 0;
  int m_avifRepetitionCount = AVIF_REPETITION_COUNT_UNKNOWN;
  int m_avifLoopCount = 0;
  std::optional<TaskExecutor::DelayedTask> m_avifFrameTask;
  bool m_avifAnimating = false;
  uint64_t m_avifAnimationGeneration = 0;
  uint64_t m_avifDecodeGeneration = 0;
  std::string m_avifAnimationUri;
  std::optional<TaskExecutor::DelayedTask> m_avifRemoteFallbackTask;
  uint64_t m_avifRemoteFallbackGeneration = 0;
  std::string m_avifRemoteFallbackUri;
  std::string m_avifRemoteFallbackPrefix;
  struct ImageRawProps {
    std::optional<std::string> resizeMethod;
    std::optional<bool> focusable;
    std::optional<std::string> alt;
    std::optional<std::string> loadingIndicatorSource;
    std::optional<int32_t> fadeDuration;
    static ImageRawProps getFromDynamic(folly::dynamic value);
  };
  ImageRawProps m_rawProps;

  void setSources(facebook::react::ImageSources const& sources);
  void clearAvifDrawable();
  void releaseAvifDrawable();
  bool trySetAvifSource(std::string const& uri, std::string const& prefix);
  bool setAvifDrawableFromPixels(
      std::vector<uint8_t> const& pixels,
      uint32_t width,
      uint32_t height,
      uint32_t stride,
      std::string const& uri);
  bool scheduleAvifRemoteFallback(std::string const& uri, std::string const& prefix);
  void cancelAvifRemoteFallback();
  void stopAvifAnimation();
  bool decodeAvifAnimationFrames(
      std::vector<uint8_t> const& buffer,
      std::vector<AvifFrame>& outFrames,
      int& repetitionCount,
      std::string const& uri);
  void scheduleAvifAnimationDecode(
      std::shared_ptr<std::vector<uint8_t>> buffer,
      std::string const& uri);
  bool startAvifAnimation(
      std::vector<AvifFrame>&& frames,
      int repetitionCount,
      std::string const& uri);
  void scheduleNextAvifFrame(uint32_t delayMs);
  void advanceAvifAnimationFrame(uint64_t generation);

  std::string getBundlePath();
  std::string getHspModuleName();
  std::string getAbsolutePathPrefix(std::string const& bundlePath);

 public:
  ImageComponentInstance(Context context);
  ~ImageComponentInstance() override;
  void onPropsChanged(SharedConcreteProps const& props) override;
  void onStateChanged(SharedConcreteState const& state) override;

  void onProgress(uint32_t loaded, uint32_t total) override;
  void onComplete(float width, float height) override;
  void onError(int32_t errorCode) override;
  void onLoadStart();

  ImageNode& getLocalRootArkUINode() override;

  // ImageSourceResolver::ImageSourceUpdateListener
  void onImageSourceCacheUpdate() override;
};
} // namespace rnoh

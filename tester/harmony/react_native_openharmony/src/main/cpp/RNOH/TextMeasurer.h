/**
 * Copyright (c) 2024 Huawei Technologies Co., Ltd.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#pragma once

#include <react/renderer/textlayoutmanager/TextLayoutManager.h>
#include "FontRegistry.h"
#include "TextStorageProvider.h"

namespace rnoh {

class TextMeasurer final : public facebook::react::TextLayoutManagerDelegate {
 public:
  using Weak = std::weak_ptr<TextMeasurer>;
  TextMeasurer(
      FontRegistry::Shared fontRegistry,
      TextStorageProvider::Shared textStorageProvider)
      : m_fontRegistry(fontRegistry), m_storageProvider(textStorageProvider) {}

  ~TextMeasurer() {
    DLOG(INFO) << "~TextMeasurer";
  };

  /**
   * @threadSafe
   */
  facebook::react::TextMeasurement measure(
      const facebook::react::AttributedString& attributedString,
      const facebook::react::ParagraphAttributes& paragraphAttributes,
      const facebook::react::LayoutConstraints& layoutConstraints,
      std::shared_ptr<void> hostTextStorage) const override;

  facebook::react::LinesMeasurements measureLines(
      const facebook::react::AttributedString& attributedString,
      const facebook::react::ParagraphAttributes& paragraphAttributes,
      const facebook::react::Size& size) const override;

  std::shared_ptr<void> getHostTextStorage(
      const facebook::react::AttributedString& attributedString,
      const facebook::react::ParagraphAttributes& paragraphAttributes,
      const facebook::react::LayoutConstraints& layoutConstraints)
      const override;

  /**
   * @threadSafe
   */
  TextStorage::Shared getHostTextStorage(
      const facebook::react::AttributedString& attributedString,
      const facebook::react::ParagraphAttributes& paragraphAttributes,
      facebook::react::Float pointScaleFactor,
      const facebook::react::Size& size) const;

  TextStorageProvider::Shared getTextStorageProvider() const {
    return m_storageProvider;
  }

  void setParams(float scale) {
    m_scale = scale;
  }

 private:
  class ZeroLeftPaddingCacheKey final {
   public:
    const facebook::react::AttributedString attributedString;
    const facebook::react::ParagraphAttributes paragraphAttributes;
    const facebook::react::Float pointScaleFactor;
    const int ceiledPixelWidth;

    bool operator==(const ZeroLeftPaddingCacheKey& other) const {
      return areAttributedStringEquivalentDisplayWise(
                 attributedString, other.attributedString) &&
          paragraphAttributes == other.paragraphAttributes &&
          pointScaleFactor == other.pointScaleFactor &&
          ceiledPixelWidth == other.ceiledPixelWidth;
    }
    struct Hasher {
      size_t operator()(const ZeroLeftPaddingCacheKey& key) const {
        return folly::hash::hash_combine(
            0,
            attributedStringHashDisplayWise(key.attributedString),
            key.paragraphAttributes,
            key.pointScaleFactor,
            key.ceiledPixelWidth);
      }
    };
  };

  mutable folly::EvictingCacheMap<
      ZeroLeftPaddingCacheKey,
      TextStorage::Shared,
      ZeroLeftPaddingCacheKey::Hasher>
      m_zeroLeftPaddingCache{rnoh::textStorageThreadSafeCacheSizeCap};
  mutable std::mutex m_zeroLeftPaddingMutex;

  TextStorageProvider::Shared m_storageProvider;
  FontRegistry::Shared m_fontRegistry;
  float m_scale{1.0f};
};

} // namespace rnoh

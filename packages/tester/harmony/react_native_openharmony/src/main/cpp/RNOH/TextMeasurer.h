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
      const facebook::react::TextLayoutContext& layoutContext,
      const facebook::react::LayoutConstraints& layoutConstraints)
      const override;

  facebook::react::LinesMeasurements measureLines(
      const facebook::react::AttributedStringBox& attributedStringBox,
      const facebook::react::ParagraphAttributes& paragraphAttributes,
      const facebook::react::Size& size) const override;

  /**
   * @threadSafe
   */
  TextStorage::Shared getHostTextStorage(
      const facebook::react::AttributedString& attributedString,
      const facebook::react::ParagraphAttributes& paragraphAttributes,
      const facebook::react::TextLayoutContext& layoutContext,
      const facebook::react::Size& size) const;

  TextStorageProvider::Shared getTextStorageProvider() const {
    return m_storageProvider;
  }

 private:
  class ZeroLeftPaddingCacheKey final {
   public:
    const facebook::react::AttributedString attributedString;
    const facebook::react::ParagraphAttributes paragraphAttributes;
    const facebook::react::TextLayoutContext layoutContext;
    const int ceiledPixelWidth;

    bool operator==(const ZeroLeftPaddingCacheKey& other) const {
      return areAttributedStringEquivalentDisplayWise(
                 attributedString, other.attributedString) &&
          paragraphAttributes == other.paragraphAttributes &&
          layoutContext == other.layoutContext &&
          ceiledPixelWidth == other.ceiledPixelWidth;
    }
    struct Hasher {
      size_t operator()(const ZeroLeftPaddingCacheKey& key) const {
        return folly::hash::hash_combine(
            0,
            attributedStringHashDisplayWise(key.attributedString),
            key.paragraphAttributes,
            key.layoutContext.pointScaleFactor,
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
};

} // namespace rnoh

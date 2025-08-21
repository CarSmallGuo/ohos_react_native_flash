/**
 * Copyright (c) 2024 Huawei Technologies Co., Ltd.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#pragma once

#include <react/renderer/textlayoutmanager/TextLayoutManager.h>
#include "FontRegistry.h"
#include "TextStorage.h"
#include "TextStorageProvider.h"

namespace rnoh {

/*
 * Maximum size of the textStorageCache.
 */
constexpr auto textStorageThreadSafeCacheSizeCap = size_t{2048};

class TextMeasurer final : public facebook::react::TextLayoutManagerDelegate {
 private:
  class CacheKey final {
   public:
    const facebook::react::AttributedString attributedString;
    const facebook::react::ParagraphAttributes paragraphAttributes;
    const facebook::react::Float pointScaleFactor;
    const int ceiledPixelWidth;

    static CacheKey create(
        const facebook::react::AttributedString& attributedString,
        const facebook::react::ParagraphAttributes& paragraphAttributes,
        const facebook::react::Float& pointScaleFactor,
        const facebook::react::LayoutConstraints& layoutConstraints,
        const facebook::react::Size& measurementSize) {
      return {
          attributedString,
          paragraphAttributes,
          pointScaleFactor,
          static_cast<int>(ceil(
              layoutConstraints.clamp(measurementSize).width *
              pointScaleFactor))};
    }

    bool operator==(const CacheKey& other) const {
      auto& fragments = attributedString.getFragments();
      auto& otherFragments = other.attributedString.getFragments();

      if (fragments.size() != otherFragments.size()) {
        return false;
      }

      auto size = fragments.size();
      for (auto i = size_t{0}; i < size; i++) {
        auto& fragment = fragments.at(i);
        auto& otherFragment = otherFragments.at(i);
        if (!(fragment.string == otherFragment.string &&
              fragment.textAttributes == otherFragment.textAttributes &&
              // LayoutMetrics of an attachment fragment affects the size of a
              // measured attributed string.
              (!fragment.isAttachment() ||
               (fragment.parentShadowView.layoutMetrics ==
                otherFragment.parentShadowView.layoutMetrics)))) {
          return false;
        }
      }

      return paragraphAttributes == other.paragraphAttributes &&
          pointScaleFactor == other.pointScaleFactor &&
          ceiledPixelWidth == other.ceiledPixelWidth;
    }
    struct Hasher {
      size_t operator()(const CacheKey& key) const {
        auto seed = size_t{0};

        for (const auto& fragment : key.attributedString.getFragments()) {
          seed = folly::hash::hash_combine(
              seed, fragment.string, fragment.textAttributes);
        }

        seed = folly::hash::hash_combine(
            seed,
            key.paragraphAttributes,
            key.pointScaleFactor,
            key.ceiledPixelWidth);
        return seed;
      }
    };
  };

 public:
  using Weak = std::weak_ptr<TextMeasurer>;
  TextMeasurer(
      FontRegistry::Shared fontRegistry,
      TextStorageProvider::Shared textStorageProvider)
      : m_fontRegistry(fontRegistry), m_storageProvider(textStorageProvider) {}

  ~TextMeasurer() {
    DLOG(INFO) << "~TextMeasurer";
  };

  facebook::react::TextMeasurement measure(
      const facebook::react::AttributedStringBox& attributedStringBox,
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

  TextStorageProvider::Shared getTextStorageProvider() {
    return m_storageProvider;
  }

  void setParams(float scale) {
    m_scale = scale;
  }

 private:
  /**
   * @threadSafe
   */
  TextStorage::Shared getTextStorage(const CacheKey& key);

  /**
   * @threadSafe
   */
  void setTextStorage(
      const facebook::react::AttributedString& attributedString,
      const facebook::react::ParagraphAttributes& paragraphAttributes,
      const facebook::react::Float& pointScaleFactor,
      const facebook::react::LayoutConstraints& layoutConstraints,
      const TextStorage::Shared textStorage) const;

  TextStorageProvider::Shared m_storageProvider;
  FontRegistry::Shared m_fontRegistry;
  mutable folly::
      EvictingCacheMap<CacheKey, TextStorage::Shared, CacheKey::Hasher>
          m_textStorageCache{rnoh::textStorageThreadSafeCacheSizeCap};
  mutable std::mutex m_mutex;
  facebook::react::TextMeasureCache m_measureCache{};
  float m_scale{1.0f};
  friend class TextComponentInstance;
};

} // namespace rnoh

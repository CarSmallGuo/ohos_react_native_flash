/**
 * Copyright (c) 2025 Huawei Technologies Co., Ltd.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#pragma once

#include <yoga/YGEnums.h>
#include "RNOH/TaskExecutor/TaskExecutor.h"
#include "TaskExecutor/ThreadTaskRunner.h"
#include "TextConversions.h"
#include "TextStorageBuilder.h"
#include "react/renderer/uimanager/UIManagerNodeOperationHook.h"

namespace rnoh {

/*
 * Maximum size of the textStorageCache.
 */
constexpr auto textStorageThreadSafeCacheSizeCap = size_t{2048};

/**
 * Compares two AttributedStrings for visual equivalence in display.
 * This comparison focuses on visual appearance rather than exact data structure
 * equality.
 */
inline bool areAttributedStringEquivalentDisplayWise(
    const facebook::react::AttributedString& lhs,
    const facebook::react::AttributedString& rhs) {
  if (lhs.isEmpty() || rhs.isEmpty()) {
    return lhs.isEmpty() && rhs.isEmpty();
  }

  size_t iChar = 0, jChar = 0;
  size_t iFrag = 0, jFrag = 0;

  // Process character-by-character until one is exhausted
  while (iFrag < lhs.getFragments().size() &&
         jFrag < rhs.getFragments().size()) {
    const auto& lhsFragment = lhs.getFragments()[iFrag];
    const auto& rhsFragment = rhs.getFragments()[jFrag];

    bool lhsIsAttachment = lhsFragment.isAttachment();
    bool rhsIsAttachment = rhsFragment.isAttachment();

    if (lhsIsAttachment != rhsIsAttachment) {
      return false;
    }

    if (lhsIsAttachment /*&& rhsIsAttachment*/) {
      // Handle attachment comparison
      if (lhsFragment.parentShadowView.layoutMetrics.frame.size !=
          rhsFragment.parentShadowView.layoutMetrics.frame.size) {
        return false;
      }

      // Move to next fragments
      iFrag++;
      jFrag++;
      iChar = 0;
      jChar = 0;
    } else {
      // Handle text comparison

      // Compare text attributes only at the start of fragments
      // Since all characters in a fragment share the same attributes,
      // we only need to check when we begin a new fragment
      if ((iChar == 0 || jChar == 0) &&
          lhsFragment.textAttributes != rhsFragment.textAttributes) {
        return false;
      }

      if (lhsFragment.string[iChar] != rhsFragment.string[jChar]) {
        return false;
      }

      // Move to next character
      iChar++;
      jChar++;

      // Move to next fragment if current one is exhausted
      if (iChar >= lhsFragment.string.size()) {
        iFrag++;
        iChar = 0;
      }
      if (jChar >= rhsFragment.string.size()) {
        jFrag++;
        jChar = 0;
      }
    }
  }

  // Both strings must be fully consumed to be equivalent
  return iFrag == lhs.getFragments().size() &&
      jFrag == rhs.getFragments().size();
}

/**
 * Generates a hash value for an AttributedString based on its visual
 * appearance. This hash considers visual properties rather than exact object
 * structure, making it suitable for display-related caching and comparison.
 */
inline size_t attributedStringHashDisplayWise(
    const facebook::react::AttributedString& attributedString) {
  auto seed = size_t{0};
  const auto& fragments = attributedString.getFragments();

  // Process each fragment in the attributed string
  for (size_t i = 0; i < fragments.size(); i++) {
    const auto& fragment = fragments[i];

    if (fragment.isAttachment()) {
      // For attachments, hash the layout size (visual representation)
      seed = folly::hash::hash_combine(
          seed, fragment.parentShadowView.layoutMetrics.frame.size);
    } else {
      // For text fragments, hash the text attributes
      seed = folly::hash::hash_combine(seed, fragment.textAttributes);

      // Combine consecutive text fragments with identical attributes
      // This treats visually continuous text as a single unit
      std::string combinedString = fragment.string;
      size_t j = i + 1;

      // Merge subsequent fragments with same text attributes
      while (j < fragments.size() && !fragments[j].isAttachment() &&
             fragments[j].textAttributes == fragment.textAttributes) {
        combinedString += fragments[j].string;
        j++;
      }

      seed = folly::hash::hash_combine(seed, combinedString);

      i = j - 1;
    }
  }

  return seed;
}

class TextStorageProvider
    : public facebook::react::UIManagerNodeOperationHook,
      public std::enable_shared_from_this<TextStorageProvider> {
  using ShadowNode = facebook::react::ShadowNode;

 public:
  using Weak = std::weak_ptr<TextStorageProvider>;
  using Shared = std::shared_ptr<TextStorageProvider>;
  TextStorageProvider(FontRegistry::Shared fontRegistry)
      : m_fontRegistry(std::move(fontRegistry)) {}

  ~TextStorageProvider() {
    DLOG(INFO) << "~TextStorageProvider";
  };

  void uiManagerDidCreateShadowNode(
      const ShadowNode& shadowNode) noexcept override;

  void uiManagerDidCloneShadowNode(
      const ShadowNode& shadowNode,
      const ShadowNode& clonedShadowNode) noexcept override {}

  void uiManagerDidAppendChildNode(
      const ShadowNode& parentShadowNode,
      const ShadowNode& childShadowNode) noexcept override;

  /**
   * @threadSafe
   */
  TextStorage::Shared get(
      const facebook::react::AttributedString& attributedString,
      const facebook::react::ParagraphAttributes& paragraphAttributes,
      const facebook::react::TextLayoutContext& layoutContext,
      const facebook::react::LayoutConstraints& layoutConstraints,
      std::function<bool(TextStorage::Shared)> validator) const;

  /**
   * @threadSafe
   */
  void clear();

  void setParams(float scale, float fontScale);

 private:
  /**
   * @threadSafe
   */
  void emplaceBuilder(
      facebook::react::Tag tag,
      const facebook::react::TextAttributes& textAttributes,
      YGDirection direction,
      const facebook::react::ParagraphAttributes& paragraphAttributes);

  /**
   * @threadSafe
   */
  void updateBuilder(
      facebook::react::Tag tag,
      const facebook::react::AttributedString::Fragments& rawFragments);

  /**
   * @threadSafe
   */
  void completeBuilder(facebook::react::Tag tag);

  /**
   * @threadSafe
   */
  void eraseBuilder(facebook::react::Tag tag);

  class UnwrappedCacheKey final {
   public:
    const facebook::react::AttributedString attributedString;
    const facebook::react::ParagraphAttributes paragraphAttributes;
    const facebook::react::TextLayoutContext layoutContext;

    bool operator==(const UnwrappedCacheKey& other) const {
      return areAttributedStringEquivalentDisplayWise(
                 attributedString, other.attributedString) &&
          paragraphAttributes == other.paragraphAttributes &&
          layoutContext == other.layoutContext;
    }
    struct Hasher {
      size_t operator()(const UnwrappedCacheKey& key) const {
        return folly::hash::hash_combine(
            0,
            attributedStringHashDisplayWise(key.attributedString),
            key.paragraphAttributes,
            key.layoutContext.pointScaleFactor);
      }
    };
  };

  std::unordered_map<facebook::react::Tag, TextStorageBuilder>
      m_builderByParagraphTag;
  std::mutex m_builderMutex;

  mutable folly::EvictingCacheMap<
      UnwrappedCacheKey,
      TextStorage::Shared,
      UnwrappedCacheKey::Hasher>
      m_unwrappedCache{rnoh::textStorageThreadSafeCacheSizeCap};
  mutable std::mutex m_unwrappedMutex;

  FontRegistry::Shared m_fontRegistry;
  float m_fontScale{1.0f};
  float m_scale{1.0f};
};

} // namespace rnoh

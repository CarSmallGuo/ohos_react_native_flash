/**
 * Copyright (c) 2025 Huawei Technologies Co., Ltd.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#pragma once

#include "ArkUITypography.h"
#include "FontRegistry.h"
#include "StyledStringWrapper.h"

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

  size_t iFrag = 0;
  size_t iChar = 0;
  size_t jFrag = 0;
  size_t jChar = 0;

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

/**
 * @threadSafe
 */
class TextStorage {
  using AttributedString = facebook::react::AttributedString;
  using ParagraphAttributes = facebook::react::ParagraphAttributes;
  using TextLayoutContext = facebook::react::TextLayoutContext;
  using LayoutConstraints = facebook::react::LayoutConstraints;

 public:
  using Shared = std::shared_ptr<TextStorage>;

  const StyledStringWrapper styledString;
  const ArkUITypography arkUITypography;
  const facebook::react::Float pointScaleFactor;
  const facebook::react::TextMeasurement measurement;
  const px leftPadding;

  static TextStorage::Shared create(
      AttributedString const& attributedString,
      ParagraphAttributes const& paragraphAttributes,
      TextLayoutContext const& layoutContext,
      LayoutConstraints const& layoutConstraints,
      FontRegistry const& fontRegistry);

  static px getLeftPadding(
      const ArkUITypography& arkUITypography,
      OH_Drawing_TextAlign textAlign,
      OH_Drawing_TextDirection textDirection) {
    enum FinalAlign { LEFT, CENTER, RIGHT };
    FinalAlign finalAlign;

    switch (textAlign) {
      case OH_Drawing_TextAlign::TEXT_ALIGN_LEFT:
        finalAlign = LEFT;
        break;
      case OH_Drawing_TextAlign::TEXT_ALIGN_CENTER:
        finalAlign = CENTER;
        break;
      case OH_Drawing_TextAlign::TEXT_ALIGN_RIGHT:
        finalAlign = RIGHT;
        break;
      case OH_Drawing_TextAlign::TEXT_ALIGN_START:
        finalAlign =
            (textDirection == OH_Drawing_TextDirection::TEXT_DIRECTION_LTR)
            ? LEFT
            : RIGHT;
        break;
      case OH_Drawing_TextAlign::TEXT_ALIGN_END:
        finalAlign =
            (textDirection == OH_Drawing_TextDirection::TEXT_DIRECTION_LTR)
            ? RIGHT
            : LEFT;
        break;
      default:
        finalAlign = LEFT;
        break;
    }

    switch (finalAlign) {
      case LEFT:
        return 0.0;
      case CENTER:
        return OH_Drawing_TypographyGetMaxWidth(arkUITypography.get()) -
            OH_Drawing_TypographyGetLongestLine(arkUITypography.get()) / 2.0;
      case RIGHT:
        return OH_Drawing_TypographyGetMaxWidth(arkUITypography.get()) -
            OH_Drawing_TypographyGetLongestLine(arkUITypography.get());
      default:
        return 0.0;
    }
  }

  TextStorage(
      StyledStringWrapper&& styledString,
      ArkUITypography&& arkUITypography)
      : styledString(styledString),
        arkUITypography(arkUITypography),
        pointScaleFactor(styledString.m_scale),
        measurement(arkUITypography.getMeasurement()),
        leftPadding(getLeftPadding(
            arkUITypography,
            styledString.m_textAlign,
            styledString.m_textDirection)) {}

 private:
  static TextStorage::Shared findFitFontSize(
      int maxFontSize,
      facebook::react::AttributedString const& attributedString,
      facebook::react::ParagraphAttributes const& paragraphAttributes,
      facebook::react::TextLayoutContext const& layoutContext,
      facebook::react::LayoutConstraints const& layoutConstraints,
      FontRegistry const& fontRegistry);
};

} // namespace rnoh

/**
 * Copyright (c) 2024 Huawei Technologies Co., Ltd.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include "TextMeasurer.h"
#include <cxxreact/SystraceSection.h>
#include <codecvt>
#include "TextStorage.h"

namespace rnoh {

using TextMeasurement = facebook::react::TextMeasurement;
using AttributedString = facebook::react::AttributedString;
using ParagraphAttributes = facebook::react::ParagraphAttributes;
using LayoutConstraints = facebook::react::LayoutConstraints;

facebook::react::TextMeasurement TextMeasurer::measure(
    const facebook::react::AttributedStringBox& attributedStringBox,
    const facebook::react::ParagraphAttributes& paragraphAttributes,
    const facebook::react::TextLayoutContext& layoutContext,
    facebook::react::LayoutConstraints layoutConstraints) {
  facebook::react::SystraceSection s("#RNOH::TextMeasurer::measure");
  const auto& attributedString = attributedStringBox.getValue();
  TextStorage::Shared textStorage;
  if (!attributedString.isEmpty()) {
    textStorage = m_preMeasurer->extractMapped(
        attributedString.getFragments()[0].parentShadowView.tag);
  }

  if (textStorage) {
    textStorage->arkUITypography.layout(layoutConstraints.maximumSize.width);
  } else {
    textStorage = TextStorage::createTextStorage(
        attributedString,
        paragraphAttributes,
        layoutContext,
        layoutConstraints,
        *m_fontRegistry);
  }
  setTextStorage(
      attributedString,
      paragraphAttributes,
      layoutContext,
      layoutConstraints,
      textStorage);
  return textStorage->arkUITypography.getMeasurement(layoutConstraints);
}
facebook::react::LinesMeasurements TextMeasurer::measureLines(
    const facebook::react::AttributedStringBox& attributedStringBox,
    const facebook::react::ParagraphAttributes& paragraphAttributes,
    const facebook::react::Size& size) {
  auto& attributedString = attributedStringBox.getValue();
  auto textStorage = TextStorage::createTextStorage(
      attributedString, paragraphAttributes, {}, {size, size}, *m_fontRegistry);
  auto& typography = textStorage->arkUITypography;
  std::stringstream ss;
  bool hasAttachmentCharacter = false;
  for (auto const& fragment : attributedString.getFragments()) {
    if (fragment.isAttachment()) {
      hasAttachmentCharacter = true;
    }
    ss << fragment.string;
  }
  std::u16string u16Text =
      std::wstring_convert<std::codecvt_utf8_utf16<char16_t>, char16_t>{}
          .from_bytes(ss.str());
  return typography.getLinesMeasurements(u16Text, hasAttachmentCharacter);
};

void TextMeasurer::setTextStorage(
    const facebook::react::AttributedString& attributedString,
    const facebook::react::ParagraphAttributes& paragraphAttributes,
    const facebook::react::TextLayoutContext& layoutContext,
    const facebook::react::LayoutConstraints& layoutConstraints,
    TextStorage::Shared textStorage) {
  // When TextComponentInstance reuses TextStorage from TextMeasurer, the text
  // has incorrect position (platform bug?) if text alignement is different
  // from 'left'.
  textStorage->arkUITypography.layout(
      textStorage->arkUITypography.getLongestLineWidth());
  std::lock_guard<std::mutex> lock(m_mutex);
  m_textStorageCache.set(
      CacheKey::create(
          attributedString,
          paragraphAttributes,
          layoutContext,
          textStorage->arkUITypography.getMeasurement(layoutConstraints)
              .size.width),
      textStorage);
}

TextStorage::Shared TextMeasurer::getTextStorage(const CacheKey& key) {
  std::lock_guard<std::mutex> lock(m_mutex);
  // right/left may be ceil/floor to integer, make width = right - left have
  // error of 2 at most
  // errors ordered by frequency
  static constexpr std::array<px, 4> errors = {-1, 0, +1, -2};
  for (auto error : errors) {
    auto it = m_textStorageCache.find(
        {key.attributedString,
         key.paragraphAttributes,
         key.layoutContext,
         key.ceiledWidth + error});
    if (it != m_textStorageCache.end()) {
      return it->second;
    }
  }
  return nullptr;
}

} // namespace rnoh

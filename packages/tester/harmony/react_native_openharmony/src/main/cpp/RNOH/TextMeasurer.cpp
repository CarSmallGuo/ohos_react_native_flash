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
    const facebook::react::AttributedString& attributedString,
    const facebook::react::ParagraphAttributes& paragraphAttributes,
    const facebook::react::TextLayoutContext& layoutContext,
    const facebook::react::LayoutConstraints& layoutConstraints) const {
  facebook::react::SystraceSection s("#RNOH::TextMeasurer::measure");
  TextStorage::Shared textStorage = TextStorageProvider::get(
      attributedString,
      paragraphAttributes,
      layoutContext,
      layoutConstraints,
      [](TextStorage::Shared textStorage) { return true; });
  auto clampedSize =
      facebook::react::LayoutConstraints{
          layoutConstraints.minimumSize,
          {layoutConstraints.maximumSize.width,
           std::numeric_limits<facebook::react::Float>::infinity()},
          layoutConstraints.layoutDirection}
          .clamp(textStorage->measurement.size);
  std::lock_guard<std::mutex> lock(m_zeroLeftPaddingMutex);
  if (std::fabs(textStorage->leftPadding) < 1) {
    m_zeroLeftPaddingCache.set(
        {attributedString,
         paragraphAttributes,
         layoutContext,
         static_cast<int>(
             ceil(clampedSize.width * layoutContext.pointScaleFactor))},
        textStorage);
  }
  return {clampedSize, textStorage->measurement.attachments};
}

TextStorage::Shared TextMeasurer::getHostTextStorage(
    const facebook::react::AttributedString& attributedString,
    const facebook::react::ParagraphAttributes& paragraphAttributes,
    const facebook::react::TextLayoutContext& layoutContext,
    const facebook::react::Size& size) const {
  // right/left may be ceil/floor to integer, make width = right - left have
  // error of 2 at most
  // errors ordered by frequency
  static constexpr std::array<int, 4> errors = {-1, 0, +1, -2};
  auto ceiledPixelWidth =
      static_cast<int>(ceil(size.width * layoutContext.pointScaleFactor));
  {
    std::lock_guard<std::mutex> lock(m_zeroLeftPaddingMutex);
    for (auto error : errors) {
      auto it = m_zeroLeftPaddingCache.find(
          {attributedString,
           paragraphAttributes,
           layoutContext,
           ceiledPixelWidth + error});
      if (it != m_zeroLeftPaddingCache.end()) {
        return it->second;
      }
    }
  }
  TextStorage::Shared textStorage = TextStorageProvider::get(
      attributedString,
      paragraphAttributes,
      layoutContext,
      {size, size},
      [](TextStorage::Shared textStorage) {
        return std::fabs(textStorage->leftPadding) < 1;
      });

  std::lock_guard<std::mutex> lock(m_zeroLeftPaddingMutex);
  m_zeroLeftPaddingCache.set(
      {attributedString, paragraphAttributes, layoutContext, ceiledPixelWidth},
      textStorage);
  return textStorage;
}

facebook::react::LinesMeasurements TextMeasurer::measureLines(
    const facebook::react::AttributedStringBox& attributedStringBox,
    const facebook::react::ParagraphAttributes& paragraphAttributes,
    const facebook::react::Size& size) const {
  facebook::react::SystraceSection s("#RNOH::TextMeasurer::measureLines");
  const auto& attributedString = attributedStringBox.getValue();
  auto paragraphAttributesWithoutMaxLines = paragraphAttributes;
  paragraphAttributesWithoutMaxLines.maximumNumberOfLines = {};
  auto textStorage = TextStorage::create(
      attributedString,
      paragraphAttributesWithoutMaxLines,
      {1.0},
      {size, size},
      *m_fontRegistry);
  auto& typography = textStorage->arkUITypography;
  bool hasAttachmentCharacter = false;
  for (auto const& fragment : attributedString.getFragments()) {
    if (fragment.isAttachment()) {
      hasAttachmentCharacter = true;
      break;
    }
  }
  std::u16string u16Text =
      std::wstring_convert<std::codecvt_utf8_utf16<char16_t>, char16_t>{}
          .from_bytes(attributedString.getString());
  return typography.getLinesMeasurements(u16Text, hasAttachmentCharacter);
};

} // namespace rnoh

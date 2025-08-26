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
    const facebook::react::LayoutConstraints& layoutConstraints,
    std::shared_ptr<void> hostTextStorage) const {
  facebook::react::SystraceSection s("#RNOH::TextMeasurer::measure");
  const auto& attributedString = attributedStringBox.getValue();
  facebook::react::TextMeasureCacheKey key{
      attributedString, paragraphAttributes, layoutConstraints};
  auto measurement = m_measureCache.get(key);
  if (!measurement.has_value()) {
    measurement =
        std::static_pointer_cast<TextStorage>(
            getHostTextStorage(
                attributedString, paragraphAttributes, layoutConstraints))
            ->measurement;
    m_measureCache.set(key, measurement.value());
  } else if (!attributedString.isEmpty()) {
    auto textStorage = m_storageProvider->extractTextStorage(
        attributedString.getFragments()[0].parentShadowView.tag,
        layoutConstraints.maximumSize.width);
    if (textStorage != nullptr) {
      setTextStorage(
          attributedString,
          paragraphAttributes,
          m_scale,
          layoutConstraints,
          textStorage);
    }
  }
  return {
      facebook::react::LayoutConstraints{
          layoutConstraints.minimumSize,
          {layoutConstraints.maximumSize.width,
           std::numeric_limits<facebook::react::Float>::infinity()},
          layoutConstraints.layoutDirection}
          .clamp(measurement.value().size),
      measurement.value().attachments};
}

std::shared_ptr<void> TextMeasurer::getHostTextStorage(
    const facebook::react::AttributedString& attributedString,
    const facebook::react::ParagraphAttributes& paragraphAttributes,
    const facebook::react::LayoutConstraints& layoutConstraints) const {
  facebook::react::SystraceSection s("#RNOH::TextMeasurer::getHostTextStorage");
  TextStorage::Shared textStorage;
  if (!attributedString.isEmpty()) {
    textStorage = m_storageProvider->extractTextStorage(
        attributedString.getFragments()[0].parentShadowView.tag,
        layoutConstraints.maximumSize.width);
  }

  if (textStorage == nullptr) {
    textStorage = TextStorage::create(
        attributedString,
        paragraphAttributes,
        m_scale,
        layoutConstraints,
        *m_fontRegistry);
  }
  setTextStorage(
      attributedString,
      paragraphAttributes,
      m_scale,
      layoutConstraints,
      textStorage);
  return textStorage;
}
facebook::react::LinesMeasurements TextMeasurer::measureLines(
    const facebook::react::AttributedString& attributedString,
    const facebook::react::ParagraphAttributes& paragraphAttributes,
    const facebook::react::Size& size) const {
  auto paragraphAttributesWithoutMaxLines = paragraphAttributes;
  paragraphAttributesWithoutMaxLines.maximumNumberOfLines = {};
  auto textStorage = TextStorage::create(
      attributedString,
      paragraphAttributesWithoutMaxLines,
      1.0,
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

void TextMeasurer::setTextStorage(
    const facebook::react::AttributedString& attributedString,
    const facebook::react::ParagraphAttributes& paragraphAttributes,
    const facebook::react::Float& pointScaleFactor,
    const facebook::react::LayoutConstraints& layoutConstraints,
    TextStorage::Shared textStorage) const {
  std::lock_guard<std::mutex> lock(m_mutex);
  m_textStorageCache.set(
      CacheKey::create(
          attributedString,
          paragraphAttributes,
          pointScaleFactor,
          layoutConstraints,
          textStorage->measurement.size),
      textStorage);
}

TextStorage::Shared TextMeasurer::getTextStorage(const CacheKey& key) {
  std::lock_guard<std::mutex> lock(m_mutex);
  // right/left may be ceil/floor to integer, make width = right - left have
  // error of 2 at most
  // errors ordered by frequency
  static constexpr std::array<int, 4> errors = {-1, 0, +1, -2};
  for (auto error : errors) {
    auto it = m_textStorageCache.find(
        {key.attributedString,
         key.paragraphAttributes,
         key.pointScaleFactor,
         key.ceiledPixelWidth + error});
    if (it != m_textStorageCache.end()) {
      return it->second;
    }
  }
  return nullptr;
}

} // namespace rnoh

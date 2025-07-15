/**
 * Copyright (c) 2024 Huawei Technologies Co., Ltd.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include "TextPreMeasurer.h"

namespace rnoh {

using TextMeasurement = facebook::react::TextMeasurement;
using AttributedString = facebook::react::AttributedString;
using ParagraphAttributes = facebook::react::ParagraphAttributes;
using LayoutConstraints = facebook::react::LayoutConstraints;

TextStorage::Shared TextPreMeasurer::extractTextStorage(
    facebook::react::Tag firstFragmentParentTag,
    facebook::react::Float maxWidth) {
  decltype(m_textStorageByFirstFragmentParentTag)::node_type node;
  {
    std::lock_guard<std::mutex> lock(m_textStorageMutex);
    node =
        m_textStorageByFirstFragmentParentTag.extract(firstFragmentParentTag);
  }
  if (!node.empty() && node.mapped()->measurement.size.width < maxWidth) {
    return node.mapped();
  }
  return nullptr;
}

void TextPreMeasurer::emplaceBuilder(
    facebook::react::Tag tag,
    const facebook::react::TextAttributes& textAttributes,
    YGDirection direction,
    const facebook::react::ParagraphAttributes& paragraphAttributes) {
  auto baseTextAttributes =
      facebook::react::TextAttributes::defaultTextAttributes();
  baseTextAttributes.fontSizeMultiplier = m_fontScale;
  baseTextAttributes.apply(textAttributes);
  baseTextAttributes.layoutDirection = direction == YGDirectionRTL
      ? facebook::react::LayoutDirection::RightToLeft
      : facebook::react::LayoutDirection::LeftToRight;
  std::lock_guard<std::mutex> lock(m_builderByParagraphTagMutex);
  RNOH_ASSERT(!m_builderByParagraphTag.contains(tag));
  m_builderByParagraphTag.emplace(
      std::piecewise_construct,
      std::forward_as_tuple(tag),
      std::forward_as_tuple(
          paragraphAttributes,
          std::move(baseTextAttributes),
          facebook::react::TextLayoutContext{m_scale},
          m_fontRegistry));
}

void TextPreMeasurer::updateBuilder(
    facebook::react::Tag tag,
    const Fragments& rawFragments) {
  decltype(m_builderByParagraphTag)::node_type node;
  {
    std::lock_guard<std::mutex> lock(m_builderByParagraphTagMutex);
    node = m_builderByParagraphTag.extract(tag);
  }
  if (node.empty()) {
    return;
  }

  //  The lock is released while editing.
  //  Thread safety is guaranteed by value's threadGuard
  for (const auto& rawFragment : rawFragments) {
    node.mapped().appendRawFragment(rawFragment);
  }

  {
    std::lock_guard<std::mutex> lock(m_builderByParagraphTagMutex);
    m_builderByParagraphTag.insert(std::move(node));
  }
}

void TextPreMeasurer::completeBuilder(facebook::react::Tag tag) {
  decltype(m_builderByParagraphTag)::node_type node;
  {
    std::lock_guard<std::mutex> lock(m_builderByParagraphTagMutex);
    node = m_builderByParagraphTag.extract(tag);
  }
  if (node.empty()) {
    return;
  }
  // Layout metrics are not ready yet
  // layout into a line
  node.mapped().layoutTypography(
      std::numeric_limits<facebook::react::Float>::max());

  if (!node.mapped().empty()) {
    std::lock_guard<std::mutex> lock(m_textStorageMutex);
    m_textStorageByFirstFragmentParentTag.emplace(
        node.mapped().getFirstFragmentParentTag(), node.mapped().take());
    return;
  }
}

void TextPreMeasurer::eraseBuilder(facebook::react::Tag tag) {
  {
    std::lock_guard<std::mutex> lock(m_builderByParagraphTagMutex);
    m_builderByParagraphTag.erase(tag);
  }
}

void TextPreMeasurer::clear() {
  {
    std::lock_guard<std::mutex> lock(m_builderByParagraphTagMutex);
    m_builderByParagraphTag.clear();
  }
  {
    std::lock_guard<std::mutex> lock(m_textStorageMutex);
    m_textStorageByFirstFragmentParentTag.clear();
  }
}

void TextPreMeasurer::setParams(float fontScale, float scale) {
  m_fontScale = fontScale;
  m_scale = scale;
}

} // namespace rnoh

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
    const facebook::react::LayoutConstraints& layoutConstraints) {
  {
    decltype(m_textStorageByFirstFragmentParentTag)::node_type node;
    {
      std::lock_guard<std::mutex> lock(m_textStorageMutex);
      node =
          m_textStorageByFirstFragmentParentTag.extract(firstFragmentParentTag);
    }
    if (!node.empty()) {
      if (node.mapped()->arkUITypography.getLongestLineWidth() >
          layoutConstraints.maximumSize.width) {
        node.mapped()->arkUITypography.layout(
            layoutConstraints.maximumSize.width);
      }
      return node.mapped();
    }
  }
  {
    decltype(m_styledStringByFirstFragmentParentTag)::node_type node;
    {
      std::lock_guard<std::mutex> lock(
          m_styledStringByFirstFragmentParentTagMutex);
      node = m_styledStringByFirstFragmentParentTag.extract(
          firstFragmentParentTag);
    }
    if (!node.empty()) {
      ArkUITypography typography{
          node.mapped().get(),
          node.mapped().m_attachmentCount,
          node.mapped().m_fragmentLengths,
          layoutConstraints.maximumSize.width,
          m_scale};
      return std::make_shared<TextStorage>(
          std::move(node.mapped()), std::move(typography));
    }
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
  static constexpr double LENGTH_THRESHOLD = 2800;
  if (node.mapped().getEstimatedLength() <= LENGTH_THRESHOLD) {
    // Layout values are not ready yet
    // layout into a line if string is short
    node.mapped().layoutTypography(
        std::numeric_limits<facebook::react::Float>::max());
  }

  if (node.mapped().hasStorage()) {
    std::lock_guard<std::mutex> lock(m_textStorageMutex);
    m_textStorageByFirstFragmentParentTag.emplace(
        node.mapped().getFirstFragmentParentTag(), node.mapped().takeStorage());
    return;
  } else if (node.mapped().hasStyledString()) {
    std::lock_guard<std::mutex> lock(
        m_styledStringByFirstFragmentParentTagMutex);
    m_styledStringByFirstFragmentParentTag.emplace(
        node.mapped().getFirstFragmentParentTag(),
        node.mapped().takeStyledString());
    return;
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
  {
    std::lock_guard<std::mutex> lock(
        m_styledStringByFirstFragmentParentTagMutex);
    m_styledStringByFirstFragmentParentTag.clear();
  }
}

void TextPreMeasurer::setParams(float fontScale, float scale) {
  m_fontScale = fontScale;
  m_scale = scale;
}

} // namespace rnoh

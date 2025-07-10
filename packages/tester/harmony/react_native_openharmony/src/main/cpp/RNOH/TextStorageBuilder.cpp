/**
 * Copyright (c) 2025 Huawei Technologies Co., Ltd.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include "TextStorageBuilder.h"
#include "Assert.h"

namespace rnoh {

void TextStorageBuilder::appendRawFragment(const Fragment& rawFragment) {
  m_threadGuard.assertThread();
  ensureUnsealed();

  if (rawFragment.string.empty()) {
    return;
  }

  if (!m_styledString.has_value()) {
    m_firstFragmentParentTag = rawFragment.parentTag;
    facebook::react::TextAttributes textAttributes = m_baseTextAttributes;
    textAttributes.apply(rawFragment.textAttributes);
    m_typographyStyle.apply(textAttributes);
    m_styledString.emplace(
        m_typographyStyle.get(),
        m_fontRegistry->getFontCollection(),
        m_fontRegistry->getThemeFontFamily(),
        m_layoutContext.pointScaleFactor);
  }

  if (rawFragment.string ==
      facebook::react::AttributedString::Fragment::AttachmentCharacter()) {
    m_styledString->addAttachment(rawFragment.parentSize);
  } else {
    facebook::react::TextAttributes textAttributes = m_baseTextAttributes;
    textAttributes.apply(rawFragment.textAttributes);
    m_estimatedLength += rawFragment.string.size() *
        TextConversions::getOHDrawingFontSize(
                             textAttributes, m_layoutContext.pointScaleFactor);
    m_styledString->addText(rawFragment.string, textAttributes);
  }
}

void TextStorageBuilder::layoutTypography(facebook::react::Float maxWidth) {
  m_threadGuard.assertThread();
  ensureUnsealed();
  if (m_typography.has_value()) {
    m_typography->layout(maxWidth);
    return;
  }
  if (m_styledString.has_value()) {
    m_typography.emplace(
        m_styledString->get(),
        m_styledString->m_attachmentCount,
        m_styledString->m_fragmentLengths,
        maxWidth,
        m_layoutContext.pointScaleFactor);
  }
}

TextStorage::Shared TextStorageBuilder::takeStorage() {
  m_threadGuard.assertThread();
  ensureUnsealed();
  seal();
  return std::make_shared<TextStorage>(
      std::move(m_styledString).value(), std::move(m_typography).value());
}

StyledStringWrapper TextStorageBuilder::takeStyledString() {
  m_threadGuard.assertThread();
  ensureUnsealed();
  seal();
  return std::move(m_styledString).value();
}

} // namespace rnoh

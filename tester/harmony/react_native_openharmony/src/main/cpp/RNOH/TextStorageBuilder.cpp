/**
 * Copyright (c) 2025 Huawei Technologies Co., Ltd.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include "TextStorageBuilder.h"

namespace rnoh {

void TextStorageBuilder::appendRawFragment(const Fragment& rawFragment) {
  m_threadGuard.assertThread();
  ensureUnsealed();

  if (rawFragment.string.empty() || m_estimatedLength > LENGTH_THRESHOLD) {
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
        m_scale,
        m_maxFontScale);
  }

  facebook::react::TextAttributes textAttributes = m_baseTextAttributes;
  textAttributes.apply(rawFragment.textAttributes);
  m_estimatedLength += rawFragment.string.size() *
      getOHDrawingFontSize(textAttributes, m_scale, m_maxFontScale);
  if (m_estimatedLength <= LENGTH_THRESHOLD) {
    m_styledString->addText(rawFragment.string, textAttributes);
  }
}

void TextStorageBuilder::layoutTypography(vp maxWidth) {
  m_threadGuard.assertThread();
  ensureUnsealed();
  if (m_estimatedLength > LENGTH_THRESHOLD) {
    return;
  }
  if (m_styledString.has_value()) {
    m_typography.emplace(
        m_styledString->get(),
        m_styledString->m_attachmentCount,
        m_styledString->m_fragmentLengths,
        maxWidth,
        m_scale);
  }
}

TextStorage::Shared TextStorageBuilder::build() {
  m_threadGuard.assertThread();
  ensureUnsealed();
  seal();
  return std::make_shared<TextStorage>(
      std::move(m_styledString).value(), std::move(m_typography).value(), facebook::react::LayoutConstraints{});
}

} // namespace rnoh

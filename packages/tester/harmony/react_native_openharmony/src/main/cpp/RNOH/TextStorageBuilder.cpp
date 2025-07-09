/**
 * Copyright (c) 2025 Huawei Technologies Co., Ltd.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include "TextStorageBuilder.h"
#include "Assert.h"

namespace rnoh {

void TextStorageBuilder::appendFragment(
    const facebook::react::AttributedString::Fragment& fragment) {
  m_threadGuard.assertThread();
  ensureUnsealed();

  if (fragment.string.empty()) {
    return;
  }

  if (!m_styledString.has_value()) {
    m_firstFragmentParentTag = fragment.parentShadowView.tag;
    m_typographyStyle.apply(fragment.textAttributes);
    m_styledString.emplace(
        m_typographyStyle.get(),
        m_fontRegistry->getFontCollection(),
        m_fontRegistry->getThemeFontFamily(),
        m_layoutContext.pointScaleFactor);
  }

  m_styledString->addFragment(fragment);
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

TextStorage::Shared TextStorageBuilder::take() {
  m_threadGuard.assertThread();
  ensureUnsealed();
  seal();
  auto textStorage = std::make_shared<TextStorage>(
      std::move(m_styledString).value(), std::move(m_typography).value());
  m_styledString.reset();
  m_typography.reset();
  return textStorage;
}

} // namespace rnoh

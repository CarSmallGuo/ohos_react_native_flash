/**
 * Copyright (c) 2025 Huawei Technologies Co., Ltd.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#pragma once
#include <react/renderer/core/Sealable.h>
#include "ArkUITypography.h"
#include "StyledStringWrapper.h"
#include "TextStorage.h"
#include "ThreadGuard.h"
#include "TypographyStyleWrapper.h"

namespace rnoh {

/**
 * @internal
 */
class TextStorageBuilder final : public facebook::react::Sealable {
 public:
  TextStorageBuilder(
      const facebook::react::ParagraphAttributes& paragraphAttributes,
      facebook::react::TextAttributes&& baseTextAttributes,
      const facebook::react::TextLayoutContext& layoutContext,
      FontRegistry::Shared fontRegistry)
      : m_typographyStyle(paragraphAttributes),
        m_baseTextAttributes(baseTextAttributes),
        m_layoutContext(layoutContext),
        m_fontRegistry(fontRegistry) {}

  void appendFragment(
      const facebook::react::AttributedString::Fragment& fragment);
  void layoutTypography(facebook::react::Float maxWidth);

  facebook::react::TextAttributes getBaseTextAttributes() const {
    m_threadGuard.assertThread();
    return m_baseTextAttributes;
  }

  facebook::react::Tag getFirstFragmentParentTag() const {
    m_threadGuard.assertThread();
    return m_firstFragmentParentTag;
  }

  bool empty() const {
    m_threadGuard.assertThread();
    return !m_styledString.has_value() || !m_typography.has_value();
  }

  TextStorage::Shared take();

 private:
  TypographyStyleWrapper m_typographyStyle;
  std::optional<StyledStringWrapper> m_styledString;
  std::optional<ArkUITypography> m_typography;

  facebook::react::Tag m_firstFragmentParentTag;
  const facebook::react::TextAttributes m_baseTextAttributes;
  facebook::react::TextLayoutContext m_layoutContext;

  FontRegistry::Shared m_fontRegistry;
  ThreadGuard m_threadGuard;
};

} // namespace rnoh

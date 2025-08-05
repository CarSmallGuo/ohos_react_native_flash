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
#include "TextConversions.h"
#include "TextStorage.h"
#include "ThreadGuard.h"
#include "TypographyStyleWrapper.h"

namespace rnoh {

/**
 * @internal
 */
class TextStorageBuilder final : public facebook::react::Sealable {
 public:
  // builders that are longer than the threshold are discarded
  static constexpr double LENGTH_THRESHOLD = 2800;
  TextStorageBuilder(
      const facebook::react::ParagraphAttributes& paragraphAttributes,
      facebook::react::TextAttributes&& baseTextAttributes,
      facebook::react::Float pointScaleFactor,
      FontRegistry::Shared fontRegistry)
      : m_typographyStyle(paragraphAttributes),
        m_baseTextAttributes(baseTextAttributes),
        m_scale(pointScaleFactor),
        m_maxFontScale(paragraphAttributes.maxFontSizeMultiplier),
        m_fontRegistry(fontRegistry),
        m_estimatedLength(0) {}

  void appendRawFragment(const Fragment& rawFragment);
  void layoutTypography(vp maxWidth);

  facebook::react::Tag getFirstFragmentParentTag() const {
    m_threadGuard.assertThread();
    return m_firstFragmentParentTag;
  }

  std::mutex& getMutex() {
    m_threadGuard.assertThread();
    return m_mutex;
  }

  bool empty() const {
    m_threadGuard.assertThread();
    return !m_styledString.has_value() || !m_typography.has_value();
  }

  TextStorage::Shared build();

 private:
  TypographyStyleWrapper m_typographyStyle;
  std::optional<StyledStringWrapper> m_styledString;
  std::optional<ArkUITypography> m_typography;

  facebook::react::Tag m_firstFragmentParentTag;
  const facebook::react::TextAttributes m_baseTextAttributes;
  facebook::react::Float m_scale;
  facebook::react::Float m_maxFontScale;
  vp m_maximumWidth;

  double m_estimatedLength;

  FontRegistry::Shared m_fontRegistry;
  std::mutex m_mutex;
  ThreadGuard m_threadGuard;
};

} // namespace rnoh

/**
 * Copyright (c) 2025 Huawei Technologies Co., Ltd.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include "TypographyStyleWrapper.h"
#include "RNOH/TextConversions.h"

namespace rnoh {

TypographyStyleWrapper::TypographyStyleWrapper(
    facebook::react::ParagraphAttributes const& paragraphAttributes)
    : m_typographyStyle(
          OH_Drawing_CreateTypographyStyle(),
          OH_Drawing_DestroyTypographyStyle) {
  if (paragraphAttributes.ellipsizeMode !=
      facebook::react::EllipsizeMode::Clip) {
    OH_Drawing_SetTypographyTextEllipsis(m_typographyStyle.get(), "...");
    OH_Drawing_SetTypographyTextEllipsisModal(
        m_typographyStyle.get(),
        TextConversions::mapEllipsizeMode(paragraphAttributes.ellipsizeMode));
  }

  if (paragraphAttributes.maximumNumberOfLines > 0) {
    OH_Drawing_SetTypographyTextMaxLines(
        m_typographyStyle.get(), paragraphAttributes.maximumNumberOfLines);
  }

  OH_Drawing_SetTypographyTextWordBreakType(
      m_typographyStyle.get(),
      TextConversions::getArkUIWordBreakStrategy(
          paragraphAttributes.textBreakStrategy));

  if (paragraphAttributes.writingDirection ==
      facebook::react::WritingDirection::LeftToRight) {
    OH_Drawing_SetTypographyTextDirection(
        m_typographyStyle.get(), TEXT_DIRECTION_LTR);
  } else if (
      paragraphAttributes.writingDirection ==
      facebook::react::WritingDirection::RightToLeft) {
    OH_Drawing_SetTypographyTextDirection(
        m_typographyStyle.get(), TEXT_DIRECTION_RTL);
  }
}

void TypographyStyleWrapper::apply(
    const facebook::react::TextAttributes& textAttributes) {
  m_threadGuard.assertThread();
  ensureUnsealed();
  auto textAlign = textAttributes.alignment;
  if (textAlign.has_value()) {
    OH_Drawing_SetTypographyTextAlign(
        m_typographyStyle.get(),
        TextConversions::getOHDrawingTextAlign(textAlign.value()));
  }
  auto textDirection = textAttributes.baseWritingDirection;
  if (textDirection.has_value()) {
    OH_Drawing_SetTypographyTextDirection(
        m_typographyStyle.get(),
        TextConversions::getOHDrawingTextDirection(textDirection.value()));
  }
  seal();
}

}; // namespace rnoh
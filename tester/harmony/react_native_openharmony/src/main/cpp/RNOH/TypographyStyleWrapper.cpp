/**
 * Copyright (c) 2025 Huawei Technologies Co., Ltd.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include "TypographyStyleWrapper.h"
#include <native_drawing/drawing_text_typography.h>
#include "RNOH/TextConversions.h"

namespace rnoh {

int32_t getOHDrawingTextAlign(const facebook::react::TextAlignment& textAlign) {
  int32_t align = OH_Drawing_TextAlign::TEXT_ALIGN_START;
  switch (textAlign) {
    case facebook::react::TextAlignment::Natural:
    case facebook::react::TextAlignment::Left:
      align = OH_Drawing_TextAlign::TEXT_ALIGN_START;
      break;
    case facebook::react::TextAlignment::Right:
      align = OH_Drawing_TextAlign::TEXT_ALIGN_END;
      break;
    case facebook::react::TextAlignment::Center:
      align = OH_Drawing_TextAlign::TEXT_ALIGN_CENTER;
      break;
    case facebook::react::TextAlignment::Justified:
      align = OH_Drawing_TextAlign::TEXT_ALIGN_JUSTIFY;
      break;
    default:
      break;
  }
  return align;
}

int32_t getOHDrawingTextDirection(
    const facebook::react::WritingDirection& writingDirection) {
  int32_t direction = OH_Drawing_TextDirection::TEXT_DIRECTION_LTR;
  switch (writingDirection) {
    case facebook::react::WritingDirection::Natural:
    case facebook::react::WritingDirection::LeftToRight:
      direction = OH_Drawing_TextDirection::TEXT_DIRECTION_LTR;
      break;
    case facebook::react::WritingDirection::RightToLeft:
      direction = OH_Drawing_TextDirection::TEXT_DIRECTION_RTL;
      break;
    default:
      break;
  }
  return direction;
}

OH_Drawing_EllipsisModal mapEllipsizeMode(
    facebook::react::EllipsizeMode ellipsizeMode) {
  switch (ellipsizeMode) {
    case facebook::react::EllipsizeMode::Head:
      return ELLIPSIS_MODAL_HEAD;
    case facebook::react::EllipsizeMode::Middle:
      return ELLIPSIS_MODAL_MIDDLE;
    case facebook::react::EllipsizeMode::Tail:
      return ELLIPSIS_MODAL_TAIL;
    default:
      return ELLIPSIS_MODAL_TAIL;
  }
}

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
        mapEllipsizeMode(paragraphAttributes.ellipsizeMode));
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
        m_typographyStyle.get(), getOHDrawingTextAlign(textAlign.value()));
  }
  auto textDirection = textAttributes.baseWritingDirection;
  if (textDirection.has_value()) {
    OH_Drawing_SetTypographyTextDirection(
        m_typographyStyle.get(),
        getOHDrawingTextDirection(textDirection.value()));
  }
  seal();
}

}; // namespace rnoh
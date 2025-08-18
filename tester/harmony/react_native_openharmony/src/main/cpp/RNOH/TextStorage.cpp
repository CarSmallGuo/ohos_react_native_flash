/**
 * Copyright (c) 2025 Huawei Technologies Co., Ltd.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include "TextStorage.h"

namespace rnoh {

TextStorage::Shared TextStorage::create(
    facebook::react::AttributedString const& attributedString,
    facebook::react::ParagraphAttributes const& paragraphAttributes,
    facebook::react::Float pointScaleFactor,
    facebook::react::LayoutConstraints const& layoutConstraints,
    FontRegistry const& fontRegistry) {
  if (paragraphAttributes.adjustsFontSizeToFit) {
    int maxFontSize = 0;
    for (const auto& fragment : attributedString.getFragments()) {
      maxFontSize =
          std::max(maxFontSize, (int)fragment.textAttributes.fontSize);
    }
    return findFitFontSize(
        maxFontSize,
        attributedString,
        paragraphAttributes,
        pointScaleFactor,
        layoutConstraints,
        fontRegistry);
  }

  auto styledString = StyledStringWrapper::createStyledString(
      attributedString, paragraphAttributes, pointScaleFactor, fontRegistry);
  auto typography = ArkUITypography(
      styledString.get(),
      styledString.m_attachmentCount,
      styledString.m_fragmentLengths,
      layoutConstraints.maximumSize.width,
      pointScaleFactor);
  return std::make_shared<TextStorage>(
      std::move(styledString), std::move(typography), layoutConstraints);
}

auto TextStorage::findFitFontSize(
    int maxFontSize,
    facebook::react::AttributedString const& attributedString,
    facebook::react::ParagraphAttributes const& paragraphAttributes,
    facebook::react::Float pointScaleFactor,
    facebook::react::LayoutConstraints const& layoutConstraints,
    FontRegistry const& fontRegistry) -> TextStorage::Shared {
  // check if already fit
  auto finalStyledString = StyledStringWrapper::createStyledString(
      attributedString, paragraphAttributes, pointScaleFactor, fontRegistry);
  auto finalTypography = ArkUITypography(
      finalStyledString.get(),
      finalStyledString.m_attachmentCount,
      finalStyledString.m_fragmentLengths,
      layoutConstraints.maximumSize.width,
      pointScaleFactor);

  if (finalTypography.getHeight() <= layoutConstraints.maximumSize.height &&
      (paragraphAttributes.maximumNumberOfLines == 0 ||
       !finalTypography.didExceedMaxLines())) {
    return std::make_shared<TextStorage>(
        std::move(finalStyledString), std::move(finalTypography), layoutConstraints);
  }

  auto fittedAttributedString = attributedString;

  // init params
  int minFontSize = 1;
  if (!isnan(paragraphAttributes.minimumFontScale)) {
    minFontSize = ceil(paragraphAttributes.minimumFontScale * maxFontSize);
  }
  int finalFontSize = minFontSize;
  int initFontSize = maxFontSize;
  // find fit fontSize
  while (minFontSize <= maxFontSize) {
    int curFontSize = ceil((minFontSize + maxFontSize) * 1.0 / 2);
    float ratio = 1.0 * curFontSize / initFontSize;
    for (int i = 0; i < fittedAttributedString.getFragments().size(); ++i) {
      int newFontSize = ceil(
          attributedString.getFragments()[i].textAttributes.fontSize * ratio);
      fittedAttributedString.getFragments()[i].textAttributes.fontSize =
          newFontSize;
    }

    auto styledString = StyledStringWrapper::createStyledString(
        fittedAttributedString,
        paragraphAttributes,
        pointScaleFactor,
        fontRegistry);
    auto typography = ArkUITypography(
        styledString.get(),
        styledString.m_attachmentCount,
        styledString.m_fragmentLengths,
        layoutConstraints.maximumSize.width,
        pointScaleFactor);
    if (typography.getHeight() <= layoutConstraints.maximumSize.height &&
        (paragraphAttributes.maximumNumberOfLines == 0 ||
         !typography.didExceedMaxLines())) {
      finalFontSize = curFontSize;
      minFontSize = curFontSize + 1;
    } else {
      maxFontSize = curFontSize - 1;
    }
    if (minFontSize > maxFontSize) {
      return std::make_shared<TextStorage>(
          std::move(styledString), std::move(typography), layoutConstraints);
    }
  }
  return std::make_shared<TextStorage>(
      std::move(finalStyledString), std::move(finalTypography), layoutConstraints);
}

} // namespace rnoh

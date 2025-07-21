/**
 * Copyright (c) 2025 Huawei Technologies Co., Ltd.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#pragma once

#include "ArkUITypography.h"
#include "FontRegistry.h"
#include "StyledStringWrapper.h"

namespace rnoh {

/**
 * @threadSafe
 */
class TextStorage {
  using AttributedString = facebook::react::AttributedString;
  using ParagraphAttributes = facebook::react::ParagraphAttributes;
  using LayoutConstraints = facebook::react::LayoutConstraints;
  using LayoutContext = facebook::react::TextLayoutContext;

 public:
  using Shared = std::shared_ptr<TextStorage>;

  const StyledStringWrapper styledString;
  const ArkUITypography arkUITypography;
  const facebook::react::TextMeasurement measurement;

  static TextStorage::Shared createTextStorage(
      AttributedString const& attributedString,
      ParagraphAttributes const& paragraphAttributes,
      LayoutContext const& layoutContext,
      LayoutConstraints const& layoutConstraints,
      FontRegistry const& fontRegistry);

  TextStorage(
      StyledStringWrapper&& styledString,
      ArkUITypography&& arkUITypography)
      : styledString(styledString),
        arkUITypography(arkUITypography),
        measurement(arkUITypography.getMeasurement()) {}

 private:
  static TextStorage::Shared findFitFontSize(
      int maxFontSize,
      facebook::react::AttributedString const& attributedString,
      facebook::react::ParagraphAttributes const& paragraphAttributes,
      facebook::react::TextLayoutContext const& layoutContext,
      facebook::react::LayoutConstraints const& layoutConstraints,
      FontRegistry const& fontRegistry);
};

} // namespace rnoh

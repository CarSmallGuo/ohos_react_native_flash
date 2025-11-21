/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include "TextLayoutManager.h"

namespace facebook {
namespace react {

void* TextLayoutManager::getNativeTextLayoutManager() const {
  return (void*)m_textLayoutManagerDelegate.get();
}

TextMeasurement TextLayoutManager::measure(
      const AttributedStringBox& attributedStringBox,
      const ParagraphAttributes& paragraphAttributes,
      const TextLayoutContext& layoutContext,
      const LayoutConstraints& layoutConstraints) const {
  const auto& attributedString = attributedStringBox.getValue();
  facebook::react::TextMeasureCacheKey key{
      attributedString, paragraphAttributes, layoutConstraints};
  auto cachedMeasurement = m_measureCache.get(key);
  if (cachedMeasurement.has_value()) {
    return cachedMeasurement.value();
  }
  auto measurement = m_textLayoutManagerDelegate->measure(
      attributedString,
      paragraphAttributes,
      layoutContext,
      layoutConstraints);
  m_measureCache.set(key, measurement);
  return measurement;
}

LinesMeasurements TextLayoutManager::measureLines(
      const AttributedStringBox& attributedStringBox,
      const ParagraphAttributes& paragraphAttributes,
      const Size& size) const {
  return m_textLayoutManagerDelegate->measureLines(
      attributedStringBox, paragraphAttributes, size);
};

Float TextLayoutManager::baseline(
      const AttributedStringBox& attributedStringBox,
      const ParagraphAttributes& paragraphAttributes,
      const Size& size) const {
  auto lines =
      this->measureLines(attributedStringBox, paragraphAttributes, size);

  if (!lines.empty()) {
    return lines[0].ascender;
  } else {
    return 0;
  }
};

} // namespace react
} // namespace facebook

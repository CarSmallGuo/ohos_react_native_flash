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
    const LayoutConstraints& layoutConstraints,
    std::shared_ptr<void> hostTextStorage) const {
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
      layoutConstraints,
      hostTextStorage);
  m_measureCache.set(key, measurement);
  return measurement;
}

LinesMeasurements TextLayoutManager::measureLines(
    const AttributedString& attributedString,
    const ParagraphAttributes& paragraphAttributes,
    const Size& size) const {
  return m_textLayoutManagerDelegate->measureLines(
      attributedString, paragraphAttributes, size);
};

std::shared_ptr<void> TextLayoutManager::getHostTextStorage(
    const AttributedString& attributedString,
    const ParagraphAttributes& paragraphAttributes,
    const LayoutConstraints& layoutConstraints) const {
  return m_textLayoutManagerDelegate->getHostTextStorage(
      attributedString, paragraphAttributes, layoutConstraints);
}

} // namespace react
} // namespace facebook

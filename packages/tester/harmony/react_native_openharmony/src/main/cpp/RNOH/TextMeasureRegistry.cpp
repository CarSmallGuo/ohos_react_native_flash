/**
 * Copyright (c) 2024 Huawei Technologies Co., Ltd.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE-MIT file in the root directory of this source tree.
 */

#include "TextMeasureRegistry.h"

TextMeasureRegistry& TextMeasureRegistry::getInstance() {
  static TextMeasureRegistry TextMeasureRegistry;
  return TextMeasureRegistry;
}

rnoh::TextMeasurer::TextStorage::Shared TextMeasureRegistry::getTextStorage(
    const std::string& key) {
  std::lock_guard<std::mutex> lock(m_mutex);
  auto it = m_textStorageCache.find(key);
  if (it != m_textStorageCache.end()) {
    return it->second;
  }
  return nullptr;
}

void TextMeasureRegistry::eraseTextStorage(const CacheKey& cacheKey) {
  std::lock_guard<std::mutex> lock(m_mutex);
  auto it = m_textStorageCache.find(cacheKey);
  if (it != m_textStorageCache.end()) {
    m_textStorageCache.erase(it);
  }
}

TextMeasureRegistry::CacheKey TextMeasureRegistry::createCacheKey(
    int rnInstanceId,
    facebook::react::AttributedString const& attributedString) const {
  if (attributedString.getFragments().empty()) {
    LOG(ERROR) << "TextMeasurer::createCacheKey param error.";
    return "";
  }
  const auto& fragment = attributedString.getFragments()[0];
  return std::to_string(rnInstanceId) + "_" +
      std::to_string(fragment.parentShadowView.tag);
}

void TextMeasureRegistry::cacheTextStorage(
    const CacheKey& cacheKey,
    const rnoh::TextMeasurer::TextStorage::Shared& textStorage) {
  if (cacheKey.empty()) {
    return;
  }

  std::lock_guard<std::mutex> lock(m_mutex);
  m_textStorageCache.emplace(cacheKey, textStorage);
}
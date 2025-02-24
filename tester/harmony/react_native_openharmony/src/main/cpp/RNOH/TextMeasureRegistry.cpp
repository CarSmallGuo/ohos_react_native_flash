/**
 * Copyright (c) 2024 Huawei Technologies Co., Ltd.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE-MIT file in the root directory of this source tree.
 */

//
// Created on 2024/5/9.
//
// Node APIs are not fully supported. To solve the compilation error of the interface cannot be found,
// please include "napi/native_api.h".

#include "TextMeasureRegistry.h"
#include "TextMeasureCache.h"

namespace rnoh {

TextMeasureRegistry& TextMeasureRegistry::getTextMeasureRegistry() {
  static TextMeasureRegistry TextMeasureRegistry;
  return TextMeasureRegistry;
}

std::string TextMeasureRegistry::toKey(int m_rnInstanceId, facebook::react::SurfaceId surfaceId, facebook::react::Tag tag)
{
    return std::to_string(m_rnInstanceId) + "_" + std::to_string(tag) + "_" + std::to_string(surfaceId);
}

void TextMeasureRegistry::setTextMeasureInfo(const std::string& key, std::shared_ptr<TextMeasureInfo> measureInfo, facebook::react::TextMeasureCacheKey& cacheKey) {
  std::lock_guard<std::mutex> lock(m_mutex);
  m_textMeasureInfoCache.set(cacheKey, measureInfo);
  m_keyToMeasureInfo.erase(key);
  m_keyToMeasureInfo.emplace(key, measureInfo);
}

std::optional<std::shared_ptr<TextMeasureInfo>> TextMeasureRegistry::getTextMeasureInfo(
    const facebook::react::TextMeasureCacheKey& cacheKey)
{
  std::lock_guard<std::mutex> lock(m_mutex);
    auto iterator = m_textMeasureInfoCache.find(cacheKey);
    if (iterator == m_textMeasureInfoCache.end()) {
      return {};
    }

    return iterator->second;
}

std::optional<std::shared_ptr<TextMeasureInfo>> TextMeasureRegistry::getTextMeasureInfoByKey(const std::string& key) {
  std::lock_guard<std::mutex> lock(m_mutex);
  auto itor = m_keyToMeasureInfo.find(key);
  if (itor != m_keyToMeasureInfo.end()) {
    return itor->second;
  }
  return {};
}

void TextMeasureRegistry::eraseTextMeasureInfo(const std::string& key) {
  std::lock_guard<std::mutex> lock(m_mutex);
  if (m_keyToMeasureInfo.find(key) != m_keyToMeasureInfo.end()) {
    m_keyToMeasureInfo.erase(key);
  }
}

void TextMeasureRegistry::clearCache()
{
  std::lock_guard<std::mutex> lock(m_mutex);
    m_textMeasureInfoCache.clear();
}

} // namespace std
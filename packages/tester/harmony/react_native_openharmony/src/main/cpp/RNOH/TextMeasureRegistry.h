/**
 * Copyright (c) 2024 Huawei Technologies Co., Ltd.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE-MIT file in the root directory of this source tree.
 */

#ifndef HARMONY_TEXTMEASUREREGISTRY_H
#define HARMONY_TEXTMEASUREREGISTRY_H

#include <map>
#include <mutex>
#include "RNOH/ArkUITypography.h"
#include "RNOH/TextMeasurer.h"

class TextMeasureRegistry {
 public:
  using CacheKey = std::string;

  static TextMeasureRegistry& getInstance();

  /**
   * @brief Retrieves a shared pointer to a TextStorage for a given cache key.
   * @threadSafe
   * @param cacheKey The key used to retrieve the cached text storage.
   * @return A shared pointer to the TextStorage.
   */
  rnoh::TextMeasurer::TextStorage::Shared getTextStorage(
      const CacheKey& cacheKey);

  /**
   * @brief Removes a TextStorage from the cache based on the given cache key.
   * @threadSafe
   * @param cacheKey The key identifying the TextStorage to remove.
   */
  void eraseTextStorage(const CacheKey& cacheKey);

  /**
   * @brief Creates a cache key based on the RN instance ID and attributed
   * string.
   * @threadSafe
   * @param rnInstanceId The React Native instance ID.
   * @param attributedString The attributed string to generate the cache key.
   * @return A string representing the cache key.
   */
  CacheKey createCacheKey(
      int rnInstanceId,
      const facebook::react::AttributedString& attributedString) const;

  /**
   * @brief Caches a TextStorage for a given cache key.
   * @threadSafe
   * @param key The key used to store the TextStorage.
   * @param textStorage The TextStorage shared pointer to cache.
   */
  void cacheTextStorage(
      const CacheKey& cacheKey,
      const rnoh::TextMeasurer::TextStorage::Shared& textStorage);

 private:
  std::unordered_map<CacheKey, rnoh::TextMeasurer::TextStorage::Shared>
      m_textStorageCache;
  std::mutex m_mutex;
};

#endif // HARMONY_TEXTMEASUREREGISTRY_H
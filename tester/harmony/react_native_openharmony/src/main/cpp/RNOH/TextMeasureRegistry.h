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

#ifndef HARMONY_TEXTMEASUREREGISTRY_H
#define HARMONY_TEXTMEASUREREGISTRY_H

#include "RNOH/ArkUITypography.h"
#include <react/renderer/textlayoutmanager/TextMeasureCache.h>
#include <mutex>

namespace rnoh {

struct TextMeasureInfo {
  TextMeasureInfo();
  TextMeasureInfo(rnoh::ArkUITypographyBuilder builder,
    rnoh::ArkUITypography tmpTypography) : 
    builder(std::move(builder)),
    typography(std::move(tmpTypography)) {}
  rnoh::ArkUITypographyBuilder builder;
  rnoh::ArkUITypography typography;
};

class TextMeasureRegistry {
public:
  static TextMeasureRegistry& getTextMeasureRegistry();
  static std::string toKey(int m_rnInstanceId, facebook::react::SurfaceId surfaceId, facebook::react::Tag tag);
  void setTextMeasureInfo(const std::string& key, std::shared_ptr<TextMeasureInfo> textMeasureInfo, facebook::react::TextMeasureCacheKey& cacheKey);
  std::optional<std::shared_ptr<TextMeasureInfo>> getTextMeasureInfoByKey(const std::string& key);
  void eraseTextMeasureInfo(const std::string& key);
  std::optional<std::shared_ptr<TextMeasureInfo>> getTextMeasureInfo(
    const facebook::react::TextMeasureCacheKey& cacheKey);
    void clearCache();

 private:

    // saved which measureInfo using by key
    std::unordered_map<std::string, std::shared_ptr<TextMeasureInfo>> m_keyToMeasureInfo;

    // cached all measure result
    folly::EvictingCacheMap<facebook::react::TextMeasureCacheKey, std::shared_ptr<TextMeasureInfo>>
        m_textMeasureInfoCache{facebook::react::kSimpleThreadSafeCacheSizeCap};
  std::mutex m_mutex;
};

} // namespace rnoh

#endif //HARMONY_TEXTMEASUREREGISTRY_H
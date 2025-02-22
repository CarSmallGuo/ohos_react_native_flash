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

class TextMeasureCacheKey final {
 public:
        facebook::react::AttributedString attributedString{};
        facebook::react::ParagraphAttributes paragraphAttributes{};
        facebook::react::LayoutConstraints layoutConstraints{};
        float scale;
};

inline bool operator==(
    TextMeasureCacheKey const &lhs,
    TextMeasureCacheKey const &rhs) {
  return areAttributedStringsEquivalentLayoutWise(
             lhs.attributedString, rhs.attributedString) &&
      lhs.paragraphAttributes == rhs.paragraphAttributes &&
      lhs.layoutConstraints == rhs.layoutConstraints &&
      lhs.scale == rhs.scale;
}

inline bool operator!=(
    TextMeasureCacheKey const &lhs,
    TextMeasureCacheKey const &rhs) {
  return !(lhs == rhs);
}

} // namespace rnoh

namespace std {

template <>
struct hash<rnoh::TextMeasureCacheKey> {
  size_t operator()(rnoh::TextMeasureCacheKey const &key) const {
    return folly::hash::hash_combine(
        0,
        textAttributedStringHashLayoutWise(key.attributedString),
        key.paragraphAttributes,
        key.layoutConstraints,
        key.scale);
  }
};

} // namespace std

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
    const facebook::react::TextMeasureCacheKey& cacheKey, float scale);

 private:

  std::unordered_map<std::string, std::shared_ptr<TextMeasureInfo>> m_keyToMeasureInfo; // saved which measureInfo using by key

  facebook::react::SimpleThreadSafeCache<
    rnoh::TextMeasureCacheKey,
    std::shared_ptr<TextMeasureInfo>,
    facebook::react::kSimpleThreadSafeCacheSizeCap> m_textMeasureInfoCache; // cached all measure result
  std::mutex m_mutex;
};

} // namespace std




#endif //HARMONY_TEXTMEASUREREGISTRY_H
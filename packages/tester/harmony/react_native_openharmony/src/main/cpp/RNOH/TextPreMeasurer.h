/**
 * Copyright (c) 2025 Huawei Technologies Co., Ltd.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#pragma once

#include <yoga/YGEnums.h>
#include "TextConversions.h"
#include "TextStorageBuilder.h"

namespace rnoh {

class TextPreMeasurer {
 public:
  using Weak = std::weak_ptr<TextPreMeasurer>;
  using Shared = std::shared_ptr<TextPreMeasurer>;
  TextPreMeasurer(FontRegistry::Shared fontRegistry)
      : m_fontRegistry(std::move(fontRegistry)) {}

  ~TextPreMeasurer() {
    DLOG(INFO) << "~TextPreMeasurer";
  };

  TextStorage::Shared extractTextStorage(
      facebook::react::Tag firstFragmentParentTag,
      const facebook::react::LayoutConstraints& layoutConstraints);

  /**
   * @threadSafe
   */
  void emplaceBuilder(
      facebook::react::Tag tag,
      const facebook::react::TextAttributes& textAttributes,
      YGDirection direction,
      const facebook::react::ParagraphAttributes& paragraphAttributes);

  /**
   * @threadSafe
   */
  void updateBuilder(facebook::react::Tag tag, const Fragments& rawFragments);

  /**
   * @threadSafe
   */
  void completeBuilder(facebook::react::Tag tag);

  /**
   * @threadSafe
   */
  void clear();

  void setParams(float fontScale, float scale);

 private:
  std::unordered_map<facebook::react::Tag, TextStorageBuilder>
      m_builderByParagraphTag;
  std::mutex m_builderByParagraphTagMutex;

  // for short text
  std::unordered_map<facebook::react::Tag, TextStorage::Shared>
      m_textStorageByFirstFragmentParentTag;
  std::mutex m_textStorageMutex;

  // for long text
  std::unordered_map<facebook::react::Tag, StyledStringWrapper>
      m_styledStringByFirstFragmentParentTag;
  std::mutex m_styledStringByFirstFragmentParentTagMutex;

  FontRegistry::Shared m_fontRegistry;
  float m_fontScale{1.0f};
  float m_scale{1.0f};
};

} // namespace rnoh

/**
 * Copyright (c) 2025 Huawei Technologies Co., Ltd.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#pragma once

#include <yoga/YGEnums.h>
#include "RNOH/TaskExecutor/TaskExecutor.h"
#include "TaskExecutor/ThreadTaskRunner.h"
#include "TextConversions.h"
#include "TextStorageBuilder.h"
#include "react/renderer/uimanager/UIManagerNodeOperationHook.h"

namespace rnoh {

class TextStorageProvider
    : public facebook::react::UIManagerNodeOperationHook,
      public std::enable_shared_from_this<TextStorageProvider> {
  using ShadowNode = facebook::react::ShadowNode;

 public:
  using Weak = std::weak_ptr<TextStorageProvider>;
  using Shared = std::shared_ptr<TextStorageProvider>;
  explicit TextStorageProvider(FontRegistry::Shared fontRegistry)
      : m_fontRegistry(std::move(fontRegistry)) {}

  ~TextStorageProvider() {
    DLOG(INFO) << "~TextStorageProvider";
  };

  void uiManagerDidCreateShadowNode(
      const ShadowNode& shadowNode) noexcept override;

  void uiManagerDidCloneShadowNode(
      const ShadowNode& shadowNode,
      const ShadowNode& clonedShadowNode) noexcept override {}

  void uiManagerDidAppendChildNode(
      const ShadowNode& parentShadowNode,
      const ShadowNode& childShadowNode) noexcept override;

  /**
   * @threadSafe
   */
  void clear();

  void setParams(float scale, float fontScale);

 protected:
  /**
   * @threadSafe
   */
  TextStorage::Shared get(
      const facebook::react::AttributedString& attributedString,
      const facebook::react::ParagraphAttributes& paragraphAttributes,
      const facebook::react::TextLayoutContext& layoutContext,
      const facebook::react::LayoutConstraints& layoutConstraints,
      std::function<bool(TextStorage::Shared)> validator) const;

 private:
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
  void updateBuilder(
      facebook::react::Tag tag,
      const facebook::react::AttributedString::Fragments& rawFragments);

  /**
   * @threadSafe
   */
  void completeBuilder(facebook::react::Tag tag);

  /**
   * @threadSafe
   */
  void eraseBuilder(facebook::react::Tag tag);

  class UnwrappedCacheKey final {
   public:
    const facebook::react::AttributedString attributedString;
    const facebook::react::ParagraphAttributes paragraphAttributes;
    const facebook::react::TextLayoutContext layoutContext;

    bool operator==(const UnwrappedCacheKey& other) const {
      return areAttributedStringEquivalentDisplayWise(
                 attributedString, other.attributedString) &&
          paragraphAttributes == other.paragraphAttributes &&
          layoutContext == other.layoutContext;
    }
    struct Hasher {
      size_t operator()(const UnwrappedCacheKey& key) const {
        return folly::hash::hash_combine(
            0,
            attributedStringHashDisplayWise(key.attributedString),
            key.paragraphAttributes,
            key.layoutContext.pointScaleFactor);
      }
    };
  };

  std::unordered_map<facebook::react::Tag, TextStorageBuilder>
      m_builderByParagraphTag;
  std::mutex m_builderMutex;

  mutable folly::EvictingCacheMap<
      UnwrappedCacheKey,
      TextStorage::Shared,
      UnwrappedCacheKey::Hasher>
      m_unwrappedCache{rnoh::textStorageThreadSafeCacheSizeCap};
  mutable std::mutex m_unwrappedMutex;

 protected:
  FontRegistry::Shared m_fontRegistry;
  float m_fontScale{1.0f};
  float m_scale{1.0f};
};

} // namespace rnoh

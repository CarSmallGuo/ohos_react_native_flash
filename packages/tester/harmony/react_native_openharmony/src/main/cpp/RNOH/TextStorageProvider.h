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
  static constexpr auto MAX_TASK_RUNNERS_COUNT = 4;
  using Weak = std::weak_ptr<TextStorageProvider>;
  using Shared = std::shared_ptr<TextStorageProvider>;
  TextStorageProvider(FontRegistry::Shared fontRegistry)
      : m_fontRegistry(std::move(fontRegistry)) {
    m_taskRunners.reserve(MAX_TASK_RUNNERS_COUNT);
    for (int i = 0; i < MAX_TASK_RUNNERS_COUNT; i++) {
      m_taskRunners.emplace_back(
          std::make_shared<ThreadTaskRunner>("RNOH_TEXT_" + std::to_string(i)));
    }
  }

  ~TextStorageProvider() {
    DLOG(INFO) << "~TextStorageProvider";
  };

  TextStorage::Shared extractTextStorage(
      facebook::react::Tag firstFragmentParentTag,
      facebook::react::Float maxWidth);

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
  void updateBuilder(facebook::react::Tag tag, const Fragments& rawFragments);

  /**
   * @threadSafe
   */
  void completeBuilder(facebook::react::Tag tag);

  /**
   * @threadSafe
   */
  void eraseBuilder(facebook::react::Tag tag);

  std::unordered_map<facebook::react::Tag, TextStorageBuilder>
      m_builderByParagraphTag;
  std::mutex m_builderMutex;

  std::unordered_map<facebook::react::Tag, TextStorage::Shared>
      m_textStorageByFirstFragmentParentTag;
  std::mutex m_textStorageMutex;

  std::unordered_map<facebook::react::Tag, std::mutex&>
      m_mutexByFirstFragmentParentTags;
  std::mutex m_mutexMutex;

  std::unordered_set<facebook::react::Tag> m_visitedFirstFragmentParentTags;
  std::mutex m_visitedTagsMutex;

  FontRegistry::Shared m_fontRegistry;
  std::vector<ThreadTaskRunner::Shared> m_taskRunners;
  float m_fontScale{1.0f};
  float m_scale{1.0f};
};

} // namespace rnoh

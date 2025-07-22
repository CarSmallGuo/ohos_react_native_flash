/**
 * Copyright (c) 2024 Huawei Technologies Co., Ltd.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include "TextStorageProvider.h"
#include "react/renderer/components/text/ParagraphShadowNode.h"

namespace rnoh {

using TextMeasurement = facebook::react::TextMeasurement;
using AttributedString = facebook::react::AttributedString;
using ParagraphAttributes = facebook::react::ParagraphAttributes;
using LayoutConstraints = facebook::react::LayoutConstraints;
using ParagraphShadowNode = facebook::react::ParagraphShadowNode;

TextStorage::Shared TextStorageProvider::extractTextStorage(
    facebook::react::Tag firstFragmentParentTag,
    facebook::react::Float maxWidth) {
  {
    // wait if builder is completing
    std::unique_lock<std::mutex> lock(m_mutexMutex);
    auto it = m_mutexByFirstFragmentParentTags.find(firstFragmentParentTag);
    if (it != m_mutexByFirstFragmentParentTags.end()) {
      auto& mutex = it->second;
      lock.unlock();
      std::lock_guard<std::mutex> lock(mutex);
    }
  }
  decltype(m_textStorageByFirstFragmentParentTag)::node_type node;
  {
    std::lock_guard<std::mutex> lock(m_textStorageMutex);
    node =
        m_textStorageByFirstFragmentParentTag.extract(firstFragmentParentTag);
  }
  {
    std::lock_guard<std::mutex> lock(m_visitedTagsMutex);
    m_visitedFirstFragmentParentTags.emplace(firstFragmentParentTag);
  }
  if (!node.empty() && node.mapped()->measurement.size.width < maxWidth) {
    return node.mapped();
  }
  return nullptr;
}

void TextStorageProvider::uiManagerDidCreateShadowNode(
    const ShadowNode& shadowNode) noexcept {
  if (shadowNode.getComponentHandle() == ParagraphShadowNode::Handle()) {
    const auto& paragraphShadowNode =
        static_cast<const ParagraphShadowNode&>(shadowNode);
    const auto& concreteProps = paragraphShadowNode.getConcreteProps();
    if (!concreteProps.paragraphAttributes.adjustsFontSizeToFit) {
      m_taskRunners[shadowNode.getTag() % MAX_TASK_RUNNERS_COUNT]->runAsyncTask(
          [tag = shadowNode.getTag(),
           paragraphAttributes = concreteProps.paragraphAttributes,
           textAttributes = concreteProps.textAttributes,
           direction = paragraphShadowNode.getYGDirection(),
           weakStorageProvider = weak_from_this()]() {
            if (auto storageProvider = weakStorageProvider.lock()) {
              storageProvider->emplaceBuilder(
                  tag, textAttributes, direction, paragraphAttributes);
            }
          });
    }
  }
}

void TextStorageProvider::uiManagerDidAppendChildNode(
    const ShadowNode& parentShadowNode,
    const ShadowNode& childShadowNode) noexcept {
  if (parentShadowNode.getComponentHandle() == ParagraphShadowNode::Handle()) {
    try {
      Fragments rawFragments;
      TextConversions::getAttributedStringFragments(
          childShadowNode, {}, parentShadowNode, rawFragments);
      m_taskRunners[parentShadowNode.getTag() % MAX_TASK_RUNNERS_COUNT]
          ->runAsyncTask([tag = parentShadowNode.getTag(),
                          rawFragments = std::move(rawFragments),
                          weakStorageProvider = weak_from_this()]() {
            if (auto storageProvider = weakStorageProvider.lock()) {
              storageProvider->updateBuilder(tag, rawFragments);
            }
          });
      return;
    } catch (PreMeasureTerminated e) {
      m_taskRunners[parentShadowNode.getTag() % MAX_TASK_RUNNERS_COUNT]
          ->runAsyncTask([tag = parentShadowNode.getTag(),
                          weakStorageProvider = weak_from_this()]() {
            if (auto storageProvider = weakStorageProvider.lock()) {
              storageProvider->eraseBuilder(tag);
            }
          });
      return;
    }
  }
  if (childShadowNode.getComponentHandle() == ParagraphShadowNode::Handle()) {
    m_taskRunners[childShadowNode.getTag() % MAX_TASK_RUNNERS_COUNT]
        ->runAsyncTask([tag = childShadowNode.getTag(),
                        weakStorageProvider = weak_from_this()]() {
          if (auto storageProvider = weakStorageProvider.lock()) {
            storageProvider->completeBuilder(tag);
          }
        });
  }
}

void TextStorageProvider::emplaceBuilder(
    facebook::react::Tag tag,
    const facebook::react::TextAttributes& textAttributes,
    YGDirection direction,
    const facebook::react::ParagraphAttributes& paragraphAttributes) {
  auto baseTextAttributes =
      facebook::react::TextAttributes::defaultTextAttributes();
  baseTextAttributes.fontSizeMultiplier = m_fontScale;
  baseTextAttributes.apply(textAttributes);
  baseTextAttributes.layoutDirection = direction == YGDirectionRTL
      ? facebook::react::LayoutDirection::RightToLeft
      : facebook::react::LayoutDirection::LeftToRight;
  std::lock_guard<std::mutex> lock(m_builderMutex);
  RNOH_ASSERT(!m_builderByParagraphTag.contains(tag));
  m_builderByParagraphTag.emplace(
      std::piecewise_construct,
      std::forward_as_tuple(tag),
      std::forward_as_tuple(
          paragraphAttributes,
          std::move(baseTextAttributes),
          facebook::react::TextLayoutContext{m_scale},
          m_fontRegistry));
}

void TextStorageProvider::updateBuilder(
    facebook::react::Tag tag,
    const Fragments& rawFragments) {
  decltype(m_builderByParagraphTag)::node_type node;
  {
    std::lock_guard<std::mutex> lock(m_builderMutex);
    node = m_builderByParagraphTag.extract(tag);
  }
  if (node.empty()) {
    return;
  }

  const auto& firstFragmentParentTag =
      node.mapped().getFirstFragmentParentTag();
  if (firstFragmentParentTag != 0 &&
      m_visitedFirstFragmentParentTags.contains(firstFragmentParentTag)) {
    return;
  }

  //  The lock is released while editing.
  //  Thread safety is guaranteed by value's threadGuard
  for (const auto& rawFragment : rawFragments) {
    node.mapped().appendRawFragment(rawFragment);
  }

  {
    std::lock_guard<std::mutex> lock(m_builderMutex);
    m_builderByParagraphTag.insert(std::move(node));
  }
}

void TextStorageProvider::completeBuilder(facebook::react::Tag tag) {
  decltype(m_builderByParagraphTag)::node_type node;
  {
    std::lock_guard<std::mutex> lock(m_builderMutex);
    node = m_builderByParagraphTag.extract(tag);
  }
  if (node.empty()) {
    return;
  }

  const auto& firstFragmentParentTag =
      node.mapped().getFirstFragmentParentTag();
  if (firstFragmentParentTag == 0 ||
      m_visitedFirstFragmentParentTags.contains(firstFragmentParentTag)) {
    return;
  }

  auto& mutex = node.mapped().getMutex();
  {
    std::lock_guard<std::mutex> lock(m_mutexMutex);
    m_mutexByFirstFragmentParentTags.emplace(firstFragmentParentTag, mutex);
  }
  {
    std::lock_guard<std::mutex> lock(mutex);
    // Layout metrics are not ready yet
    // layout into a line
    node.mapped().layoutTypography(
        std::numeric_limits<facebook::react::Float>::max());

    if (!node.mapped().empty()) {
      std::lock_guard<std::mutex> lock(m_textStorageMutex);
      m_textStorageByFirstFragmentParentTag.emplace(
          firstFragmentParentTag, node.mapped().build());
    }
  }
  {
    std::lock_guard<std::mutex> lock(m_mutexMutex);
    m_mutexByFirstFragmentParentTags.erase(firstFragmentParentTag);
  }
}

void TextStorageProvider::eraseBuilder(facebook::react::Tag tag) {
  {
    std::lock_guard<std::mutex> lock(m_builderMutex);
    m_builderByParagraphTag.erase(tag);
  }
}

void TextStorageProvider::clear() {
  {
    std::lock_guard<std::mutex> lock(m_builderMutex);
    m_builderByParagraphTag.clear();
  }
  {
    std::lock_guard<std::mutex> lock(m_textStorageMutex);
    m_textStorageByFirstFragmentParentTag.clear();
  }
  {
    std::lock_guard<std::mutex> lock(m_mutexMutex);
    m_mutexByFirstFragmentParentTags.clear();
  }
  {
    std::lock_guard<std::mutex> lock(m_visitedTagsMutex);
    m_visitedFirstFragmentParentTags.clear();
  }
}

void TextStorageProvider::setParams(float scale, float fontScale) {
  m_scale = scale;
  m_fontScale = fontScale;
}

} // namespace rnoh

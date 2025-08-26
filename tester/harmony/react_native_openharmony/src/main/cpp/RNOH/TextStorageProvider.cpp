/**
 * Copyright (c) 2024 Huawei Technologies Co., Ltd.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include "TextStorageProvider.h"
#include "react/renderer/components/text/ParagraphShadowNode.h"
#include "ffrt/cpp/pattern/job_partner.h"
#include "ffrt/cpp/pattern/job_ring.h"

namespace rnoh {

static auto job_ring0  = ffrt::job_ring<true>::make(ffrt::job_ring_attr().qos(5));
static auto job_ring1  = ffrt::job_ring<true>::make(ffrt::job_ring_attr().qos(5));

inline decltype(job_ring0)& getJobRing(facebook::react::Tag tag) {
    switch (tag % 4) {
    case 0:
    case 1:
        return job_ring0;
    case 2:
    case 3:
        return job_ring1;        
    }
}

using TextMeasurement = facebook::react::TextMeasurement;
using AttributedString = facebook::react::AttributedString;
using ParagraphAttributes = facebook::react::ParagraphAttributes;
using LayoutConstraints = facebook::react::LayoutConstraints;
using ParagraphShadowNode = facebook::react::ParagraphShadowNode;

TextStorage::Shared TextStorageProvider::extractTextStorage(
    facebook::react::Tag firstFragmentParentTag,
    vp maxWidth) {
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
      getJobRing(shadowNode.getTag())->submit(
          [tag = shadowNode.getTag(),
           paragraphAttributes = concreteProps.paragraphAttributes,
           textAttributes = concreteProps.textAttributes,
           direction = paragraphShadowNode.getYGDirection(),
           weakStorageProvider = weak_from_this()]() {
            if (auto textStorageProvider = weakStorageProvider.lock()) {
              textStorageProvider->emplaceBuilder(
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
      getJobRing(parentShadowNode.getTag())->submit(
          [tag = parentShadowNode.getTag(),
                          rawFragments = std::move(rawFragments),
                          weakStorageProvider = weak_from_this()]() {
            if (auto textStorageProvider = weakStorageProvider.lock()) {
              textStorageProvider->updateBuilder(tag, rawFragments);
            }
          }                                              
      );
      return;
    } catch (PreMeasureTerminated e) {
      getJobRing(parentShadowNode.getTag())->submit(
          [tag = parentShadowNode.getTag(),
                          weakStorageProvider = weak_from_this()]() {
            if (auto textStorageProvider = weakStorageProvider.lock()) {
              textStorageProvider->eraseBuilder(tag);
            }
          }
      );
      return;
    }
  }
  if (childShadowNode.getComponentHandle() == ParagraphShadowNode::Handle()) {
    getJobRing(childShadowNode.getTag())->submit(
        [tag = childShadowNode.getTag(),
                        weakStorageProvider = weak_from_this()]() {
          if (auto textStorageProvider = weakStorageProvider.lock()) {
            textStorageProvider->completeBuilder(tag);
          }
        }                                         
    );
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
  RNOH_ASSERT(!m_builderByParagraphTag.count(tag));
  m_builderByParagraphTag.emplace(
      std::piecewise_construct,
      std::forward_as_tuple(tag),
      std::forward_as_tuple(
          paragraphAttributes,
          std::move(baseTextAttributes),
          m_scale,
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
      m_visitedFirstFragmentParentTags.count(firstFragmentParentTag)) {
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
      m_visitedFirstFragmentParentTags.count(firstFragmentParentTag)) {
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
    node.mapped().layoutTypography(std::numeric_limits<vp>::max());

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

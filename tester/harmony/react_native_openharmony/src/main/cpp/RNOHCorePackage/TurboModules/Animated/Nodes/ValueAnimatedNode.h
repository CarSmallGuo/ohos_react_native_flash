/**
 * Copyright (c) 2024 Huawei Technologies Co., Ltd.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE-MIT file in the root directory of this source tree.
 */

#pragma once

#include "AnimatedNode.h"

#include <folly/dynamic.h>
#include "RNOH/Assert.h"

namespace rnoh {

const float LOW_SPEED_THRESHOLD = 10.0;
const float MEDIUM_SPEED_THRESHOLD = 40.0;
const float HIGH_SPEED_THRESHOLD = 100.0;

class ValueAnimatedNode : public AnimatedNode {
 public:
  using AnimatedNodeValueListener = std::function<void(double)>;

  ValueAnimatedNode() {}

  ValueAnimatedNode(folly::dynamic const& config) {
    RNOH_ASSERT(config.count("value") > 0);
    m_value = config["value"];
    RNOH_ASSERT(config["offset"].isDouble());
    m_offset = config["offset"].getDouble();
  }

  folly::dynamic getOutput() override {
    if (m_value.isDouble()) {
      folly::dynamic result = this->getOutputAsDouble();
      return result;
    }
    return m_value;
  }

  double getOutputAsDouble() {
    return this->getValueAsDouble() + m_offset;
  }

  void setValue(folly::dynamic value) {
    m_value = value;
  }

  void setValue(double value) {
    m_value = value;
  }

  void setOffset(double offset) {
    m_offset = offset;
  }

  void setFrameSpeed(double frameSpeed) {
    m_frameSpeed = frameSpeed;
  }

  double getFrameSpeed() const {
    return m_frameSpeed;
  }

  uint32_t getFrameRate() const {
    return m_frameRate;
  }

  void setFrameRate(float scaleRatioDPI) {
    // NOTE: The formula for converting vp to mm and xp to mm is `1px =(25.4 /
    // DPI) mm` , while `1vp = (densityDPI / 160) px`. So here `scaleRatioDPI`
    // refers to `densityDPI / (160 * DPI)`
    double currentSpeed = m_frameSpeed * 25.4 * scaleRatioDPI;

    if (currentSpeed <= LOW_SPEED_THRESHOLD) {
      m_frameRate = 30;
    } else if (currentSpeed <= MEDIUM_SPEED_THRESHOLD) {
      m_frameRate = 60;
    } else if (currentSpeed <= HIGH_SPEED_THRESHOLD) {
      m_frameRate = 90;
    } else {
      m_frameRate = 120;
    }
  }

  void flattenOffset() {
    m_value = this->getOutputAsDouble();
    m_offset = 0;
  }

  void extractOffset() {
    m_offset += this->getValueAsDouble();
    m_value = 0;
  }

  void onValueUpdate() {
    if (m_valueListener.has_value()) {
      /**
       * NOTE: ValueListenerCallback on JS side expects only numbers.
       */
      m_valueListener.value()(getOutputAsDouble());
    }
  }

  void setValueListener(AnimatedNodeValueListener&& listener) {
    if (m_valueListener.has_value()) {
      throw std::runtime_error("AnimatedNode already has a value listener");
    }
    m_valueListener = std::move(listener);
  }

  void removeValueListener() {
    m_valueListener = std::nullopt;
  }

  double getValueAsDouble() {
    if (m_value.isNull()) {
      // Special case for diffClamp
      return 0;
    }
    if (!m_value.isDouble()) {
      LOG(ERROR) << "Unexpected value type: " << m_value.typeName();
      RNOH_ASSERT(false);
      return 0;
    }
    return m_value.getDouble();
  }

 protected:
  folly::dynamic m_value;
  double m_frameSpeed = 0.0;
  uint32_t m_frameRate = 0;
  double m_offset = 0.0;
  std::optional<AnimatedNodeValueListener> m_valueListener;
};

} // namespace rnoh
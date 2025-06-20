/**
 * Copyright (c) 2024 Huawei Technologies Co., Ltd.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#pragma once
#include <memory>

namespace rnoh {

struct PixelDensityInfo {
  float xDpi;
  float yDpi;
  float densityDpi;
};

struct PhysicalPixels {
  float width;
  float height;
  float scale;
  float fontScale;
  PixelDensityInfo pixelDensityInfo;
};

struct DisplayMetrics {
  PhysicalPixels windowPhysicalPixels;
  PhysicalPixels screenPhysicalPixels;
};

class DisplayMetricsManager {
 public:
  using Shared = std::shared_ptr<DisplayMetricsManager>;

  virtual DisplayMetrics getDisplayMetrics() = 0;

  virtual const DisplayMetrics& getCachedDisplayMetrics() const = 0;

 protected:
  DisplayMetrics m_displayMetrics;
};
} // namespace rnoh
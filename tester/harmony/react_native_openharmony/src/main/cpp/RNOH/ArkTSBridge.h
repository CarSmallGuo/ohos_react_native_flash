/**
 * Copyright (c) 2024 Huawei Technologies Co., Ltd.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE-MIT file in the root directory of this source tree.
 */

#pragma once

#include "ArkJS.h"

namespace rnoh {

struct PhysicalPixels {
  double top;
  double left;
  double width;
  double height;
  double decorHeight;
  double scale;
  double fontScale;
  double densityDpi;
  double xDpi;
  double yDpi;

  static PhysicalPixels fromNapiValue(napi_env env, napi_value value);
  static PhysicalPixels fromDynamic(const folly::dynamic& payload) {
    return {
        .top =
            payload.count("top") && payload["top"].isDouble()
              ? payload["top"].asDouble() : 0.0f,
        .left =
            payload.count("left") && payload["left"].isDouble()
              ? payload["left"].asDouble() : 0.0f,
        .width =
            payload["width"].isDouble() ? payload["width"].asDouble() : 0.0f,
        .height =
            payload["height"].isDouble() ? payload["height"].asDouble() : 0.0f,
        .scale =
            payload["scale"].isDouble() ? payload["scale"].asDouble() : 1.0f,
        .fontScale = payload["fontScale"].isDouble()
            ? payload["fontScale"].asDouble()
            : 1.0f,
        .densityDpi = payload["densityDpi"].isDouble()
            ? payload["densityDpi"].asDouble()
            : 480.0f,
        .xDpi =
            payload["xDpi"].isDouble() ? payload["xDpi"].asDouble() : 440.0f,
        .yDpi =
            payload["yDpi"].isDouble() ? payload["yDpi"].asDouble() : 440.0f};
  }
};

struct DisplayMetrics {
  PhysicalPixels windowPhysicalPixels;
  PhysicalPixels screenPhysicalPixels;

  static DisplayMetrics fromNapiValue(napi_env env, napi_value value);
};

class ArkTSBridge final {
  static std::shared_ptr<ArkTSBridge> instance;
  static std::once_flag initFlag;

 public:
  using Shared = std::shared_ptr<ArkTSBridge>;

  static void initializeInstance(napi_env env, NapiRef napiBridgeRef);

  static ArkTSBridge::Shared getInstance();

  ArkTSBridge(napi_env env, NapiRef napiBridgeRef);
  ArkTSBridge(ArkTSBridge const&) = delete;
  ArkTSBridge& operator=(ArkTSBridge const&) = delete;

  ~ArkTSBridge();

  void handleError(std::exception_ptr ex);
  DisplayMetrics getDisplayMetrics();
  float getScaleRatioDpiX() const;
  float getScaleRatioDpiY() const;
  void setScaleRatioDpi(float scaleRatioDpiX, float scaleRatioDpiY);
  uint32_t getFoldStatus();
  bool getIsSplitScreenMode();
  float getFontSizeScale();
  std::string getMetadata(std::string const& name);
  float getSDKApiVersion();

 protected:
  ArkJS m_arkJs;
  NapiRef m_arkTSBridgeRef;

 private:
  mutable std::mutex m_mutex;
  float m_scaleRatioDpiX = 1.0f;
  float m_scaleRatioDpiY = 1.0f;
};
} // namespace rnoh
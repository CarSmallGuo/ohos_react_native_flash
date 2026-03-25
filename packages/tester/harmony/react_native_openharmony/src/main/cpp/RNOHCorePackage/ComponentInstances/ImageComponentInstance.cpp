/**
 * Copyright (c) 2024 Huawei Technologies Co., Ltd.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include "ImageComponentInstance.h"
#include <RNOH/RNInstanceInternal.h>
#include <react/renderer/components/image/ImageProps.h>
#include <react/renderer/components/image/ImageState.h>
#include <react/renderer/core/ConcreteState.h>
#include <yoga/style/Style.h>
#include <sstream>
#include <string_view>

namespace rnoh {

using namespace std::literals;
constexpr std::string_view ASSET_PREFIX = "asset://"sv;
constexpr std::string_view RAWFILE_PREFIX = "resource://RAWFILE/assets/";
constexpr std::string_view FILE_PREFIX = "file://";
const std::string BASE_64_PREFIX = "data:";
const std::string BASE_64_MARK = ";base64,";
const std::int32_t BASE_64_FORMAT_LENGTH = 8; // length of ";base64,"
const std::int32_t BASE_64_MIME_TYPE_LENGTH = 6; // length of "image/"
const std::string BASE_64_STANDARD_PREFIX = "data:image/png;base64,";
constexpr std::string_view RESFILE_PREFIX = "file:///data/storage/el1/bundle/";
constexpr std::string_view RESFILE_PATH = "/resources/resfile/assets/";
const std::unordered_set<std::string> validImageTypes = {
    "png",
    "jpeg",
    "jpg",
    "gif",
    "bmp",
    "webp",
};

ImageComponentInstance::ImageComponentInstance(Context context)
    : CppComponentInstance(std::move(context)),
      ImageSourceResolver::ImageSourceUpdateListener(
          m_deps->imageSourceResolver),
      m_imageNode(m_arkUINodeCtx) {
  this->getLocalRootArkUINode().setNodeDelegate(this);
  this->getLocalRootArkUINode().setInterpolation(
      ARKUI_IMAGE_INTERPOLATION_HIGH);
  this->getLocalRootArkUINode().setDraggable(false);
  this->getLocalRootArkUINode().setAccessibilityMode(
      facebook::react::ImportantForAccessibility::Auto);
  this->getLocalRootArkUINode().setResizeMode(
      facebook::react::ImageResizeMode::Stretch);
  this->getLocalRootArkUINode().setOrientationAuto();
}

bool isValidMimeType(const std::string& mimeType) {
  if (mimeType.empty()) {
    return false;
  }

  if (mimeType.substr(0, BASE_64_MIME_TYPE_LENGTH) != "image/") {
    return false;
  }
  std::string imageType = mimeType.substr(BASE_64_MIME_TYPE_LENGTH);

  return validImageTypes.find(imageType) != validImageTypes.end();
}

std::string processBase64Uri(const std::string& uri) {
  size_t base64Pos = uri.find(BASE_64_MARK);
  if (base64Pos == std::string::npos) {
    return uri;
  }
  size_t mimeStart = BASE_64_PREFIX.length();
  std::string mimeType = uri.substr(mimeStart, base64Pos - mimeStart);
  if (base64Pos <= mimeStart || !isValidMimeType(mimeType)) {
    // Only change to image/png when MIME type is illegal.
    return BASE_64_STANDARD_PREFIX +
        uri.substr(base64Pos + BASE_64_FORMAT_LENGTH);
  }

  return uri;
}

void ImageComponentInstance::setSources(
    facebook::react::ImageSources const& sources) {
  // Defined layoutMetrics are necessary for determining the best source
  // for current container dimensions
  if (m_layoutMetrics == facebook::react::EmptyLayoutMetrics) {
    return;
  }

  auto resolveResult = m_deps->imageSourceResolver->resolveImageSource(
      *this, m_layoutMetrics, sources);

  // The general image source info is kept by this object as a field.
  // The original, out-of-cache URI is used for event payloads.
  m_imageSource = std::move(resolveResult.bestResult);
  // If the resolver returned an in-cache URI as well, then it's
  // used in place of the original one to not repeat requests.
  // The ImageNode object only acts as an intermediary
  // between this object and the C-API node, and is thus
  // agnostic to whether the image is cached or not.
  auto imageLocator =
      std::move(resolveResult.bestResultUriInCache).value_or(m_imageSource.uri);
  if (auto source =
          m_deps->imageSourceResolver->getImageSourceByName(imageLocator)) {
    imageLocator = *source;
  } else if (imageLocator.starts_with(ASSET_PREFIX)) {
    std::string assetsPrefix = this->getAssetsPrefix();
    imageLocator = assetsPrefix + imageLocator.substr(ASSET_PREFIX.size());
  } else if (
      imageLocator.starts_with(BASE_64_PREFIX) &&
      imageLocator.find(BASE_64_MARK) != std::string::npos) {
    imageLocator = processBase64Uri(imageLocator);
  }

  this->getLocalRootArkUINode().setSource(imageLocator);
}

void ImageComponentInstance::onEventEmitterChanged(
    SharedConcreteEventEmitter const& eventEmitter) {
  if (m_eventEmitter == eventEmitter || eventEmitter == nullptr ||
      m_scheduledEvents.empty()) {
    return;
  }
  m_eventEmitter = eventEmitter;
  for (auto& event : m_scheduledEvents) {
    dispatchEvent(event.eventType, event.payloadFactory);
  }
  m_scheduledEvents.clear();
}

void ImageComponentInstance::dispatchOrScheduleEvent(
    EventType eventType,
    const ValueFactory& payloadFactory) {
  if (!m_eventEmitter) {
    m_scheduledEvents.push_back({eventType, payloadFactory});
    return;
  }
  dispatchEvent(eventType, payloadFactory);
}

void ImageComponentInstance::dispatchEvent(
    EventType eventType,
    const ValueFactory& payloadFactory) {
  std::string eventTypeString;
  switch (eventType) {
    case EventType::ON_LOAD_START:
      eventTypeString = "loadStart";
      break;
    case EventType::ON_LOAD:
      eventTypeString = "load";
      break;
    case EventType::ON_LOAD_END:
      eventTypeString = "loadEnd";
      break;
    case EventType::ON_PROGRESS:
      eventTypeString = "progress";
      break;
    case EventType::ON_ERROR:
      eventTypeString = "error";
      break;
    case EventType::ON_PARTIAL_LOAD:
      eventTypeString = "partialLoad";
      break;
  }
  m_eventEmitter->dispatchEvent(eventTypeString, payloadFactory);
}

void ImageComponentInstance::onLayoutChanged(
    facebook::react::LayoutMetrics const& layoutMetrics) {
  bool const frameIsZero = (layoutMetrics.frame.size.width == 0 &&
                             layoutMetrics.frame.size.height == 0);
  if (frameIsZero && layoutMetrics != facebook::react::EmptyLayoutMetrics) {
    m_layoutMetrics = layoutMetrics;
    markBoundingBoxAsDirty();
    return;
  }
  CppComponentInstance::onLayoutChanged(layoutMetrics);
}

void ImageComponentInstance::onPropsChanged(SharedConcreteProps const& props) {
  CppComponentInstance::onPropsChanged(props);

  auto rawProps = ImageRawProps::getFromDynamic(props->rawProps);

  if (m_props->sources != props->sources) {
    setSources(props->sources);
    dispatchOrScheduleEvent(EventType::ON_LOAD_START);
  }

  if (m_props->tintColor != props->tintColor) {
    this->getLocalRootArkUINode().setTintColor(props->tintColor);
  }

  if (m_props->blurRadius != props->blurRadius) {
    this->getLocalRootArkUINode().setBlur(props->blurRadius);
  }

  if (m_props->resizeMode != props->resizeMode) {
    this->getLocalRootArkUINode().setObjectRepeat(props->resizeMode);
    this->getLocalRootArkUINode().setResizeMode(props->resizeMode);
  }

  if (m_props->defaultSource != props->defaultSource) {
    this->getLocalRootArkUINode().setAlt(
        props->defaultSource.uri, this->getAssetsPrefix());
  }

  if (m_rawProps.loadingIndicatorSource != rawProps.loadingIndicatorSource) {
    m_rawProps.loadingIndicatorSource = rawProps.loadingIndicatorSource;
    if (m_rawProps.loadingIndicatorSource.has_value()) {
      this->getLocalRootArkUINode().setAlt(
          m_rawProps.loadingIndicatorSource.value(), this->getAssetsPrefix());
    }
  }

  if (m_props->capInsets != props->capInsets) {
    this->getLocalRootArkUINode().setCapInsets(
        props->capInsets, m_layoutMetrics.pointScaleFactor);
  }

  if (m_rawProps.fadeDuration != rawProps.fadeDuration) {
    m_rawProps.fadeDuration = rawProps.fadeDuration;
    if (m_rawProps.fadeDuration.has_value()) {
      this->getLocalRootArkUINode().setFadeDuration(
          m_rawProps.fadeDuration.value());
    } else {
      // reset if no value passed
      this->getLocalRootArkUINode().setFadeDuration(0);
    }
  }

  if (m_rawProps.resizeMethod != rawProps.resizeMethod) {
    m_rawProps.resizeMethod = rawProps.resizeMethod;
    if (m_rawProps.resizeMethod.has_value()) {
      this->getLocalRootArkUINode().setResizeMethod(
          m_rawProps.resizeMethod.value());
    } else {
      this->getLocalRootArkUINode().resetResizeMethod();
    }
  }

  if (m_rawProps.focusable != rawProps.focusable) {
    m_rawProps.focusable = rawProps.focusable;
    if (m_rawProps.focusable.has_value()) {
      this->getLocalRootArkUINode().setFocusable(m_rawProps.focusable.value());
    } else {
      this->getLocalRootArkUINode().resetFocusable();
    }
  }

  if (m_rawProps.alt != rawProps.alt) {
    m_rawProps.alt = rawProps.alt;
    if (m_rawProps.alt.has_value()) {
      this->getLocalRootArkUINode().setAccessibilityText(
          m_rawProps.alt.value());
    } else {
      this->getLocalRootArkUINode().resetAccessibilityText();
    }
  }

  if (m_layoutMetrics.frame.size.width == 0 &&
      m_layoutMetrics.frame.size.height == 0 &&
      m_layoutMetrics != facebook::react::EmptyLayoutMetrics) {
    auto wDim = props->yogaStyle.dimension(facebook::yoga::Dimension::Width);
    auto hDim = props->yogaStyle.dimension(facebook::yoga::Dimension::Height);
    float wVp = wDim.isPoints() ? wDim.value().unwrap() : 0;
    float hVp = hDim.isPoints() ? hDim.value().unwrap() : 0;
    if (wVp > 0 || hVp > 0) {
      this->getLocalRootArkUINode().setWidth(wVp).setHeight(hVp);
    }
  }
}

void ImageComponentInstance::onImageSourceCacheUpdate() {
  setSources({m_state->getData().getImageSource()});
}

void ImageComponentInstance::onStateChanged(SharedConcreteState const& state) {
  CppComponentInstance::onStateChanged(state);
  setSources({state->getData().getImageSource()});
  this->getLocalRootArkUINode().setBlur(
      state->getData().getImageRequestParams().blurRadius);
}

ImageNode& ImageComponentInstance::getLocalRootArkUINode() {
  return m_imageNode;
}

void ImageComponentInstance::onComplete(float width, float height) {
  dispatchOrScheduleEvent(
      EventType::ON_LOAD,
      [uri = m_imageSource.uri, width, height](
          facebook::jsi::Runtime& runtime) {
        auto payload = facebook::jsi::Object(runtime);
        auto source = facebook::jsi::Object(runtime);
        source.setProperty(runtime, "width", width);
        source.setProperty(runtime, "height", height);
        source.setProperty(runtime, "uri", uri.c_str());
        payload.setProperty(runtime, "source", source);
        return payload;
      });
  dispatchOrScheduleEvent(EventType::ON_LOAD_END);
}

void ImageComponentInstance::onError(int32_t errorCode) {
  if (m_eventEmitter == nullptr) {
    return;
  }

  std::string errMsg = "error message: the image load failed, ";
  if (errorCode == 401) {
    errMsg =
        "error message: the image could not be obtained because the image path is invalid, ";
  } else if (errorCode == 103101) {
    errMsg = "error message: the image format is not supported, ";
  }

  errMsg += std::string("error code: ") + std::to_string(errorCode);
  dispatchOrScheduleEvent(
      EventType::ON_ERROR, [errMsg](facebook::jsi::Runtime& runtime) {
        auto payload = facebook::jsi::Object(runtime);
        auto source = facebook::jsi::Object(runtime);
        source.setProperty(runtime, "error", errMsg);
        payload.setProperty(runtime, "source", source);
        return payload;
      });
  dispatchOrScheduleEvent(EventType::ON_LOAD_END);
}

void ImageComponentInstance::onProgress(uint32_t loaded, uint32_t total) {
  dispatchOrScheduleEvent(
      EventType::ON_PROGRESS, [=](facebook::jsi::Runtime& runtime) {
        auto payload = facebook::jsi::Object(runtime);
        payload.setProperty(runtime, "loaded", (int32_t)loaded);
        payload.setProperty(runtime, "total", (int32_t)total);
        return payload;
      });
}

std::string ImageComponentInstance::getBundlePath() {
  auto rnInstance = m_deps->rnInstance.lock();
  RNOH_ASSERT(rnInstance != nullptr);
  return rnInstance->getBundlePath();
}

std::string ImageComponentInstance::getHspModuleName() {
  auto rnInstance = m_deps->rnInstance.lock();
  RNOH_ASSERT(rnInstance != nullptr);
  return rnInstance->getHspModuleName();
}

std::string ImageComponentInstance::getAssetsPrefix() {
  auto bundlePath = getBundlePath();
  auto position = bundlePath.rfind('/');

  if (position == std::string::npos || bundlePath.find('/', 0) != 0) {
    if (this->getHspModuleName().empty()) {
      return std::string(RAWFILE_PREFIX);
    }
    return std::string(RESFILE_PREFIX) + this->getHspModuleName() +
        std::string(RESFILE_PATH);
  }

  auto prefix = std::string(FILE_PREFIX) + bundlePath.substr(0, position + 1);
  return prefix;
}

ImageComponentInstance::ImageRawProps
ImageComponentInstance::ImageRawProps::getFromDynamic(folly::dynamic value) {
  auto resizeMethod = (value.count("resizeMethod") > 0)
      ? std::optional(value["resizeMethod"].asString())
      : std::nullopt;
  auto focusable = (value.count("focusable") > 0)
      ? std::optional(value["focusable"].asBool())
      : std::nullopt;
  auto alt = (value.count("alt") > 0) ? std::optional(value["alt"].asString())
                                      : std::nullopt;
  auto loadingIndicatorSource = (value.count("loadingIndicatorSource") > 0)
      ? std::optional(value["loadingIndicatorSource"].at("uri").getString())
      : std::nullopt;
  auto fadeDuration = (value.count("fadeDuration") > 0)
      ? std::optional(value["fadeDuration"].asInt())
      : std::nullopt;

  return {resizeMethod, focusable, alt, loadingIndicatorSource, fadeDuration};
}

} // namespace rnoh

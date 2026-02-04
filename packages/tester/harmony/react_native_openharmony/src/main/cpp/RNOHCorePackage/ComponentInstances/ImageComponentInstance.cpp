/**
 * Copyright (c) 2024 Huawei Technologies Co., Ltd.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include "ImageComponentInstance.h"
#include <RNOH/RNInstanceInternal.h>
#include <algorithm>
#include <cctype>
#include <cstring>
#include <fstream>
#include <react/renderer/components/image/ImageProps.h>
#include <react/renderer/components/image/ImageState.h>
#include <react/renderer/core/ConcreteState.h>
#include <sstream>
#include <string_view>
#include <vector>
#include <arkui/drawable_descriptor.h>
#include <multimedia/image_framework/image/pixelmap_native.h>
#include <rawfile/raw_file_manager.h>
#include "ffrt/cpp/pattern/job_partner.h"
#include "third-party/avif/avif.h"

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
    "avif",
};

namespace {

std::string toLowerAscii(std::string value) {
  std::transform(value.begin(), value.end(), value.begin(),
    [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
  return value;
}

bool hasAvifExtension(std::string const& uri) {
  auto end = uri.find_first_of("?#");
  auto path = uri.substr(0, end);
  auto dotPos = path.find_last_of('.');
  if (dotPos == std::string::npos) {
    return false;
  }
  auto ext = path.substr(dotPos + 1);
  return toLowerAscii(ext) == "avif";
}

bool isAvifDataUri(std::string const& uri) {
  if (uri.rfind(BASE_64_PREFIX, 0) != 0) {
    return false;
  }
  auto base64Pos = uri.find(BASE_64_MARK);
  if (base64Pos == std::string::npos) {
    return false;
  }
  size_t mimeStart = BASE_64_PREFIX.length();
  if (base64Pos <= mimeStart) {
    return false;
  }
  auto mimeType = uri.substr(mimeStart, base64Pos - mimeStart);
  auto lowerMimeType = toLowerAscii(mimeType);
  return lowerMimeType == "image/avif" || lowerMimeType == "image/avif-sequence";
}

bool isAvifCandidate(std::string const& uri) {
  if (uri.rfind(BASE_64_PREFIX, 0) == 0) {
    return isAvifDataUri(uri);
  }
  return hasAvifExtension(uri);
}

int8_t decodeBase64Char(unsigned char c) {
  if (c >= 'A' && c <= 'Z') {
    return static_cast<int8_t>(c - 'A');
  }
  if (c >= 'a' && c <= 'z') {
    return static_cast<int8_t>(c - 'a' + 26);
  }
  if (c >= '0' && c <= '9') {
    return static_cast<int8_t>(c - '0' + 52);
  }
  if (c == '+') {
    return 62;
  }
  if (c == '/') {
    return 63;
  }
  return -1;
}

std::vector<uint8_t> decodeBase64(std::string const& input) {
  std::vector<uint8_t> output;
  output.reserve(input.size() * 3 / 4);
  int val = 0;
  int valb = -8;
  for (unsigned char c : input) {
    if (c == '=') {
      break;
    }
    int8_t d = decodeBase64Char(c);
    if (d < 0) {
      continue;
    }
    val = (val << 6) + d;
    valb += 6;
    if (valb >= 0) {
      output.push_back(static_cast<uint8_t>((val >> valb) & 0xFF));
      valb -= 8;
    }
  }
  return output;
}

std::vector<uint8_t> readFileBinary(std::string const& absolutePath) {
  std::ifstream file(absolutePath, std::ifstream::binary);
  if (!file.is_open()) {
    return {};
  }
  file.seekg(0, std::ios::end);
  auto length = file.tellg();
  if (length <= 0) {
    return {};
  }
  std::vector<uint8_t> buffer(static_cast<size_t>(length));
  file.seekg(0, std::ios::beg);
  file.read(reinterpret_cast<char*>(buffer.data()), length);
  return buffer;
}

std::vector<uint8_t> readRawFile(NativeResourceManager const* resourceManager, std::string const& rawFilePath) {
  if (resourceManager == nullptr) {
    return {};
  }
  auto rawFile =
      std::unique_ptr<RawFile, decltype(&OH_ResourceManager_CloseRawFile)>(
          OH_ResourceManager_OpenRawFile(
              const_cast<NativeResourceManager*>(resourceManager), rawFilePath.c_str()),
          OH_ResourceManager_CloseRawFile);
  if (!rawFile) {
    return {};
  }
  auto length = OH_ResourceManager_GetRawFileSize(rawFile.get());
  if (length == 0) {
    return {};
  }
  std::vector<uint8_t> buffer(length);
  if (OH_ResourceManager_ReadRawFile(rawFile.get(), buffer.data(), length) != length) {
    return {};
  }
  return buffer;
}

std::vector<uint8_t> loadAvifBufferFromUri(
    std::string const& uri,
    std::string const& prefix,
    NativeResourceManager const* resourceManager) {
  if (uri.rfind(BASE_64_PREFIX, 0) == 0) {
    auto base64Pos = uri.find(BASE_64_MARK);
    if (base64Pos == std::string::npos) {
      return {};
    }
    auto base64 = uri.substr(base64Pos + BASE_64_FORMAT_LENGTH);
    return decodeBase64(base64);
  }

  if (uri.rfind("asset://", 0) == 0) {
    auto rawPath = std::string("assets/") + uri.substr(strlen("asset://"));
    return readRawFile(resourceManager, rawPath);
  }

  if (uri.rfind("resource://RAWFILE/", 0) == 0) {
    auto rawPath = uri.substr(strlen("resource://RAWFILE/"));
    return readRawFile(resourceManager, rawPath);
  }

  if (uri.rfind("file://", 0) == 0) {
    return readFileBinary(uri.substr(strlen("file://")));
  }

  if (!prefix.empty() && prefix.rfind("file://", 0) == 0 && !uri.empty() && uri[0] != '/') {
    auto prefixPath = prefix.substr(strlen("file://"));
    return readFileBinary(prefixPath + uri);
  }

  if (!prefix.empty() && prefix.rfind("resource://RAWFILE/", 0) == 0 && !uri.empty()) {
    auto rawPath = prefix.substr(strlen("resource://RAWFILE/")) + uri;
    return readRawFile(resourceManager, rawPath);
  }

  if (!uri.empty() && uri[0] == '/') {
    return readFileBinary(uri);
  }

  return {};
}

} // namespace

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
}

ImageComponentInstance::~ImageComponentInstance() {
  clearAvifDrawable();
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
  auto prefix = getAbsolutePathPrefix(getBundlePath());
  clearAvifDrawable();
  if (isAvifCandidate(imageLocator) && trySetAvifSource(imageLocator, prefix)) {
    return;
  }
  this->getLocalRootArkUINode().setSources(imageLocator, prefix);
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
}

void ImageComponentInstance::clearAvifDrawable() {
  if (m_avifDrawableDescriptor != nullptr) {
    OH_ArkUI_DrawableDescriptor_Dispose(m_avifDrawableDescriptor);
    m_avifDrawableDescriptor = nullptr;
  }
  if (m_avifPixelmap != nullptr) {
    OH_PixelmapNative_Release(m_avifPixelmap);
    m_avifPixelmap = nullptr;
  }
}

bool ImageComponentInstance::trySetAvifSource(std::string const& uri, std::string const& prefix) {
  auto rnInstance = m_deps->rnInstance.lock();
  auto resourceManager = rnInstance ? rnInstance->getNativeResourceManager() : nullptr;
  auto buffer = loadAvifBufferFromUri(uri, prefix, resourceManager);
  if (buffer.empty()) {
    return false;
  }
  if (isAvifImage(buffer.data(), static_cast<int>(buffer.size())) != 1) {
    return false;
  }
  auto info = getInfo(buffer.data(), static_cast<int>(buffer.size()));
  if (info == nullptr) {
    return false;
  }
  auto width = info->width;
  auto height = info->height;
  encodedFree(info);
  if (width == 0 || height == 0) {
    return false;
  }
  std::vector<uint8_t> pixels(static_cast<size_t>(width) * height * 4);
  auto stride = width * 4;
  auto decoded = decode(
      buffer.data(),
      static_cast<int>(buffer.size()),
      pixels.data(),
      width,
      height,
      stride,
      AVIF_RGB_FORMAT_BGRA,
      0);
  if (!decoded) {
    return false;
  }
  OH_Pixelmap_InitializationOptions* options = nullptr;
  if (OH_PixelmapInitializationOptions_Create(&options) != IMAGE_SUCCESS) {
    return false;
  }
  OH_PixelmapInitializationOptions_SetWidth(options, width);
  OH_PixelmapInitializationOptions_SetHeight(options, height);
  OH_PixelmapInitializationOptions_SetPixelFormat(options, PIXEL_FORMAT_BGRA_8888);
  OH_PixelmapInitializationOptions_SetSrcPixelFormat(options, PIXEL_FORMAT_BGRA_8888);
  OH_PixelmapInitializationOptions_SetAlphaType(options, PIXELMAP_ALPHA_TYPE_UNPREMULTIPLIED);
  OH_PixelmapInitializationOptions_SetEditable(options, false);
  OH_PixelmapInitializationOptions_SetRowStride(options, static_cast<int32_t>(stride));
  OH_PixelmapNative* pixelmap = nullptr;
  auto imageErr = OH_PixelmapNative_CreatePixelmap(
      pixels.data(),
      pixels.size(),
      options,
      &pixelmap);
  OH_PixelmapInitializationOptions_Release(options);
  if (imageErr != IMAGE_SUCCESS || pixelmap == nullptr) {
    return false;
  }
  auto descriptor = OH_ArkUI_DrawableDescriptor_CreateFromPixelMap(pixelmap);
  if (descriptor == nullptr) {
    OH_PixelmapNative_Release(pixelmap);
    return false;
  }
  m_avifPixelmap = pixelmap;
  m_avifDrawableDescriptor = descriptor;
  this->getLocalRootArkUINode().setSourceDrawable(descriptor, uri);
  return true;
}

void ImageComponentInstance::onImageSourceCacheUpdate() {
  setSources({m_state->getData().getImageSource()});
}

void ImageComponentInstance::onStateChanged(SharedConcreteState const& state) {
  CppComponentInstance::onStateChanged(state);
  setSources({state->getData().getImageSource()});
  this->getLocalRootArkUINode().setBlur(state->getData().getBlurRadius());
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

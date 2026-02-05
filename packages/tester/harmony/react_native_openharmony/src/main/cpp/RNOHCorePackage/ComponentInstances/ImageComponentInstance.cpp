/**
 * Copyright (c) 2024 Huawei Technologies Co., Ltd.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE-MIT file in the root directory of this source tree.
 */

#include "ImageComponentInstance.h"
#include <algorithm>
#include <cctype>
#include <cstring>
#include <cstdlib>
#include <fstream>
#include <memory>
#include <thread>
#include <react/renderer/components/image/ImageProps.h>
#include <react/renderer/components/image/ImageState.h>
#include <react/renderer/core/ConcreteState.h>
#include <vector>
#include <glog/logging.h>
#include <arkui/drawable_descriptor.h>
#include <multimedia/image_framework/image/pixelmap_native.h>
#include <rawfile/raw_file_manager.h>
#include <resourcemanager/ohresmgr.h>
#include "ffrt/cpp/pattern/job_partner.h"
#include "RNOH/RNInstance.h"
#include "third-party/avif/avif.h"

namespace rnoh {

const std::string RAWFILE_PREFIX = "resource://RAWFILE/assets/";
const std::string INVALID_PATH_PREFIX = "invalidpathprefix/";
const std::string RESFILE_PREFIX = "file:///data/storage/el1/bundle/";
const std::string BASE_64_PREFIX = "data:";
const std::string BASE_64_MARK = ";base64,";
const std::int32_t BASE_64_FORMAT_LENGTH = 8; // length of ";base64,"
const std::int32_t BASE_64_MIME_TYPE_LENGTH = 6; // length of "image/"
const std::string BASE_64_STANDARD_PREFIX = "data:image/png;base64,";
const std::string RESFILE_PATH = "/resources/resfile/assets/";
const std::string MEDIA_PREFIX = "resource://MEDIA/";
const std::string MEDIA_PREFIX_LOWER = "resource://media/";
const std::string MEDIA_SCHEME = "media://";
const std::string AVIF_PREFETCH_MESSAGE = "AVIF_PREFETCH_REQUEST";
const uint64_t AVIF_REMOTE_FALLBACK_TIMEOUT_MS = 5000;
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
  if (uri.rfind(MEDIA_PREFIX, 0) == 0 || uri.rfind(MEDIA_PREFIX_LOWER, 0) == 0 ||
      uri.rfind(MEDIA_SCHEME, 0) == 0) {
    return true;
  }
  return hasAvifExtension(uri);
}

bool isRemoteHttpUrl(std::string const& uri) {
  return uri.rfind("http://", 0) == 0 || uri.rfind("https://", 0) == 0;
}

std::string normalizeMediaName(std::string value) {
  auto end = value.find_first_of("?#");
  if (end != std::string::npos) {
    value = value.substr(0, end);
  }
  auto dotPos = value.find_last_of('.');
  if (dotPos != std::string::npos) {
    value = value.substr(0, dotPos);
  }
  return value;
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

std::vector<uint8_t> readMediaByName(NativeResourceManager const* resourceManager,
    std::string const& mediaName) {
  if (resourceManager == nullptr || mediaName.empty()) {
    return {};
  }
  uint8_t* data = nullptr;
  uint64_t length = 0;
  auto result = OH_ResourceManager_GetMediaByName(
      resourceManager, mediaName.c_str(), &data, &length, 0);
  LOG(INFO) << "AVIF media read, name=" << mediaName << " result=" << result
            << " length=" << length;
  // ohresmgr.h doesn't provide a media release API, so use free() for the buffer.
  std::unique_ptr<uint8_t, decltype(&free)> dataGuard(data, free);
  if (result != SUCCESS || data == nullptr || length == 0) {
    return {};
  }
  std::vector<uint8_t> buffer(data, data + length);
  return buffer;
}

std::vector<uint8_t> loadAvifBufferFromUri(
    std::string const& uri,
    std::string const& prefix,
    NativeResourceManager const* resourceManager) {
  LOG(INFO) << "AVIF load buffer, uri=" << uri << " prefix=" << prefix;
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
    LOG(INFO) << "AVIF load from asset rawfile, path=" << rawPath;
    return readRawFile(resourceManager, rawPath);
  }

  if (uri.rfind("resource://RAWFILE/", 0) == 0) {
    auto rawPath = uri.substr(strlen("resource://RAWFILE/"));
    LOG(INFO) << "AVIF load from RAWFILE, path=" << rawPath;
    return readRawFile(resourceManager, rawPath);
  }

  if (uri.rfind(MEDIA_PREFIX, 0) == 0) {
    auto mediaName = normalizeMediaName(uri.substr(MEDIA_PREFIX.length()));
    LOG(INFO) << "AVIF load from MEDIA, name=" << mediaName;
    return readMediaByName(resourceManager, mediaName);
  }

  if (uri.rfind(MEDIA_PREFIX_LOWER, 0) == 0) {
    auto mediaName = normalizeMediaName(uri.substr(MEDIA_PREFIX_LOWER.length()));
    LOG(INFO) << "AVIF load from media (lower), name=" << mediaName;
    return readMediaByName(resourceManager, mediaName);
  }

  if (uri.rfind(MEDIA_SCHEME, 0) == 0) {
    auto mediaName = normalizeMediaName(uri.substr(MEDIA_SCHEME.length()));
    LOG(INFO) << "AVIF load from media scheme, name=" << mediaName;
    return readMediaByName(resourceManager, mediaName);
  }

  if (uri.rfind("file://", 0) == 0) {
    LOG(INFO) << "AVIF load from file uri";
    return readFileBinary(uri.substr(strlen("file://")));
  }

  if (!prefix.empty() && prefix.rfind("file://", 0) == 0 && !uri.empty() && uri[0] != '/') {
    auto prefixPath = prefix.substr(strlen("file://"));
    LOG(INFO) << "AVIF load from file prefix, path=" << (prefixPath + uri);
    return readFileBinary(prefixPath + uri);
  }

  if (!prefix.empty() && prefix.rfind("resource://RAWFILE/", 0) == 0 && !uri.empty()) {
    auto rawPath = prefix.substr(strlen("resource://RAWFILE/")) + uri;
    LOG(INFO) << "AVIF load from RAWFILE prefix, path=" << rawPath;
    return readRawFile(resourceManager, rawPath);
  }

  if (!uri.empty() && uri[0] == '/') {
    LOG(INFO) << "AVIF load from absolute path=" << uri;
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
}

ImageComponentInstance::~ImageComponentInstance() {
  cancelAvifRemoteFallback();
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

  auto uri = m_deps->imageSourceResolver->resolveImageSource(
      *this, m_layoutMetrics, sources);
  LOG(INFO) << "Image setSources, tag=" << this->getTag()
            << " size=" << m_layoutMetrics.frame.size.width << "x"
            << m_layoutMetrics.frame.size.height
            << " scale=" << m_layoutMetrics.pointScaleFactor
            << " uri=" << uri;
  if (uri.rfind(BASE_64_PREFIX, 0) == 0 && uri.find(BASE_64_MARK) != std::string::npos) {
    uri = processBase64Uri(uri);
  }
  auto prefix = getAbsolutePathPrefix(getBundlePath());
  LOG(INFO) << "Image setSources, prefix=" << prefix;
  if (!m_pendingAvifRemoteUri.empty()) {
    bool isSameRemote = uri == m_pendingAvifRemoteUri;
    bool isCachedRemote = false;
    if (uri.rfind("file://", 0) == 0 && m_deps && m_deps->imageSourceResolver) {
      isCachedRemote = m_deps->imageSourceResolver->isRemoteAvifFileUri(uri);
    }
    if (!isSameRemote && !isCachedRemote) {
      cancelAvifRemoteFallback();
      m_pendingAvifRemoteUri.clear();
    }
  }
  clearAvifDrawable();
  bool shouldTryAvif = isAvifCandidate(uri);
  if (!shouldTryAvif && uri.rfind("file://", 0) == 0 && m_deps &&
      m_deps->imageSourceResolver &&
      m_deps->imageSourceResolver->isRemoteAvifFileUri(uri)) {
    shouldTryAvif = true;
    LOG(INFO) << "Image setSources, try AVIF for cached remote file, uri=" << uri;
  }
  if (!shouldTryAvif && !m_pendingAvifRemoteUri.empty() && uri.rfind("file://", 0) == 0) {
    shouldTryAvif = true;
    LOG(INFO) << "Image setSources, retry AVIF from cached file, pendingRemote="
              << m_pendingAvifRemoteUri << " uri=" << uri;
  }
  if (shouldTryAvif && trySetAvifSource(uri, prefix)) {
    LOG(INFO) << "Image setSources, handled by AVIF path, uri=" << uri;
    return;
  }
  LOG(INFO) << "Image setSources, fallback to ArkUI Image, uri=" << uri;
  this->getLocalRootArkUINode().setSources(uri, prefix);
}

std::string ImageComponentInstance::getBundlePath() {
  if (!m_deps) {
    return INVALID_PATH_PREFIX;
  }

  auto rnInstance = m_deps->rnInstance.lock();
  if (!rnInstance) {
    return INVALID_PATH_PREFIX;
  }

  auto internalInstance = std::dynamic_pointer_cast<RNInstanceInternal>(rnInstance);
  if (!internalInstance) {
    return INVALID_PATH_PREFIX;
  }

  std::string bundlePath = internalInstance->getBundlePath();
  if (bundlePath.empty()) {
    return INVALID_PATH_PREFIX;
  }

  return bundlePath;
}

std::string ImageComponentInstance::getHspModuleName() {
  if (!m_deps) {
    return "";
  }

  auto rnInstance = m_deps->rnInstance.lock();
  if (!rnInstance) {
    return "";
  }

  auto internalInstance = std::dynamic_pointer_cast<RNInstanceInternal>(rnInstance);
  if (!internalInstance) {
    return "";
  }
  return internalInstance->getHspModuleName();
}

std::string ImageComponentInstance::getAbsolutePathPrefix(std::string const& bundlePath) {
  if (bundlePath == INVALID_PATH_PREFIX) {
    return INVALID_PATH_PREFIX;
  }
  
  auto pos = bundlePath.rfind('/');
  if (pos == std::string::npos || bundlePath.find('/', 0) != 0) {
    if (this->getHspModuleName().empty()) {
      return std::string(RAWFILE_PREFIX);
    }
    return std::string(RESFILE_PREFIX) + this->getHspModuleName() +
        std::string(RESFILE_PATH);
  }

  std::string prefix = "file://" + bundlePath.substr(0, pos + 1);
  return prefix;
}

void ImageComponentInstance::onPropsChanged(SharedConcreteProps const& props) {
  CppComponentInstance::onPropsChanged(props);

  auto rawProps = ImageRawProps::getFromDynamic(props->rawProps);

  if (!m_props || m_props->sources != props->sources) {
    setSources(props->sources);
    if (!this->getLocalRootArkUINode().getUri().empty()) {
      onLoadStart();
    }
  }

  if (!m_props || m_props->tintColor != props->tintColor) {
    this->getLocalRootArkUINode().setTintColor(props->tintColor);
  }

  if (!m_props || m_props->blurRadius != props->blurRadius) {
    this->getLocalRootArkUINode().setBlur(props->blurRadius);
  }

  if (!m_props || m_props->resizeMode != props->resizeMode) {
    this->getLocalRootArkUINode().setObjectRepeat(props->resizeMode);
    this->getLocalRootArkUINode().setResizeMode(props->resizeMode);
  }

  if (!m_props || m_props->capInsets != props->capInsets) {
    this->getLocalRootArkUINode().setCapInsets(props->capInsets, m_layoutMetrics.pointScaleFactor);
  }

  if (!m_props || m_props->defaultSources != props->defaultSources) {
    if (!(props->defaultSources.empty())) {
      this->getLocalRootArkUINode().setAlt(props->defaultSources[0].uri, getAbsolutePathPrefix(getBundlePath()));
    }
  }

  if (m_rawProps.fadeDuration != rawProps.fadeDuration) {
    m_rawProps.fadeDuration = rawProps.fadeDuration;
    if (m_rawProps.fadeDuration.has_value()) {
      this->getLocalRootArkUINode().setFadeDuration(
          m_rawProps.fadeDuration.value());
    }
  }

  if (m_rawProps.loadingIndicatorSource != rawProps.loadingIndicatorSource) {
    m_rawProps.loadingIndicatorSource = rawProps.loadingIndicatorSource;
    if (m_rawProps.loadingIndicatorSource.has_value()) {
      this->getLocalRootArkUINode().setAlt(
          m_rawProps.loadingIndicatorSource.value(), getAbsolutePathPrefix(getBundlePath()));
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
  stopAvifAnimation();
  releaseAvifDrawable();
}

void ImageComponentInstance::releaseAvifDrawable() {
  if (m_avifDrawableDescriptor != nullptr) {
    LOG(INFO) << "AVIF clear drawable, tag=" << this->getTag();
    OH_ArkUI_DrawableDescriptor_Dispose(m_avifDrawableDescriptor);
    m_avifDrawableDescriptor = nullptr;
  }
  if (m_avifPixelmap != nullptr) {
    LOG(INFO) << "AVIF clear pixelmap, tag=" << this->getTag();
    OH_PixelmapNative_Release(m_avifPixelmap);
    m_avifPixelmap = nullptr;
  }
}

void ImageComponentInstance::cancelAvifRemoteFallback() {
  m_avifRemoteFallbackGeneration++;
  auto rnInstance =
      std::dynamic_pointer_cast<RNInstanceInternal>(m_deps->rnInstance.lock());
  if (rnInstance) {
    auto taskExecutor = rnInstance->getTaskExecutor();
    if (taskExecutor && m_avifRemoteFallbackTask.has_value()) {
      taskExecutor->cancelDelayedTask(*m_avifRemoteFallbackTask);
    }
  }
  m_avifRemoteFallbackTask.reset();
  m_avifRemoteFallbackUri.clear();
  m_avifRemoteFallbackPrefix.clear();
}

bool ImageComponentInstance::scheduleAvifRemoteFallback(
    std::string const& uri,
    std::string const& prefix) {
  if (uri.empty()) {
    return false;
  }
  auto rnInstance =
      std::dynamic_pointer_cast<RNInstanceInternal>(m_deps->rnInstance.lock());
  if (!rnInstance) {
    return false;
  }
  auto taskExecutor = rnInstance->getTaskExecutor();
  if (!taskExecutor) {
    return false;
  }
  if (m_avifRemoteFallbackUri == uri && m_avifRemoteFallbackTask.has_value()) {
    return true;
  }
  if (m_avifRemoteFallbackTask.has_value()) {
    taskExecutor->cancelDelayedTask(*m_avifRemoteFallbackTask);
  }
  m_avifRemoteFallbackUri = uri;
  m_avifRemoteFallbackPrefix = prefix;
  auto generation = ++m_avifRemoteFallbackGeneration;
  auto weakSelf = this->weak_from_this();
  m_avifRemoteFallbackTask = taskExecutor->runDelayedTask(
      TaskThread::MAIN,
      [weakSelf, generation, uri]() {
        auto shared = weakSelf.lock();
        if (!shared) {
          return;
        }
        auto self = std::static_pointer_cast<ImageComponentInstance>(shared);
        if (generation != self->m_avifRemoteFallbackGeneration) {
          return;
        }
        if (self->m_pendingAvifRemoteUri != uri) {
          return;
        }
        LOG(INFO) << "AVIF prefetch timeout, fallback to ArkUI, uri=" << uri;
        self->m_pendingAvifRemoteUri.clear();
        self->m_avifRemoteFallbackTask.reset();
        auto prefix = self->m_avifRemoteFallbackPrefix;
        self->m_avifRemoteFallbackUri.clear();
        self->m_avifRemoteFallbackPrefix.clear();
        self->getLocalRootArkUINode().setSources(uri, prefix);
      },
      AVIF_REMOTE_FALLBACK_TIMEOUT_MS);
  return true;
}

bool ImageComponentInstance::setAvifDrawableFromPixels(
    std::vector<uint8_t> const& pixels,
    uint32_t width,
    uint32_t height,
    uint32_t stride,
    std::string const& uri) {
  if (pixels.empty() || width == 0 || height == 0 || stride == 0) {
    LOG(INFO) << "AVIF pixel data invalid, uri=" << uri;
    return false;
  }
  releaseAvifDrawable();
  OH_Pixelmap_InitializationOptions* options = nullptr;
  if (OH_PixelmapInitializationOptions_Create(&options) != IMAGE_SUCCESS) {
    LOG(INFO) << "AVIF pixelmap options create failed";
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
      const_cast<uint8_t*>(pixels.data()),
      pixels.size(),
      options,
      &pixelmap);
  OH_PixelmapInitializationOptions_Release(options);
  if (imageErr != IMAGE_SUCCESS || pixelmap == nullptr) {
    LOG(INFO) << "AVIF pixelmap create failed, err=" << imageErr;
    return false;
  }
  auto descriptor = OH_ArkUI_DrawableDescriptor_CreateFromPixelMap(pixelmap);
  if (descriptor == nullptr) {
    OH_PixelmapNative_Release(pixelmap);
    LOG(INFO) << "AVIF drawable descriptor create failed";
    return false;
  }
  m_avifPixelmap = pixelmap;
  m_avifDrawableDescriptor = descriptor;
  LOG(INFO) << "AVIF drawable set on ImageNode, uri=" << uri;
  this->getLocalRootArkUINode().setSourceDrawable(descriptor, uri);
  return true;
}

void ImageComponentInstance::stopAvifAnimation() {
  m_avifAnimationGeneration++;
  m_avifDecodeGeneration++;
  if (!m_avifAnimating) {
    m_avifFrames.clear();
    m_avifFrameIndex = 0;
    m_avifLoopCount = 0;
    m_avifRepetitionCount = AVIF_REPETITION_COUNT_UNKNOWN;
    m_avifAnimationUri.clear();
    return;
  }
  auto rnInstance =
      std::dynamic_pointer_cast<RNInstanceInternal>(m_deps->rnInstance.lock());
  if (rnInstance) {
    auto taskExecutor = rnInstance->getTaskExecutor();
    if (taskExecutor && m_avifFrameTask.has_value()) {
      taskExecutor->cancelDelayedTask(*m_avifFrameTask);
    }
  }
  m_avifFrameTask.reset();
  m_avifFrames.clear();
  m_avifFrameIndex = 0;
  m_avifLoopCount = 0;
  m_avifRepetitionCount = AVIF_REPETITION_COUNT_UNKNOWN;
  m_avifAnimating = false;
  m_avifAnimationUri.clear();
}

bool ImageComponentInstance::decodeAvifAnimationFrames(
    std::vector<uint8_t> const& buffer,
    std::vector<AvifFrame>& outFrames,
    int& repetitionCount,
    std::string const& uri) {
  outFrames.clear();
  repetitionCount = AVIF_REPETITION_COUNT_UNKNOWN;
  auto decodeWithLibavif = [&](std::vector<AvifFrame>& frames,
                               int& outRepetitionCount) -> bool {
    avifDecoder* decoder = avifDecoderCreate();
    if (decoder == nullptr) {
      LOG(INFO) << "AVIF animation decoder create failed, uri=" << uri;
      return false;
    }
    decoder->strictFlags = AVIF_STRICT_DISABLED;
    decoder->allowProgressive = AVIF_TRUE;
    decoder->allowIncremental = AVIF_TRUE;
    decoder->ignoreExif = AVIF_TRUE;
    decoder->ignoreXMP = AVIF_TRUE;
    auto res = avifDecoderSetIOMemory(decoder, buffer.data(), buffer.size());
    if (res != AVIF_RESULT_OK) {
      LOG(INFO) << "AVIF animation set memory failed, res=" << res
                << " (" << avifResultToString(res) << ") uri=" << uri;
      avifDecoderDestroy(decoder);
      return false;
    }
    res = avifDecoderParse(decoder);
    if (res != AVIF_RESULT_OK || decoder->image == nullptr) {
      LOG(INFO) << "AVIF animation parse failed, res=" << res
                << " (" << avifResultToString(res) << ")"
                << " diag=" << decoder->diag.error
                << " uri=" << uri;
      avifDecoderDestroy(decoder);
      return false;
    }
    if (decoder->imageCount <= 1) {
      avifDecoderDestroy(decoder);
      return false;
    }
    outRepetitionCount = decoder->repetitionCount;
    frames.reserve(decoder->imageCount);
    for (uint32_t i = 0; i < static_cast<uint32_t>(decoder->imageCount); i++) {
      res = avifDecoderNthImage(decoder, i);
      if (res != AVIF_RESULT_OK) {
        LOG(INFO) << "AVIF animation nth image failed, res=" << res
                  << " (" << avifResultToString(res) << ") uri=" << uri;
        avifDecoderDestroy(decoder);
        frames.clear();
        return false;
      }
      avifImageTiming timing;
      uint32_t durationMs = 100;
      if (avifDecoderNthImageTiming(decoder, i, &timing) == AVIF_RESULT_OK) {
        durationMs = static_cast<uint32_t>(std::max(1.0, timing.duration * 1000.0));
      }
      avifRGBImage rgb;
      avifRGBImageSetDefaults(&rgb, decoder->image);
      rgb.format = AVIF_RGB_FORMAT_BGRA;
      rgb.depth = 8;
      res = avifRGBImageAllocatePixels(&rgb);
      if (res != AVIF_RESULT_OK) {
        LOG(INFO) << "AVIF animation rgb allocate failed, res=" << res
                  << " (" << avifResultToString(res) << ") uri=" << uri;
        avifDecoderDestroy(decoder);
        frames.clear();
        return false;
      }
      res = avifImageYUVToRGB(decoder->image, &rgb);
      if (res != AVIF_RESULT_OK) {
        LOG(INFO) << "AVIF animation YUV->RGB failed, res=" << res
                  << " (" << avifResultToString(res) << ") uri=" << uri;
        avifRGBImageFreePixels(&rgb);
        avifDecoderDestroy(decoder);
        frames.clear();
        return false;
      }
      AvifFrame frame;
      frame.width = decoder->image->width;
      frame.height = decoder->image->height;
      frame.stride = rgb.rowBytes;
      frame.durationMs = durationMs;
      auto totalSize = static_cast<size_t>(rgb.rowBytes) * rgb.height;
      frame.pixels.assign(rgb.pixels, rgb.pixels + totalSize);
      avifRGBImageFreePixels(&rgb);
      frames.push_back(std::move(frame));
    }
    avifDecoderDestroy(decoder);
    return !frames.empty();
  };
  std::vector<AvifFrame> frames;
  if (decodeWithLibavif(frames, repetitionCount)) {
    outFrames = std::move(frames);
    return true;
  }

  LOG(INFO) << "AVIF animation fallback to wrapper decoder, uri=" << uri;
  auto decoder = std::unique_ptr<AvifDecoderCpp, decltype(&encoded2Free)>(
      createDecoder(
          const_cast<uint8_t*>(buffer.data()),
          static_cast<int>(buffer.size()),
          0),
      encoded2Free);
  if (!decoder) {
    LOG(INFO) << "AVIF animation wrapper decoder create failed, uri=" << uri;
    return false;
  }
  InfoCpp* info = decoder->info;
  if (info == nullptr || info->frameCount <= 1) {
    LOG(INFO) << "AVIF animation wrapper info missing, uri=" << uri;
    return false;
  }
  repetitionCount = info->repetitionCount;
  uint32_t width = info->width;
  uint32_t height = info->height;
  if (width == 0 || height == 0) {
    LOG(INFO) << "AVIF animation wrapper invalid dimensions, uri=" << uri;
    return false;
  }
  uint32_t stride = width * 4;
  outFrames.reserve(info->frameCount);
  for (int32_t i = 0; i < info->frameCount; i++) {
    AvifFrame frame;
    frame.width = width;
    frame.height = height;
    frame.stride = stride;
    frame.durationMs = 100;
    if (info->frameDurations != nullptr) {
      auto duration = info->frameDurations[i];
      frame.durationMs = static_cast<uint32_t>(std::max(1.0, duration * 1000.0));
    }
    frame.pixels.resize(static_cast<size_t>(stride) * height);
    auto res = nthFrame(
        decoder->address,
        static_cast<uint32_t>(i),
        frame.pixels.data(),
        width,
        height,
        stride,
        AVIF_RGB_FORMAT_BGRA);
    if (!(res == 0 || res == 1)) {
      LOG(INFO) << "AVIF animation wrapper nth frame failed, res=" << res
                << " frame=" << i << " uri=" << uri;
      outFrames.clear();
      return false;
    }
    outFrames.push_back(std::move(frame));
  }
  LOG(INFO) << "AVIF animation wrapper decode success, frames=" << outFrames.size()
            << " uri=" << uri;
  return !outFrames.empty();
}

void ImageComponentInstance::scheduleAvifAnimationDecode(
    std::shared_ptr<std::vector<uint8_t>> buffer,
    std::string const& uri) {
  if (!buffer || buffer->empty()) {
    return;
  }
  auto generation = ++m_avifDecodeGeneration;
  auto weakSelf = this->weak_from_this();
  LOG(INFO) << "AVIF animation decode scheduled, uri=" << uri
            << " generation=" << generation;
  std::thread([weakSelf, buffer, uri, generation]() {
    auto shared = weakSelf.lock();
    if (!shared) {
      return;
    }
    auto self = std::static_pointer_cast<ImageComponentInstance>(shared);
    LOG(INFO) << "AVIF animation decode started, uri=" << uri
              << " generation=" << generation;
    std::vector<AvifFrame> frames;
    int repetitionCount = AVIF_REPETITION_COUNT_UNKNOWN;
    if (!self->decodeAvifAnimationFrames(*buffer, frames, repetitionCount, uri)) {
      LOG(INFO) << "AVIF animation background decode failed, uri=" << uri;
      return;
    }
    auto rnInstance =
        std::dynamic_pointer_cast<RNInstanceInternal>(self->m_deps->rnInstance.lock());
    if (!rnInstance) {
      return;
    }
    auto taskExecutor = rnInstance->getTaskExecutor();
    if (!taskExecutor) {
      return;
    }
    auto applyFrames =
        [weakSelf, generation, frames = std::move(frames), repetitionCount, uri]() mutable {
          auto shared = weakSelf.lock();
          if (!shared) {
            return;
          }
          auto self = std::static_pointer_cast<ImageComponentInstance>(shared);
          if (generation != self->m_avifDecodeGeneration) {
            return;
          }
          if (!self->startAvifAnimation(std::move(frames), repetitionCount, uri)) {
            LOG(INFO) << "AVIF animation start failed, uri=" << uri;
          }
        };
    if (taskExecutor->isOnTaskThread(TaskThread::MAIN)) {
      applyFrames();
    } else {
      taskExecutor->runTask(TaskThread::MAIN, std::move(applyFrames));
    }
  }).detach();
}

bool ImageComponentInstance::startAvifAnimation(
    std::vector<AvifFrame>&& frames,
    int repetitionCount,
    std::string const& uri) {
  if (frames.size() <= 1) {
    return false;
  }
  stopAvifAnimation();
  m_avifAnimating = true;
  m_avifFrames = std::move(frames);
  m_avifFrameIndex = 0;
  m_avifLoopCount = 0;
  m_avifRepetitionCount = repetitionCount;
  m_avifAnimationUri = uri;
  m_pendingAvifRemoteUri.clear();
  LOG(INFO) << "AVIF animation start, frames=" << m_avifFrames.size()
            << " repeat=" << m_avifRepetitionCount
            << " uri=" << uri;
  if (!setAvifDrawableFromPixels(
          m_avifFrames[0].pixels,
          m_avifFrames[0].width,
          m_avifFrames[0].height,
          m_avifFrames[0].stride,
          uri)) {
    stopAvifAnimation();
    return false;
  }
  scheduleNextAvifFrame(m_avifFrames[0].durationMs);
  return true;
}

void ImageComponentInstance::scheduleNextAvifFrame(uint32_t delayMs) {
  if (!m_avifAnimating || m_avifFrames.empty()) {
    return;
  }
  auto rnInstance =
      std::dynamic_pointer_cast<RNInstanceInternal>(m_deps->rnInstance.lock());
  if (!rnInstance) {
    return;
  }
  auto taskExecutor = rnInstance->getTaskExecutor();
  if (!taskExecutor) {
    return;
  }
  auto generation = m_avifAnimationGeneration;
  auto weakSelf = this->weak_from_this();
  if (delayMs == 0) {
    delayMs = 16;
  }
  m_avifFrameTask = taskExecutor->runDelayedTask(
      TaskThread::MAIN,
      [weakSelf, generation]() {
        auto shared = weakSelf.lock();
        if (!shared) {
          return;
        }
        auto self = std::static_pointer_cast<ImageComponentInstance>(shared);
        self->advanceAvifAnimationFrame(generation);
      },
      delayMs);
}

void ImageComponentInstance::advanceAvifAnimationFrame(uint64_t generation) {
  if (!m_avifAnimating || m_avifFrames.empty()) {
    return;
  }
  if (generation != m_avifAnimationGeneration) {
    return;
  }
  auto nextIndex = (m_avifFrameIndex + 1) % m_avifFrames.size();
  if (nextIndex == 0 && m_avifRepetitionCount >= 0) {
    if (m_avifLoopCount >= m_avifRepetitionCount) {
      LOG(INFO) << "AVIF animation finished, uri=" << m_avifAnimationUri;
      stopAvifAnimation();
      return;
    }
    m_avifLoopCount++;
  }
  m_avifFrameIndex = nextIndex;
  const auto& frame = m_avifFrames[m_avifFrameIndex];
  setAvifDrawableFromPixels(frame.pixels, frame.width, frame.height, frame.stride, m_avifAnimationUri);
  scheduleNextAvifFrame(frame.durationMs);
}

bool ImageComponentInstance::trySetAvifSource(std::string const& uri, std::string const& prefix) {
  auto rnInstance = m_deps->rnInstance.lock();
  if (!rnInstance) {
    LOG(INFO) << "AVIF decode skipped, RNInstance missing";
    return false;
  }
  if (isRemoteHttpUrl(uri)) {
    if (m_pendingAvifRemoteUri != uri) {
      m_pendingAvifRemoteUri = uri;
      if (!scheduleAvifRemoteFallback(uri, prefix)) {
        m_pendingAvifRemoteUri.clear();
        return false;
      }
      onLoadStart();
      rnInstance->postMessageToArkTS(
        AVIF_PREFETCH_MESSAGE,
        folly::dynamic::object("uri", uri));
      LOG(INFO) << "AVIF prefetch requested: " << uri;
    }
    return true;
  }
  cancelAvifRemoteFallback();
  m_pendingAvifRemoteUri.clear();
  auto resourceManager = rnInstance ? rnInstance->getNativeResourceManager() : nullptr;
  auto buffer = loadAvifBufferFromUri(uri, prefix, resourceManager);
  if (buffer.empty()) {
    LOG(INFO) << "AVIF buffer empty, uri=" << uri;
    return false;
  }
  LOG(INFO) << "AVIF buffer size=" << buffer.size() << " uri=" << uri;
  if (isAvifImage(buffer.data(), static_cast<int>(buffer.size())) != 1) {
    LOG(INFO) << "AVIF isAvifImage=0, uri=" << uri;
    return false;
  }
  auto decodeWithLibavif = [&](std::vector<uint8_t>& outPixels,
                               uint32_t& outWidth,
                               uint32_t& outHeight,
                               uint32_t& outStride,
                               int& outFrameCount) -> bool {
    avifDecoder* decoder = avifDecoderCreate();
    if (decoder == nullptr) {
      LOG(INFO) << "AVIF decoder create failed, uri=" << uri;
      return false;
    }
    decoder->strictFlags = AVIF_STRICT_DISABLED;
    decoder->allowProgressive = AVIF_TRUE;
    decoder->allowIncremental = AVIF_TRUE;
    decoder->ignoreExif = AVIF_TRUE;
    decoder->ignoreXMP = AVIF_TRUE;
    auto res = avifDecoderSetIOMemory(decoder, buffer.data(), buffer.size());
    if (res != AVIF_RESULT_OK) {
      LOG(INFO) << "AVIF decoder set memory failed, res=" << res
                << " (" << avifResultToString(res) << ") uri=" << uri;
      avifDecoderDestroy(decoder);
      return false;
    }
    res = avifDecoderParse(decoder);
    if (res != AVIF_RESULT_OK || decoder->image == nullptr) {
      LOG(INFO) << "AVIF decoder parse failed, res=" << res
                << " (" << avifResultToString(res) << ")"
                << " diag=" << decoder->diag.error
                << " uri=" << uri;
      avifDecoderDestroy(decoder);
      return false;
    }
    outWidth = decoder->image->width;
    outHeight = decoder->image->height;
    outFrameCount = decoder->imageCount;
    res = avifDecoderNthImage(decoder, 0);
    if (res != AVIF_RESULT_OK) {
      LOG(INFO) << "AVIF decoder nth image failed, res=" << res << " uri=" << uri;
      avifDecoderDestroy(decoder);
      return false;
    }
    avifRGBImage rgb;
    avifRGBImageSetDefaults(&rgb, decoder->image);
    rgb.format = AVIF_RGB_FORMAT_BGRA;
    rgb.depth = 8;
    res = avifRGBImageAllocatePixels(&rgb);
    if (res != AVIF_RESULT_OK) {
      LOG(INFO) << "AVIF rgb allocate failed, res=" << res << " uri=" << uri;
      avifDecoderDestroy(decoder);
      return false;
    }
    res = avifImageYUVToRGB(decoder->image, &rgb);
    if (res != AVIF_RESULT_OK) {
      LOG(INFO) << "AVIF YUV->RGB failed, res=" << res << " uri=" << uri;
      avifRGBImageFreePixels(&rgb);
      avifDecoderDestroy(decoder);
      return false;
    }
    outStride = rgb.rowBytes;
    auto totalSize = static_cast<size_t>(rgb.rowBytes) * rgb.height;
    outPixels.assign(rgb.pixels, rgb.pixels + totalSize);
    avifRGBImageFreePixels(&rgb);
    avifDecoderDestroy(decoder);
    return true;
  };

  InfoCpp* info = getInfo(buffer.data(), static_cast<int>(buffer.size()));
  uint32_t width = 0;
  uint32_t height = 0;
  uint32_t stride = 0;
  int frameCount = 1;
  std::vector<uint8_t> pixels;
  bool decoded = false;
  bool shouldDecodeAnimation = false;
  if (info != nullptr) {
    width = info->width;
    height = info->height;
    frameCount = info->frameCount;
    if (frameCount > 1) {
      LOG(INFO) << "AVIF animation detected, frames=" << frameCount
                << " uri=" << uri;
      shouldDecodeAnimation = true;
    }
    if (width != 0 && height != 0) {
      LOG(INFO) << "AVIF dimensions width=" << width << " height=" << height;
      stride = width * 4;
      pixels.resize(static_cast<size_t>(stride) * height);
      decoded = decode(
          buffer.data(),
          static_cast<int>(buffer.size()),
          pixels.data(),
          width,
          height,
          stride,
          AVIF_RGB_FORMAT_BGRA,
          0);
    } else {
      LOG(INFO) << "AVIF invalid dimensions, width=" << width << " height=" << height;
    }
    encodedFree(info);
  }
  if (!decoded) {
    pixels.clear();
    LOG(INFO) << "AVIF fallback to libavif decoder, uri=" << uri;
    decoded = decodeWithLibavif(pixels, width, height, stride, frameCount);
    if (decoded && frameCount > 1) {
      LOG(INFO) << "AVIF animation detected, frames=" << frameCount
                << " (showing first frame only), uri=" << uri;
      shouldDecodeAnimation = true;
    }
  }
  if (!decoded || width == 0 || height == 0 || pixels.empty()) {
    LOG(INFO) << "AVIF decode failed, uri=" << uri;
    m_pendingAvifRemoteUri.clear();
    return false;
  }
  if (!setAvifDrawableFromPixels(pixels, width, height, stride, uri)) {
    return false;
  }
  cancelAvifRemoteFallback();
  m_pendingAvifRemoteUri.clear();
  if (shouldDecodeAnimation && frameCount > 1) {
    auto bufferPtr = std::make_shared<std::vector<uint8_t>>(std::move(buffer));
    scheduleAvifAnimationDecode(bufferPtr, uri);
  }
  return true;
}

void ImageComponentInstance::onImageSourceCacheUpdate() {
  if (m_state != nullptr) {
    LOG(INFO) << "Image cache update received, tag=" << this->getTag();
    setSources({m_state->getData().getImageSource()});
  }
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
  if (m_eventEmitter == nullptr) {
    return;
  }

  LOG(INFO) << "Image onComplete, tag=" << this->getTag()
            << " size=" << width << "x" << height
            << " uri=" << this->getLocalRootArkUINode().getUri();
  std::string uri = this->getLocalRootArkUINode().getUri();
  m_eventEmitter->dispatchEvent("load", [=](facebook::jsi::Runtime& runtime) {
    auto payload = facebook::jsi::Object(runtime);
    auto source = facebook::jsi::Object(runtime);
    source.setProperty(runtime, "width", width);
    source.setProperty(runtime, "height", height);
    source.setProperty(runtime, "uri", uri);
    payload.setProperty(runtime, "source", source);
    return payload;
  });
  m_eventEmitter->onLoadEnd();
}

void ImageComponentInstance::onError(int32_t errorCode) {
  if (m_eventEmitter == nullptr) {
    return;
  }

  LOG(INFO) << "Image onError, tag=" << this->getTag()
            << " code=" << errorCode
            << " uri=" << this->getLocalRootArkUINode().getUri();
  std::string errMsg = "error message: the image load failed, ";
  if (errorCode == 401) {
    errMsg =
        "error message: the image could not be obtained because the image path is invalid, ";
  } else if (errorCode == 103101) {
    errMsg = "error message: the image format is not supported, ";
  }

  errMsg += std::string("error code: ") + std::to_string(errorCode);
  m_eventEmitter->dispatchEvent(
      "error", [errMsg](facebook::jsi::Runtime& runtime) {
        auto payload = facebook::jsi::Object(runtime);
        payload.setProperty(runtime, "error", errMsg);
        return payload;
      });
  m_eventEmitter->onLoadEnd();
}

void ImageComponentInstance::onProgress(uint32_t loaded, uint32_t total) {
  if (m_eventEmitter == nullptr) {
    return;
  }

  m_eventEmitter->dispatchEvent(
    "progress", [=](facebook::jsi::Runtime& runtime) {
      auto payload = facebook::jsi::Object(runtime);
      payload.setProperty(runtime, "loaded", (int32_t)loaded);
      payload.setProperty(runtime, "total", (int32_t)total);
      return payload;
    });
}

void ImageComponentInstance::onLoadStart() {
  if (m_eventEmitter) {
    m_eventEmitter->onLoadStart();
  }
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

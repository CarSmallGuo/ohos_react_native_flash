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
#include <sstream>
#include <string_view>
#include "RNOH/ArkTSBridge.h"

namespace rnoh {

using namespace std::literals;
constexpr std::string_view ASSET_PREFIX = "asset://"sv;
constexpr std::string_view RAWFILE_PREFIX = "resource://RAWFILE/assets/";
constexpr std::string_view FILE_PREFIX = "file://";
constexpr std::string_view RESFILE_PREFIX = "file:///data/storage/el1/bundle/";
constexpr std::string_view RESFILE_PATH = "/resources/resfile/assets/";

ImageComponentInstance::ImageComponentInstance(Context context)
    : CppComponentInstance(std::move(context)),
      ArkTSMessageHub::Observer(m_deps->arkTSMessageHub),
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
bool endsWithIgnoreCase(const std::string& str, const std::string& suffix) {
  if (str.size() < suffix.size())
    return false;
  return std::equal(
      suffix.rbegin(), suffix.rend(), str.rbegin(), [](char a, char b) {
        return tolower(a) == tolower(b);
      });
}

bool isVideoUri(const std::string& uri) {
  // 定义需要检查的视频格式列表
  std::vector<std::string> videoFormats = {
      ".mp4",  ".mov",  ".avi", ".mpeg", ".mpg",  ".mkv", ".flv", ".wmv",
      ".m2ts", ".vob",  ".ts",  ".webm", ".m3u8", ".mpd", ".3gp", ".3g2",
      ".rm",   ".rmvb", ".f4v", ".mov",  ".avi",  ".mxf"};
  // 去掉?及其后参数部分
  std::string::size_type pos = uri.find('?');
  std::string cleanUri = (pos == std::string::npos) ? uri : uri.substr(0, pos);

  for (const auto& format : videoFormats) {
    if (endsWithIgnoreCase(cleanUri, format)) {
      return true;
    }
  }
  return false;
}

/**
 * 复现TypeScript中的getCacheKey逻辑：清洗URI，保留a-zA-Z0-9、空格、连字符，其他字符替换为空
 * @param uri 输入的视频路径（与TypeScript中getCacheKey的入参一致）
 * @return 清洗后的缓存Key
 */
std::string getCacheKey(const std::string& uri) {
  const std::string EMPTY_CACHE_KEY = "empty_cache_key";
  // 处理uri为空/未定义的情况（C++中无undefined，判断空字符串即可）
  if (uri.empty()) {
    // 对应TypeScript的console.warn，可根据业务替换为日志打印
    fprintf(stderr, "Cache key not provided, defaulting to empty cache key\n");
    return EMPTY_CACHE_KEY;
  }

  // 复现TypeScript的正则 /[^a-zA-Z0-9 -]/g：匹配非允许字符
  std::string cleanedKey;
  for (char c : uri) {
    // 允许的字符范围：a-z、A-Z、0-9、空格、连字符
    if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
        (c >= '0' && c <= '9') || c == ' ' || c == '-') {
      cleanedKey += c;
    }
    // 非允许字符直接丢弃（对应replace(reg, '')）
  }

  // 防止清洗后Key为空（兜底，与TypeScript逻辑对齐）
  return cleanedKey.empty() ? EMPTY_CACHE_KEY : cleanedKey;
}

/**
 * 改造后的视频路径转JPG缓存路径函数
 * @param input_url
 * 输入的视频路径（格式：file:///xxx/xxx.mp4，与原input_url一致）
 * @param cache_dir
 * 缓存目录路径（对应TypeScript中的this.cacheDir，如"/data/user/0/com.app/cache"）
 * @return
 * 最终的JPG缓存路径（格式：cache_dir/cleanedKey，无file://前缀，与TypeScript输出一致）
 */
std::string convert_video_path_to_jpg(
    const std::string& input_url,
    const std::string& cache_dir,
    std::string& suffix) {
  // 1. 验证输入合法性
  const std::string file_prefix = "file://";
  if (input_url.find(file_prefix) != 0) {
    fprintf(stderr, "Invalid input URL: must start with 'file://'\n");
    return "";
  }
  if (cache_dir.empty()) {
    fprintf(stderr, "Cache directory cannot be empty\n");
    return "";
  }
  // 2. 调用getCacheKey获取清洗后的缓存Key（复用TypeScript逻辑）
  std::string cleaned_key = getCacheKey(input_url);

  // 3. 拼接缓存路径：cache_dir + "/" + cleaned_key（与TypeScript的this.cacheDir
  // + '/' + cachedKey一致） 处理cache_dir末尾是否带"/"的兼容（避免重复或缺失）
  std::string final_path = file_prefix + cache_dir;
  if (final_path.back() != '/') {
    final_path += "/";
  }
  final_path += cleaned_key;

  if (final_path.size() < suffix.size() ||
      final_path.substr(final_path.size() - suffix.size()) != suffix) {
    final_path += suffix;
  }

  // 4. （可选）输出日志，便于调试
  fprintf(
      stdout,
      "Convert video path to JPG cache: %s -> %s\n",
      input_url.c_str(),
      final_path.c_str());

  return final_path;
}

void ImageComponentInstance::setSources(
    facebook::react::ImageSources const& sources) {
  // Defined layoutMetrics are necessary for determining the best source
  // for current container dimensions
  if (m_layoutMetrics == facebook::react::EmptyLayoutMetrics) {
    return;
  }

  auto newSource = m_deps->imageSourceResolver->resolveImageSource(
      *this, m_layoutMetrics, sources);

  auto imageSource = newSource.uri;
  if (imageSource.rfind(ASSET_PREFIX, 0) == 0) {
    std::string assetsPrefix = this->getAssetsPrefix();
    imageSource = assetsPrefix + imageSource.substr(ASSET_PREFIX.size());
  }

  if (!isVideoUri(imageSource)) {
    this->getLocalRootArkUINode().setSource(imageSource);
  } else {
    auto rnInstance = m_deps->rnInstance.lock();
    auto turboModule = rnInstance->getTurboModule("ImageLoader");
    auto arkTsTurboModule =
        std::dynamic_pointer_cast<rnoh::ArkTSTurboModule>(turboModule);
    imageSrcName = imageSource;
    arkTsTurboModule->callSync("fetchVideoImage", {imageSource});
  }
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

void ImageComponentInstance::onImageSourceCacheUpdate() {
  setSources({m_state->getData().getImageSource()});
}

void ImageComponentInstance::onStateChanged(SharedConcreteState const& state) {
  CppComponentInstance::onStateChanged(state);

  auto source = state->getData().getImageSource();
  imageSrcSourceName = source.uri;

  setSources({state->getData().getImageSource()});
  this->getLocalRootArkUINode().setBlur(state->getData().getBlurRadius());
}

void ImageComponentInstance::onMessageReceived(ArkTSMessage const& message) {
  auto uri = message.payload["uri"].asString();
  auto cacheDir = message.payload["cacheDir"].asString();
  auto suffix = message.payload["suffix"].asString();
  auto output = convert_video_path_to_jpg(imageSrcSourceName, cacheDir, suffix);

  if (message.name == "UPDATE_VIDEO_IMAGE" && isVideoUri(imageSrcName) &&
      output == uri) {
    this->getLocalRootArkUINode().setSource(uri);
  }
}

ImageNode& ImageComponentInstance::getLocalRootArkUINode() {
  return m_imageNode;
}

void ImageComponentInstance::onComplete(float width, float height) {
  auto uri = this->getLocalRootArkUINode().getUri();
  dispatchOrScheduleEvent(
      EventType::ON_LOAD, [=](facebook::jsi::Runtime& runtime) {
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

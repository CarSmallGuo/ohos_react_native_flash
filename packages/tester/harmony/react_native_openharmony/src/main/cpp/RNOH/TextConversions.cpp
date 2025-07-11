//
// Created on 2024/3/19.
//
// Node APIs are not fully supported. To solve the compilation error of the
// interface cannot be found, please include "napi/native_api.h".

#include "TextConversions.h"

#include "react/renderer/components/text/BaseTextShadowNode.cpp"
#include "react/renderer/components/text/RawTextShadowNode.h"
#include "react/renderer/components/text/TextShadowNode.h"
#include "react/renderer/components/view/conversions.h"
#include "react/renderer/core/LayoutableShadowNode.h"

using namespace rnoh;

int32_t TextConversions::getArkUIFontWeight(int32_t fontWeight) {
  int32_t data = ArkUI_FontWeight::ARKUI_FONT_WEIGHT_NORMAL;
  switch (fontWeight) {
    case (int)facebook::react::FontWeight::Weight100:
      data = ArkUI_FontWeight::ARKUI_FONT_WEIGHT_W100;
      break;
    case (int)facebook::react::FontWeight::Weight200:
      data = ArkUI_FontWeight::ARKUI_FONT_WEIGHT_W200;
      break;
    case (int)facebook::react::FontWeight::Weight300:
      data = ArkUI_FontWeight::ARKUI_FONT_WEIGHT_W300;
      break;
    case (int)facebook::react::FontWeight::Weight400:
      data = ArkUI_FontWeight::ARKUI_FONT_WEIGHT_W400;
      break;
    case (int)facebook::react::FontWeight::Weight500:
      data = ArkUI_FontWeight::ARKUI_FONT_WEIGHT_W500;
      break;
    case (int)facebook::react::FontWeight::Weight600:
      data = ArkUI_FontWeight::ARKUI_FONT_WEIGHT_W600;
      break;
    case (int)facebook::react::FontWeight::Weight700:
      data = ArkUI_FontWeight::ARKUI_FONT_WEIGHT_W700;
      break;
    case (int)facebook::react::FontWeight::Weight800:
      data = ArkUI_FontWeight::ARKUI_FONT_WEIGHT_W800;
      break;
    case (int)facebook::react::FontWeight::Weight900:
      data = ArkUI_FontWeight::ARKUI_FONT_WEIGHT_W900;
      break;
    default:
      data = ArkUI_FontWeight::ARKUI_FONT_WEIGHT_NORMAL;
  }
  return data;
}

int32_t TextConversions::getArkUITextCase(
    const facebook::react::TextTransform& textTransform) {
  int textCase = ArkUI_TextCase::ARKUI_TEXT_CASE_NORMAL;
  switch (textTransform) {
    case facebook::react::TextTransform::None:
      textCase = ArkUI_TextCase::ARKUI_TEXT_CASE_NORMAL;
      break;
    case facebook::react::TextTransform::Uppercase:
      textCase = ArkUI_TextCase::ARKUI_TEXT_CASE_UPPER;
      break;
    case facebook::react::TextTransform::Lowercase:
      textCase = ArkUI_TextCase::ARKUI_TEXT_CASE_LOWER;
      break;
    default:
      textCase = ArkUI_TextCase::ARKUI_TEXT_CASE_NORMAL;
      break;
  }
  return textCase;
}

int32_t TextConversions::getArkUIEllipsizeMode(
    const facebook::react::EllipsizeMode& ellipsizeMode) {
  int arkEllipsizeMode = -1;
  switch (ellipsizeMode) {
    case facebook::react::EllipsizeMode::Head:
      arkEllipsizeMode = ArkUI_EllipsisMode::ARKUI_ELLIPSIS_MODE_START;
      break;
    case facebook::react::EllipsizeMode::Tail:
      arkEllipsizeMode = ArkUI_EllipsisMode::ARKUI_ELLIPSIS_MODE_END;
      break;
    case facebook::react::EllipsizeMode::Middle:
      arkEllipsizeMode = ArkUI_EllipsisMode::ARKUI_ELLIPSIS_MODE_CENTER;
      break;
    default:
      arkEllipsizeMode = -1;
      break;
  }
  return arkEllipsizeMode;
}

std::pair<std::optional<float>, std::optional<float>> calcHorizontalPadding(
    const facebook::yoga::Style& yogaStyle,
    bool isRTL) {
  std::optional<float> left = std::nullopt;
  std::optional<float> right = std::nullopt;
  if (yogaStyle.padding(facebook::yoga::Edge::Left).isDefined()) {
    left = yogaStyle.padding(facebook::yoga::Edge::Left).value().unwrap();
  }
  if (yogaStyle.padding(facebook::yoga::Edge::Right).isDefined()) {
    right = yogaStyle.padding(facebook::yoga::Edge::Right).value().unwrap();
  }
  if (yogaStyle.padding(facebook::yoga::Edge::Start).isDefined()) {
    float paddingStart =
        yogaStyle.padding(facebook::yoga::Edge::Start).value().unwrap();
    isRTL ? (right = paddingStart) : (left = paddingStart);
  }
  if (yogaStyle.padding(facebook::yoga::Edge::End).isDefined()) {
    float paddingEnd =
        yogaStyle.padding(facebook::yoga::Edge::End).value().unwrap();
    isRTL ? (left = paddingEnd) : (right = paddingEnd);
  }
  if (yogaStyle.padding(facebook::yoga::Edge::Horizontal).isDefined()) {
    float paddingHorizontal =
        yogaStyle.padding(facebook::yoga::Edge::Horizontal).value().unwrap();
    left = paddingHorizontal;
    right = paddingHorizontal;
  }
  return std::make_pair(left, right);
};

std::pair<std::optional<float>, std::optional<float>> calcVerticalPadding(
    const facebook::yoga::Style& yogaStyle) {
  std::optional<float> top = std::nullopt;
  std::optional<float> bottom = std::nullopt;
  if (yogaStyle.padding(facebook::yoga::Edge::Vertical).isDefined()) {
    float paddingVertical =
        yogaStyle.padding(facebook::yoga::Edge::Vertical).value().unwrap();
    top = paddingVertical;
    bottom = paddingVertical;
  }
  if (yogaStyle.padding(facebook::yoga::Edge::Top).isDefined()) {
    top = yogaStyle.padding(facebook::yoga::Edge::Top).value().unwrap();
  }
  if (yogaStyle.padding(facebook::yoga::Edge::Bottom).isDefined()) {
    bottom = yogaStyle.padding(facebook::yoga::Edge::Bottom).value().unwrap();
  }
  return std::make_pair(top, bottom);
};

TextPaddingInfo TextConversions::getArkUIPadding(
    std::shared_ptr<const facebook::react::ParagraphProps> props) {
  TextPaddingInfo info;
  bool isRTL = false;
  if (facebook::react::optionalFloatFromYogaValue(
          props->yogaStyle.padding(facebook::yoga::Edge::All))
          .has_value()) {
    float padding = facebook::react::optionalFloatFromYogaValue(
                        props->yogaStyle.padding(facebook::yoga::Edge::All))
                        .value();
    info.top = info.right = info.bottom = info.left = padding;
  }
  std::pair<std::optional<float>, std::optional<float>> horizonPadding =
      calcHorizontalPadding(props->yogaStyle, isRTL);
  std::pair<std::optional<float>, std::optional<float>> verticalPadding =
      calcVerticalPadding(props->yogaStyle);
  info.left = horizonPadding.first.has_value() ? horizonPadding.first.value()
                                               : info.left;
  info.right = horizonPadding.second.has_value() ? horizonPadding.second.value()
                                                 : info.right;
  info.top = verticalPadding.first.has_value() ? verticalPadding.first.value()
                                               : info.top;
  info.bottom = verticalPadding.second.has_value()
      ? verticalPadding.second.value()
      : info.bottom;
  return info;
}

int32_t TextConversions::getArkUITextAlignment(
    const facebook::react::TextAlignment& textAlign) {
  int32_t align = ArkUI_TextAlignment::ARKUI_TEXT_ALIGNMENT_START;
  switch (textAlign) {
    case facebook::react::TextAlignment::Natural:
    case facebook::react::TextAlignment::Left:
      align = ArkUI_TextAlignment::ARKUI_TEXT_ALIGNMENT_START;
      break;
    case facebook::react::TextAlignment::Right:
      align = ArkUI_TextAlignment::ARKUI_TEXT_ALIGNMENT_END;
      break;
    case facebook::react::TextAlignment::Center:
      align = ArkUI_TextAlignment::ARKUI_TEXT_ALIGNMENT_CENTER;
      break;
    case facebook::react::TextAlignment::Justified:
      align = ArkUI_TextAlignment::ARKUI_TEXT_ALIGNMENT_JUSTIFY;
      break;
    default:
      break;
  }
  return align;
}

std::optional<float> TextConversions::getMinFontSize(
    std::shared_ptr<const facebook::react::ParagraphProps> props) {
  if (props->rawProps == nullptr ||
      props->rawProps.count("adjustsFontSizeToFit") == 0 ||
      props->rawProps.count("minimumFontScale") == 0) {
    return std::nullopt;
  }
  bool adjustsFontSizeToFit = props->rawProps["adjustsFontSizeToFit"].asBool();
  double minimumFontScale = props->rawProps["minimumFontScale"].asDouble();
  float fontSize = isnan(props->textAttributes.fontSize)
      ? DEFAULT_FONT_SIZE
      : (float)props->textAttributes.fontSize;
  if (fabs((float)minimumFontScale) < EPSILON_THRESHOLD ||
      fabs(fontSize) < EPSILON_THRESHOLD || !adjustsFontSizeToFit) {
    return std::nullopt;
  }
  return fontSize * minimumFontScale;
}

std::optional<float> TextConversions::getMaxFontSize(
    std::shared_ptr<const facebook::react::ParagraphProps> props) {
  float fontSize = isnan(props->textAttributes.fontSize)
      ? DEFAULT_FONT_SIZE
      : (float)props->textAttributes.fontSize;
  if (fabs(fontSize) < EPSILON_THRESHOLD) {
    return std::nullopt;
  }
  return fontSize;
}

ArkUI_Alignment TextConversions::getAlignment(
    const facebook::react::TextAlignment& alignHorizon,
    const std::string& alignVertical) {
  const static std::map<
      std::string,
      std::map<facebook::react::TextAlignment, ArkUI_Alignment>>
      convertMap{
          {"auto",
           std::map<facebook::react::TextAlignment, ArkUI_Alignment>{
               {facebook::react::TextAlignment::Natural,
                ArkUI_Alignment::ARKUI_ALIGNMENT_TOP_START},
               {facebook::react::TextAlignment::Left,
                ArkUI_Alignment::ARKUI_ALIGNMENT_TOP_START},
               {facebook::react::TextAlignment::Right,
                ArkUI_Alignment::ARKUI_ALIGNMENT_TOP_END},
               {facebook::react::TextAlignment::Center,
                ArkUI_Alignment::ARKUI_ALIGNMENT_TOP},
               {facebook::react::TextAlignment::Justified,
                ArkUI_Alignment::ARKUI_ALIGNMENT_TOP_START},
           }},
          {"top",
           std::map<facebook::react::TextAlignment, ArkUI_Alignment>{
               {facebook::react::TextAlignment::Natural,
                ArkUI_Alignment::ARKUI_ALIGNMENT_TOP_START},
               {facebook::react::TextAlignment::Left,
                ArkUI_Alignment::ARKUI_ALIGNMENT_TOP_START},
               {facebook::react::TextAlignment::Right,
                ArkUI_Alignment::ARKUI_ALIGNMENT_TOP_END},
               {facebook::react::TextAlignment::Center,
                ArkUI_Alignment::ARKUI_ALIGNMENT_TOP},
               {facebook::react::TextAlignment::Justified,
                ArkUI_Alignment::ARKUI_ALIGNMENT_TOP_START},
           }},
          {"center",
           std::map<facebook::react::TextAlignment, ArkUI_Alignment>{
               {facebook::react::TextAlignment::Natural,
                ArkUI_Alignment::ARKUI_ALIGNMENT_START},
               {facebook::react::TextAlignment::Left,
                ArkUI_Alignment::ARKUI_ALIGNMENT_START},
               {facebook::react::TextAlignment::Right,
                ArkUI_Alignment::ARKUI_ALIGNMENT_END},
               {facebook::react::TextAlignment::Center,
                ArkUI_Alignment::ARKUI_ALIGNMENT_CENTER},
               {facebook::react::TextAlignment::Justified,
                ArkUI_Alignment::ARKUI_ALIGNMENT_START},
           }},
          {"bottom",
           std::map<facebook::react::TextAlignment, ArkUI_Alignment>{
               {facebook::react::TextAlignment::Natural,
                ArkUI_Alignment::ARKUI_ALIGNMENT_BOTTOM_START},
               {facebook::react::TextAlignment::Left,
                ArkUI_Alignment::ARKUI_ALIGNMENT_BOTTOM_START},
               {facebook::react::TextAlignment::Right,
                ArkUI_Alignment::ARKUI_ALIGNMENT_BOTTOM_END},
               {facebook::react::TextAlignment::Center,
                ArkUI_Alignment::ARKUI_ALIGNMENT_BOTTOM},
               {facebook::react::TextAlignment::Justified,
                ArkUI_Alignment::ARKUI_ALIGNMENT_BOTTOM_START},
           }}};
  if (convertMap.find(alignVertical) == convertMap.end()) {
    return ArkUI_Alignment::ARKUI_ALIGNMENT_TOP_START;
  }
  return convertMap.at(alignVertical).at(alignHorizon);
}

ArkUI_WordBreak TextConversions::getArkUIWordBreakStrategy(
    facebook::react::TextBreakStrategy textBreakStrategy) {
  switch (textBreakStrategy) {
    case facebook::react::TextBreakStrategy::Simple:
      return ArkUI_WordBreak::ARKUI_WORD_BREAK_BREAK_ALL;
    case facebook::react::TextBreakStrategy::HighQuality:
    case facebook::react::TextBreakStrategy::Balanced:
      return ArkUI_WordBreak::ARKUI_WORD_BREAK_BREAK_WORD;
  }
}

bool TextConversions::getArkUITextDataDetectorEnable(
    folly::dynamic dataDetectorType) {
  return dataDetectorType == "all" || dataDetectorType == "phoneNumber" ||
      dataDetectorType == "link" || dataDetectorType == "email" ||
      dataDetectorType == "address";
}

std::optional<ArkUI_TextDataDetectorType>
TextConversions::getArkUITextDataDetectorTypes(
    folly::dynamic dataDetectorType) {
  if (dataDetectorType == "phoneNumber") {
    return ARKUI_TEXT_DATA_DETECTOR_TYPE_PHONE_NUMBER;
  } else if (dataDetectorType == "link") {
    return ARKUI_TEXT_DATA_DETECTOR_TYPE_URL;
  } else if (dataDetectorType == "email") {
    return ARKUI_TEXT_DATA_DETECTOR_TYPE_EMAIL;
  } else if (dataDetectorType == "address") {
    return ARKUI_TEXT_DATA_DETECTOR_TYPE_ADDRESS;
  } else {
    return std::nullopt;
  }
}

Fragments TextConversions::getAttributedStringFragments(
    const facebook::react::ShadowNode& shadowNode,
    const facebook::react::TextAttributes& baseTextAttributes,
    const facebook::react::ShadowNode& parentShadowNode) {
  facebook::react::SystraceSection s("getAttributedStringFragments");
  Fragments fragments;
  if (auto rawTextShadowNode =
          dynamic_cast<const facebook::react::RawTextShadowNode*>(
              &shadowNode)) {
    auto layoutableShadowNode =
        dynamic_cast<const facebook::react::LayoutableShadowNode*>(
            &parentShadowNode);
    fragments.emplace_back(Fragment{
        .string = rawTextShadowNode->getConcreteProps().text,
        .textAttributes = baseTextAttributes,
        .parentTag = parentShadowNode.getTag(),
        .parentSize = layoutableShadowNode != nullptr
            ? layoutableShadowNode->getLayoutMetrics().frame.size
            : facebook::react::EmptyLayoutMetrics.frame.size});
    return fragments;
  }

  if (auto textShadowNode =
          dynamic_cast<const facebook::react::TextShadowNode*>(&shadowNode)) {
    auto localTextAttributes = baseTextAttributes;
    localTextAttributes.apply(
        textShadowNode->getConcreteProps().textAttributes);
    for (const auto& childNode : textShadowNode->getChildren()) {
      auto childFragments = getAttributedStringFragments(
          *childNode, localTextAttributes, *textShadowNode);

      if (!childFragments.empty()) {
        fragments.insert(
            fragments.end(),
            std::make_move_iterator(childFragments.begin()),
            std::make_move_iterator(childFragments.end()));
      }
    }
    return fragments;
  }

  // Any *other* kind of ShadowNode
  auto layoutableShadowNode =
      dynamic_cast<const facebook::react::LayoutableShadowNode*>(&shadowNode);
  fragments.emplace_back(Fragment{
      .string =
          facebook::react::AttributedString::Fragment::AttachmentCharacter(),
      .textAttributes = baseTextAttributes,
      .parentTag = shadowNode.getTag(),
      .parentSize = layoutableShadowNode != nullptr
          ? layoutableShadowNode->getLayoutMetrics().frame.size
          : facebook::react::EmptyLayoutMetrics.frame.size});
  return fragments;
}

int32_t TextConversions::getOHDrawingTextAlign(
    const facebook::react::TextAlignment& textAlign) {
  int32_t align = OH_Drawing_TextAlign::TEXT_ALIGN_START;
  switch (textAlign) {
    case facebook::react::TextAlignment::Natural:
    case facebook::react::TextAlignment::Left:
      align = OH_Drawing_TextAlign::TEXT_ALIGN_START;
      break;
    case facebook::react::TextAlignment::Right:
      align = OH_Drawing_TextAlign::TEXT_ALIGN_END;
      break;
    case facebook::react::TextAlignment::Center:
      align = OH_Drawing_TextAlign::TEXT_ALIGN_CENTER;
      break;
    case facebook::react::TextAlignment::Justified:
      align = OH_Drawing_TextAlign::TEXT_ALIGN_JUSTIFY;
      break;
    default:
      break;
  }
  return align;
}

int32_t TextConversions::getOHDrawingTextDirection(
    const facebook::react::WritingDirection& writingDirection) {
  int32_t direction = OH_Drawing_TextDirection::TEXT_DIRECTION_LTR;
  switch (writingDirection) {
    case facebook::react::WritingDirection::Natural:
    case facebook::react::WritingDirection::LeftToRight:
      direction = OH_Drawing_TextDirection::TEXT_DIRECTION_LTR;
      break;
    case facebook::react::WritingDirection::RightToLeft:
      direction = OH_Drawing_TextDirection::TEXT_DIRECTION_RTL;
      break;
    default:
      break;
  }
  return direction;
}

OH_Drawing_EllipsisModal TextConversions::mapEllipsizeMode(
    facebook::react::EllipsizeMode ellipsizeMode) {
  switch (ellipsizeMode) {
    case facebook::react::EllipsizeMode::Head:
      return ELLIPSIS_MODAL_HEAD;
    case facebook::react::EllipsizeMode::Middle:
      return ELLIPSIS_MODAL_MIDDLE;
    case facebook::react::EllipsizeMode::Tail:
      return ELLIPSIS_MODAL_TAIL;
    default:
      return ELLIPSIS_MODAL_TAIL;
  }
}

OH_Drawing_FontWeight TextConversions::mapValueToFontWeight(int value) {
  switch (value) {
    case 100:
      return OH_Drawing_FontWeight::FONT_WEIGHT_100;
    case 200:
      return OH_Drawing_FontWeight::FONT_WEIGHT_200;
    case 300:
      return OH_Drawing_FontWeight::FONT_WEIGHT_300;
    case 400:
      return OH_Drawing_FontWeight::FONT_WEIGHT_400;
    case 500:
      return OH_Drawing_FontWeight::FONT_WEIGHT_500;
    case 600:
      return OH_Drawing_FontWeight::FONT_WEIGHT_600;
    case 700:
      return OH_Drawing_FontWeight::FONT_WEIGHT_700;
    case 800:
      return OH_Drawing_FontWeight::FONT_WEIGHT_800;
    case 900:
      return OH_Drawing_FontWeight::FONT_WEIGHT_900;
    default:
      return OH_Drawing_FontWeight::FONT_WEIGHT_400;
  }
}

std::string TextConversions::stringCapitalize(const std::string& strInput) {
  if (strInput.empty()) {
    return strInput;
  }

  std::string strRes;
  std::string split = " ";
  std::vector<std::string> subStringVector;
  subStringVector.clear();

  std::string strSrc = strInput + split;
  auto pos = strSrc.find(split);
  auto step = split.size();

  while (pos != std::string::npos) {
    std::string strTemp = strSrc.substr(0, pos);
    subStringVector.push_back(strTemp);

    strSrc = strSrc.substr(pos + step, strSrc.size());
    pos = strSrc.find(split);
  }

  for (auto subString : subStringVector) {
    if (std::isalpha(subString[0]) != 0) {
      std::transform(
          subString.begin(), subString.end(), subString.begin(), ::tolower);
      subString[0] = std::toupper(static_cast<unsigned char>(subString[0]));
    }
    if (!strRes.empty()) {
      strRes += split;
    }
    strRes += subString;
  }
  return strRes;
}

void TextConversions::textCaseTransform(
    std::string& textContent,
    facebook::react::TextTransform type) {
  switch (type) {
    case facebook::react::TextTransform::Uppercase: {
      transform(
          textContent.begin(),
          textContent.end(),
          textContent.begin(),
          ::toupper);
      break;
    }
    case facebook::react::TextTransform::Lowercase: {
      transform(
          textContent.begin(),
          textContent.end(),
          textContent.begin(),
          ::tolower);
      break;
    }
    case facebook::react::TextTransform::Capitalize: {
      textContent = stringCapitalize(textContent);
      break;
    }
    default:
      break;
  }
}

facebook::react::Float normalizeFontSize(facebook::react::Float fontSize) {
  if (fontSize > 0) {
    return fontSize;
  }
  // set fontSize to default for negative values(same as iOS)
  return 14;
}

double TextConversions::getOHDrawingFontSize(
    const facebook::react::TextAttributes& textAttributes,
    float pointScaleFactor) {
  if (!textAttributes.allowFontScaling) {
    return normalizeFontSize(textAttributes.fontSize) * pointScaleFactor;
  }
  if (!isnan(textAttributes.maxFontSizeMultiplier) &&
      textAttributes.maxFontSizeMultiplier >= 1) {
    return normalizeFontSize(textAttributes.fontSize) * pointScaleFactor *
        std::min(
               textAttributes.fontSizeMultiplier,
               textAttributes.maxFontSizeMultiplier);
  }
  return normalizeFontSize(textAttributes.fontSize) * pointScaleFactor *
      textAttributes.fontSizeMultiplier;
}

bool TextConversions::getOHDrawingHalfLeading(
    const facebook::react::TextAttributes& textAttributes) {
  return textAttributes.lineHeight > normalizeFontSize(textAttributes.fontSize);
}

double TextConversions::getOHDrawingFontHeight(
    const facebook::react::TextAttributes& textAttributes) {
  // fontSize * fontHeight = lineHeight, no direct ndk for setting
  // lineHeight so do it in this weird way
  return textAttributes.lineHeight / normalizeFontSize(textAttributes.fontSize);
}
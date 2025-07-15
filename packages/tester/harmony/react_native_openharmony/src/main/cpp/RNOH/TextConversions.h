//
// Created on 2024/3/19.
//
// Node APIs are not fully supported. To solve the compilation error of the
// interface cannot be found, please include "napi/native_api.h".

#ifndef HARMONY_TEXTCONVERSIONS_H
#define HARMONY_TEXTCONVERSIONS_H

#include <arkui/native_type.h>
#include <native_drawing/drawing_text_typography.h>
#include "react/renderer/attributedstring/AttributedString.h"
#include "react/renderer/attributedstring/primitives.h"
#include "react/renderer/components/text/ParagraphProps.h"
#include "react/renderer/core/ShadowNode.h"

namespace rnoh {
constexpr static float DEFAULT_FONT_SIZE = 14.0f;
constexpr static float EPSILON_THRESHOLD = 1e-6;

struct TextPaddingInfo {
  float top = 0.0;
  float bottom = 0.0;
  float left = 0.0;
  float right = 0.0;
};

// partial Fragment for better performance
class Fragment {
 public:
  std::string string;
  facebook::react::TextAttributes textAttributes;
  facebook::react::Tag parentTag;
};

using Fragments = std::vector<Fragment>;

// attachments' layout metrics are not ready yet
// terminate pre-measuring if attachment exists
class PreMeasureTerminated : public std::exception {};

class TextConversions {
 public:
  static int32_t getArkUIFontWeight(int32_t fontWeight);
  static int32_t getArkUITextCase(
      const facebook::react::TextTransform& textTransform);
  static int32_t getArkUIEllipsizeMode(
      const facebook::react::EllipsizeMode& ellipsizeMode);
  static int32_t getArkUITextAlignment(
      const facebook::react::TextAlignment& textAlign);
  static TextPaddingInfo getArkUIPadding(
      std::shared_ptr<const facebook::react::ParagraphProps> props);
  static std::optional<float> getMinFontSize(
      std::shared_ptr<const facebook::react::ParagraphProps> props);
  static std::optional<float> getMaxFontSize(
      std::shared_ptr<const facebook::react::ParagraphProps> props);
  static ArkUI_Alignment getAlignment(
      const facebook::react::TextAlignment& alignHorizon,
      const std::string& alignVertical);
  static ArkUI_WordBreak getArkUIWordBreakStrategy(
      facebook::react::TextBreakStrategy textBreakStrategy);
  static bool getArkUITextDataDetectorEnable(folly::dynamic dataDetectorType);
  static std::optional<ArkUI_TextDataDetectorType>
  getArkUITextDataDetectorTypes(folly::dynamic dataDetectorType);
  static void getAttributedStringFragments(
      const facebook::react::ShadowNode& shadowNode,
      const facebook::react::TextAttributes& baseTextAttributes,
      const facebook::react::ShadowNode& parentShadowNode,
      Fragments& outFragments);
  static int32_t getOHDrawingTextAlign(
      const facebook::react::TextAlignment& textAlign);
  static int32_t getOHDrawingTextDirection(
      const facebook::react::WritingDirection& writingDirection);
  static OH_Drawing_EllipsisModal mapEllipsizeMode(
      facebook::react::EllipsizeMode ellipsizeMode);
  static OH_Drawing_FontWeight mapValueToFontWeight(int value);
  static std::string stringCapitalize(const std::string& strInput);
  static void textCaseTransform(
      std::string& textContent,
      facebook::react::TextTransform type);
  static double getOHDrawingFontSize(
      const facebook::react::TextAttributes& textAttributes,
      float pointScaleFactor);
  static bool getOHDrawingHalfLeading(
      const facebook::react::TextAttributes& textAttributes);
  static double getOHDrawingFontHeight(
      const facebook::react::TextAttributes& textAttributes);
};
} // namespace rnoh
#endif // HARMONY_TEXTCONVERSIONS_H

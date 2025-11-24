/**
 * Copyright (c) 2024 Huawei Technologies Co., Ltd.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE-MIT file in the root directory of this source tree.
 */

#pragma once
#include <react/renderer/components/text/ParagraphProps.h>
#include <react/renderer/components/text/ParagraphState.h>
#include <react/renderer/components/view/YogaStylableProps.h>
#include <react/renderer/components/view/conversions.h>
#include <react/renderer/core/ConcreteState.h>
#include <react/renderer/core/LayoutPrimitives.h>

#include <memory>
#include <string>
#include <utility>
#include <vector>
#include "RNOH/ShadowViewRegistry.h"
#include "RNOHCorePackage/ComponentBinders/ViewComponentNapiBinder.h"

namespace rnoh {

class TextComponentNapiBinder : public ViewComponentNapiBinder {
 public:
  TextComponentNapiBinder(ShadowViewRegistry::Shared shadowViewRegistry)
      : m_shadowViewRegistry(std::move(shadowViewRegistry)) {}

  napi_value createProps(
      napi_env env,
      facebook::react::ShadowView const shadowView) override {
    napi_value napiViewProps =
        ViewComponentNapiBinder::createProps(env, shadowView);
    auto state = std::dynamic_pointer_cast<
        const facebook::react::ConcreteState<facebook::react::ParagraphState>>(
        shadowView.state);
    if (state == nullptr) {
      return napiViewProps;
    }

    ArkJS arkJs(env);
    auto propsObjBuilder = arkJs.getObjectBuilder(napiViewProps);

    if (auto props =
            std::dynamic_pointer_cast<facebook::react::ParagraphProps const>(
                shadowView.props);
        props != nullptr) {
      addParagraphProps(propsObjBuilder, *props);
    }

    propsObjBuilder.addProperty(
        "padding", getParagraphPaddingProps(shadowView));

    auto data = state->getData();
    auto const fragments = data.attributedString.getFragments();
    auto fragmentsPayload = std::vector<napi_value>(fragments.size());
    std::transform(
        std::cbegin(fragments),
        std::end(fragments),
        std::begin(fragmentsPayload),
        [&arkJs, &shadowView, shadowViewRegistry = m_shadowViewRegistry](
            facebook::react::AttributedString::Fragment const& fragment) {
          return buildFragment(arkJs, shadowView, shadowViewRegistry, fragment);
        });

    auto fragmentsArray = arkJs.createArray(fragmentsPayload);
    propsObjBuilder.addProperty("fragments", fragmentsArray);

    return propsObjBuilder.build();
  };

 private:
  ShadowViewRegistry::Shared m_shadowViewRegistry;

  static napi_value buildFragment(
      ArkJS arkJs,
      facebook::react::ShadowView const& shadowView,
      ShadowViewRegistry::Shared const& shadowViewRegistry,
      facebook::react::AttributedString::Fragment const& fragment) {
    auto fragmentObjBuilder = arkJs.createObjectBuilder();
    auto const& textAttributes = fragment.textAttributes;

    if (textAttributes.textTransform.has_value()) {
      fragmentObjBuilder.addProperty(
          "textTransform",
          textTransformToString(*textAttributes.textTransform));
    }
    auto textShadowPropsBuilder = arkJs.createObjectBuilder();
    textShadowPropsBuilder
        .addProperty("textShadowColor", textAttributes.textShadowColor)
        .addProperty(
            "textShadowOffset",
            arkJs.createObjectBuilder()
                .addProperty("width", textAttributes.textShadowOffset->width)
                .addProperty("height", textAttributes.textShadowOffset->height)
                .build())
        .addProperty("textShadowRadius", textAttributes.textShadowRadius);
    fragmentObjBuilder.addProperty(
        "textShadowProps", textShadowPropsBuilder.build());

    fragmentObjBuilder.addProperty("text", fragment.string)
        .addProperty("fontColor", textAttributes.foregroundColor)
        .addProperty("fontFamily", textAttributes.fontFamily)
        .addProperty("lineHeight", textAttributes.lineHeight)
        .addProperty("backgroundColor", textAttributes.backgroundColor)
        .addProperty("fontSize", textAttributes.fontSize)
        .addProperty("textDecorationColor", textAttributes.textDecorationColor)
        .addProperty("letterSpacing", textAttributes.letterSpacing);
    auto fontWeight = textAttributes.fontWeight;
    if (fontWeight.has_value()) {
      fragmentObjBuilder.addProperty(
          "fontWeight", static_cast<int>(*fontWeight));
    }

    fragmentObjBuilder.addProperty(
        "fontStyle",
        textAttributes.fontStyle == facebook::react::FontStyle::Italic
            ? "italic"
            : "normal");
    auto textDecorationLine = textAttributes.textDecorationLineType;
    if (textDecorationLine.has_value()) {
      fragmentObjBuilder.addProperty(
          "textDecorationLine", static_cast<int>(*textDecorationLine));
    }
    auto fragmentShadowView = fragment.parentShadowView;
    auto shouldAddFragmentToShadowViewRegistry =
        fragmentShadowView.tag != 0 && fragmentShadowView.tag != shadowView.tag;
    if (fragment.isAttachment() || shouldAddFragmentToShadowViewRegistry) {
      fragmentObjBuilder.addProperty(
          "parentShadowView",
          arkJs.createObjectBuilder()
              .addProperty("tag", fragmentShadowView.tag)
              .addProperty(
                  "layoutMetrics",
                  arkJs.createObjectBuilder()
                      .addProperty(
                          "frame",
                          arkJs.createObjectBuilder()
                              .addProperty(
                                  "size",
                                  arkJs.createObjectBuilder()
                                      .addProperty(
                                          "width",
                                          fragmentShadowView.layoutMetrics.frame
                                              .size.width)
                                      .addProperty(
                                          "height",
                                          fragmentShadowView.layoutMetrics.frame
                                              .size.height)
                                      .build())
                              .build())
                      .build())
              .build());
    }
    if (shouldAddFragmentToShadowViewRegistry) {
      shadowViewRegistry->setShadowView(
          fragmentShadowView.tag, fragmentShadowView);
    }

    return fragmentObjBuilder.build();
  }

  static void addParagraphProps(
      RNOHNapiObjectBuilder& propsObjBuilder,
      facebook::react::ParagraphProps const& props) {
    auto textAlign = props.textAttributes.alignment;
    if (textAlign.has_value()) {
      propsObjBuilder.addProperty(
          "textAlign", textAlignmentToString(*textAlign));
    }

    propsObjBuilder
        .addProperty(
            "maximumNumberOfLines",
            props.paragraphAttributes.maximumNumberOfLines)
        .addProperty(
            "ellipsizeMode",
            static_cast<int>(props.paragraphAttributes.ellipsizeMode));

    auto rawProps = props.rawProps;

    std::string textAlignVertical = "auto";
    if (rawProps.count("textAlignVertical") > 0) {
      textAlignVertical = rawProps["textAlignVertical"].asString();
    }

    auto selectable = false;
    if (rawProps.count("selectable") > 0) {
      selectable = rawProps["selectable"].asBool();
    }

    auto disabled = false;
    if (rawProps.count("disabled") > 0) {
      disabled = rawProps["disabled"].asBool();
    }

    propsObjBuilder.addProperty("textAlignVertical", textAlignVertical)
        .addProperty("selectable", selectable)
        .addProperty("disabled", disabled);
  }

  static std::string textAlignmentToString(
      facebook::react::TextAlignment alignment) {
    switch (alignment) {
      case facebook::react::TextAlignment::Natural:
        return "natural";
      case facebook::react::TextAlignment::Left:
        return "left";
      case facebook::react::TextAlignment::Right:
        return "right";
      case facebook::react::TextAlignment::Center:
        return "center";
      case facebook::react::TextAlignment::Justified:
        return "justified";
    }
  };

  static std::string textTransformToString(
      facebook::react::TextTransform textTransform) {
    switch (textTransform) {
      case facebook::react::TextTransform::Uppercase:
        return "uppercase";
      case facebook::react::TextTransform::Lowercase:
        return "lowercase";
      case facebook::react::TextTransform::Capitalize:
        return "capitalize";
      default:
        return "none";
    }
  };

  static void setHorizontalPadding(
      YGStyle::Edges const& yogaPadding,
      bool isRTL,
      float& left,
      float& right) {
    if (facebook::react::optionalFloatFromYogaValue(yogaPadding[YGEdgeLeft])
            .has_value()) {
      left =
          *facebook::react::optionalFloatFromYogaValue(yogaPadding[YGEdgeLeft]);
    }
    if (facebook::react::optionalFloatFromYogaValue(yogaPadding[YGEdgeRight])
            .has_value()) {
      right = *facebook::react::optionalFloatFromYogaValue(
          yogaPadding[YGEdgeRight]);
    }
    if (facebook::react::optionalFloatFromYogaValue(yogaPadding[YGEdgeStart])
            .has_value()) {
      float paddingStart = *facebook::react::optionalFloatFromYogaValue(
          yogaPadding[YGEdgeStart]);
      isRTL ? (right = paddingStart) : (left = paddingStart);
    }
    if (facebook::react::optionalFloatFromYogaValue(yogaPadding[YGEdgeEnd])
            .has_value()) {
      float paddingEnd =
          *facebook::react::optionalFloatFromYogaValue(yogaPadding[YGEdgeEnd]);
      isRTL ? (left = paddingEnd) : (right = paddingEnd);
    }
    if (facebook::react::optionalFloatFromYogaValue(
            yogaPadding[YGEdgeHorizontal])
            .has_value()) {
      float paddingHorizontal = *facebook::react::optionalFloatFromYogaValue(
          yogaPadding[YGEdgeHorizontal]);
      left = right = paddingHorizontal;
    }
  };

  static void setVerticalPadding(
      YGStyle::Edges const& yogaPadding,
      float& top,
      float& bottom) {
    if (facebook::react::optionalFloatFromYogaValue(yogaPadding[YGEdgeTop])
            .has_value()) {
      top =
          *facebook::react::optionalFloatFromYogaValue(yogaPadding[YGEdgeTop]);
    }
    if (facebook::react::optionalFloatFromYogaValue(yogaPadding[YGEdgeBottom])
            .has_value()) {
      bottom = *facebook::react::optionalFloatFromYogaValue(
          yogaPadding[YGEdgeBottom]);
    }
    if (facebook::react::optionalFloatFromYogaValue(yogaPadding[YGEdgeVertical])
            .has_value()) {
      float paddingVertical = *facebook::react::optionalFloatFromYogaValue(
          yogaPadding[YGEdgeVertical]);
      top = bottom = paddingVertical;
    }
  };

  /*
    top: number,
    right: number,
    bottom: number,
    left: number
  */
  static folly::dynamic getParagraphPaddingProps(
      facebook::react::ShadowView const& shadowView) {
    float top = 0;
    float right = 0;
    float bottom = 0;
    float left = 0;
    auto isRTL = bool{
        shadowView.layoutMetrics.layoutDirection ==
        facebook::react::LayoutDirection::RightToLeft};
    if (auto props =
            std::dynamic_pointer_cast<const facebook::react::ParagraphProps>(
                shadowView.props);
        props != nullptr) {
      auto yogaPadding = props->yogaStyle.padding();
      if (facebook::react::optionalFloatFromYogaValue(yogaPadding[YGEdgeAll])
              .has_value()) {
        float padding = *facebook::react::optionalFloatFromYogaValue(
            yogaPadding[YGEdgeAll]);
        top = right = bottom = left = padding;
      }
      setHorizontalPadding(yogaPadding, isRTL, left, right);
      setVerticalPadding(yogaPadding, top, bottom);
    }
    return folly::dynamic::object("top", top)("right", right)("bottom", bottom)(
        "left", left);
  }
};

} // namespace rnoh

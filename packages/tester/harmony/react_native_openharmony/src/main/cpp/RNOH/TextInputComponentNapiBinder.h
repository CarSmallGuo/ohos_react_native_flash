#pragma once
#include "RNOHCorePackage/ComponentBinders/ViewComponentNapiBinder.h"
#include <react/renderer/components/text/ParagraphState.h>
#include <react/renderer/components/text/ParagraphProps.h>
#include <react/renderer/core/ConcreteState.h>
#include <react/renderer/components/textinput/TextInputProps.h>
#include <react/renderer/components/textinput/TextInputState.h>

#include "RNOHCorePackage/ComponentBinders/ViewComponentNapiBinder.h"
#include <react/renderer/components/text/ParagraphState.h>
#include <react/renderer/components/text/ParagraphProps.h>
#include <react/renderer/core/ConcreteState.h>
#include <react/renderer/components/view/YogaStylableProps.h>
#include <react/renderer/components/view/conversions.h>
#include <react/renderer/core/LayoutPrimitives.h>


namespace rnoh {

class TextInputComponentNapiBinder : public ViewComponentNapiBinder {
  public:
    napi_value createProps(napi_env env, facebook::react::ShadowView const shadowView) override {
        napi_value napiViewProps = ViewComponentNapiBinder::createProps(env, shadowView);
        if (auto props = std::dynamic_pointer_cast<const facebook::react::TextInputProps>(shadowView.props)) {
            auto textAlign = props->textAttributes.alignment;
            std::string alignment = "";
            if (textAlign.has_value()) {
                alignment = textAlignmentToString(textAlign.value());
            }
            LOG(INFO) << "[MYLOG] whats autofocus: " << props->autoFocus;
            return ArkJS(env)
                .getObjectBuilder(napiViewProps)
                .addProperty("text", "TEST...")
                .addProperty("fontColor", props->textAttributes.foregroundColor)
                .addProperty("fontSize", props->textAttributes.fontSize)
                .addProperty("multiline", props->traits.multiline)
                .addProperty("placeholder", props->placeholder)
                .addProperty("placeholderTextColor", props->placeholderTextColor)
                .addProperty("editable", props->traits.editable)
                .addProperty("caretHidden", props->traits.caretHidden)
                .addProperty("secureTextEntry", props->traits.secureTextEntry)
                .addProperty("selectionColor", props->selectionColor)
                .addProperty("returnKeyType", returnKeyTypeToString(props->traits.returnKeyType))
                .addProperty("textAlign", alignment)
                .addProperty("autoFocus", props->autoFocus)
                .build();
        }
        return napiViewProps;
    };
    
  napi_value createState(
      napi_env env,
      facebook::react::ShadowView const shadowView) {
        napi_value napiState = ViewComponentNapiBinder::createState(env, shadowView);
        LOG(INFO) << "[MYLOG] setting new state here...";
        if (auto state = std::dynamic_pointer_cast<const facebook::react::ConcreteState<facebook::react::TextInputState>>(shadowView.state)) {
            auto data = state->getData();
            ArkJS arkJs(env);
            auto propsObjBuilder = arkJs.getObjectBuilder(napiState);
            auto fragmentsPayload = std::vector<napi_value>();
            auto fragments = data.attributedStringBox.getValue().getFragments();

            for (auto fragment : fragments) {
                auto fragmentObjBuilder = arkJs.createObjectBuilder();
                auto textAttributes = fragment.textAttributes;

                if (textAttributes.textTransform.has_value()) {
                    fragmentObjBuilder.addProperty("textTransform", textTransformToString(textAttributes.textTransform.value()));
                }
                auto textShadowPropsBuilder = ArkJS(env).createObjectBuilder();
                textShadowPropsBuilder
                    .addProperty("textShadowColor", textAttributes.textShadowColor)
                    .addProperty("textShadowOffset", ArkJS(env).createObjectBuilder().addProperty("width", textAttributes.textShadowOffset->width).addProperty("height", textAttributes.textShadowOffset->height).build())
                    .addProperty("textShadowRadius", textAttributes.textShadowRadius);
                fragmentObjBuilder.addProperty("textShadowProps", textShadowPropsBuilder.build());

                fragmentObjBuilder
                    .addProperty("text", fragment.string)
                    .addProperty("fontColor", textAttributes.foregroundColor)
                    .addProperty("lineHeight", textAttributes.lineHeight)
                    .addProperty("backgroundColor", textAttributes.backgroundColor)
                    .addProperty("fontSize", textAttributes.fontSize)
                    .addProperty("textDecorationColor", textAttributes.textDecorationColor)
                    .addProperty("letterSpacing", textAttributes.letterSpacing);
                LOG(INFO) << "[MYLOG] FONT SIZE: " << textAttributes.fontSize;
                auto fontWeight = textAttributes.fontWeight;
                if (fontWeight.has_value()) {
                    fragmentObjBuilder.addProperty("fontWeight", static_cast<int>(fontWeight.value()));
                }
                auto textAlign = textAttributes.alignment;
                if (textAttributes.fontStyle == facebook::react::FontStyle::Italic) {
                    fragmentObjBuilder.addProperty("fontStyle", "italic");
                } else {
                    fragmentObjBuilder.addProperty("fontStyle", "normal");
                }
                auto textDecorationLine = textAttributes.textDecorationLineType;
                if (textDecorationLine.has_value()) {
                    fragmentObjBuilder.addProperty("textDecorationLine", static_cast<int>(textDecorationLine.value()));
                }
//                if (fragment.isAttachment())
//                    fragmentObjBuilder.addProperty("parentShadowView", arkJs.createObjectBuilder()
//                                                                           .addProperty("tag", fragment.parentShadowView.tag)
//                                                                           .addProperty("layoutMetrics", arkJs.createObjectBuilder()
//                                                                                                             .addProperty("frame", arkJs.createObjectBuilder()
//                                                                                                                                       .addProperty("size", arkJs.createObjectBuilder()
//                                                                                                                                                                .addProperty("width", fragment.parentShadowView.layoutMetrics.frame.size.width)
//                                                                                                                                                                .addProperty("height", fragment.parentShadowView.layoutMetrics.frame.size.height)
//                                                                                                                                                                .build())
//                                                                                                                                       .build())
//                                                                                                             .build())
//                                                                           .build());
                fragmentsPayload.push_back(fragmentObjBuilder.build());
            }
            auto fragmentsArray = arkJs.createArray(fragmentsPayload);
            propsObjBuilder.addProperty("fragments", fragmentsArray);
            return propsObjBuilder.build();
        }
        return napiState;
  };    

  private:
    std::string returnKeyTypeToString(facebook::react::ReturnKeyType returnKeyType) {
        switch (returnKeyType) {
        case facebook::react::ReturnKeyType::Done:
            return "done";
        case facebook::react::ReturnKeyType::Go:
            return "go";
        case facebook::react::ReturnKeyType::Next:
            return "next";
        case facebook::react::ReturnKeyType::Search:
            return "search";
        case facebook::react::ReturnKeyType::Send:
            return "send";
        default:
            return "default";
        }
    };

    std::string textAlignmentToString(facebook::react::TextAlignment alignment) {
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
    
    /*
      top: number,
      right: number,
      bottom: number,
      left: number
    */
    folly::dynamic getParagraphPaddingProps(facebook::react::ShadowView const shadowView) {
    }    

    std::string textTransformToString(facebook::react::TextTransform textTransform) {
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
};

} // namespace rnoh

/**
 * Copyright (c) 2024 Huawei Technologies Co., Ltd.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE-MIT file in the root directory of this source tree.
 */

 #pragma once

#include <string>
#include "third-party/rn/ReactCommon/react/renderer/components/text/ParagraphShadowNode.h"
#include "third-party/rn/ReactCommon/react/renderer/components/text/TextShadowNode.h"
#include "third-party/rn/ReactCommon/react/renderer/components/text/RawTextShadowNode.h"
#include "third-party/rn/ReactCommon/react/renderer/components/image/ImageShadowNode.h"
#include "third-party/rn/ReactCommon/react/renderer/components/scrollView/ScrollViewShadowNode.h"
#include "third-party/rn/ReactCommon/react/renderer/components/View/ViewShadowNode.h"
#include "third-party/rn/ReactCommon/react/renderer/components/root/RootShadowNode.h"
#include "patches/react_native_core/react/renderer/components/textinput/TextInputShadowNode.h"
#include "patches/react_native_core/react/renderer/components/rncore/ShadowNodes.h"

namespace rnoh {

const std::unordered_set<facebook::react::ComponentHandle> parallelComponentHandles = {
    facebook::react::ParagraphShadowNode::Handle(),
    facebook::react::ImageShadowNode::Handle(),
    facebook::react::ScrollViewShadowNode::Handle(),
    facebook::react::ViewShadowNode::Handle(),
    facebook::react::TextShadowNode::Handle(),
    facebook::react::TextInputShadowNode::Handle(),
    facebook::react::RawTextShadowNode::Handle(),
    facebook::react::RootShadowNode::Handle(),
    facebook::react::SwitchShadowNode::Handle(),
    facebook::react::PullToRefreshViewShadowNode::Handle(),
    facebook::react::ActivityIndicatorViewShadowNode::Handle(),
};

class ComponentNameManager {
public:
    static ComponentNameManager& getInstance();

    void addComponentName(const std::string& componentName);
    bool hasComponentName(const std::string& componentName) const;

private:
    ComponentNameManager() = default;
    ~ComponentNameManager() = default;

    ComponentNameManager(const ComponentNameManager&) = delete;
    ComponentNameManager& operator=(const ComponentNameManager&) = delete;

    std::unordered_set<std::string> parallelComponentNames = {}; 
};

} // namespace rnoh
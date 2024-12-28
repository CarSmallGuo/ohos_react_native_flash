/**
 * Copyright (c) 2024 Huawei Technologies Co., Ltd.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE-MIT file in the root directory of this source tree.
 */

#include "TransformAnimatedNode.h"

namespace rnoh {

using namespace facebook;

using Transform = react::Transform;

const std::unordered_map<std::string, Transform_Operation> TRANSFORM_TYPE_BY_NAME = {
    {"translateX", TRANSLATE_X},
    {"translateY", TRANSLATE_Y},
    {"scale", SCALE},
    {"scaleX", SCALE_X},
    {"scaleY", SCALE_Y},
    {"rotate", ROTATE},
    {"rotateX", ROTATE_X},
    {"rotateY", ROTATE_Y},
    {"rotateZ", ROTATE_Z},
    {"perspective", PERSPECTIVE}
};

static Transform applyTransformOperation(
    Transform const& transform,
    Transform_Operation const& property,
    double value) {
  Transform operation;
  switch(property) {
    case rnoh::Transform_Operation::TRANSLATE_X:
       operation = Transform::Translate(value, 0, 0);
       break; 
    case rnoh::Transform_Operation::TRANSLATE_Y:
       operation = Transform::Translate(0, value, 0);
       break; 
    case rnoh::Transform_Operation::SCALE:
       operation = Transform::Scale(value, value, 1);
       break;
    case rnoh::Transform_Operation::SCALE_X:
       operation = Transform::Scale(value, 1, 1);
       break; 
    case rnoh::Transform_Operation::SCALE_Y:
       operation = Transform::Scale(1, value, 1);
       break; 
    case rnoh::Transform_Operation::ROTATE:
       operation = Transform::Rotate(0, 0, value);
       break; 
    case rnoh::Transform_Operation::ROTATE_X:
       operation = Transform::Rotate(value, 0, 0);
       break; 
    case rnoh::Transform_Operation::ROTATE_Y:
       operation = Transform::Rotate(0, value, 0);
       break; 
    case rnoh::Transform_Operation::ROTATE_Z:
       operation = Transform::Rotate(0, 0, value);
       break; 
    case rnoh::Transform_Operation::PERSPECTIVE:
       operation = Transform::Perspective(value);
       break;
    default:    
       throw std::runtime_error(
        "Unsupported animated transform property"); 
  }
  return transform * operation;
}

static folly::dynamic transformToDynamic(Transform const& transform) {
  auto const& matrix = transform.matrix;
  return folly::dynamic::array(
      matrix[0],
      matrix[1],
      matrix[2],
      matrix[3],
      matrix[4],
      matrix[5],
      matrix[6],
      matrix[7],
      matrix[8],
      matrix[9],
      matrix[10],
      matrix[11],
      matrix[12],
      matrix[13],
      matrix[14],
      matrix[15]);
}

TransformAnimatedNode::TransformAnimatedNode(
    folly::dynamic const& config,
    AnimatedNodesManager& nodesManager)
    : m_nodesManager(nodesManager) {
  auto transforms = config["transforms"];
  for (auto transformConfig : transforms) {
    std::string property = transformConfig["property"].getString();
    std::string type = transformConfig["type"].getString();
    if (type == "animated") {
      m_transforms.push_back(AnimatedTransformConfig{
          .property = TRANSFORM_TYPE_BY_NAME.at(property),
          .nodeTag =
              static_cast<NodeTag>(transformConfig["nodeTag"].getDouble())});
    } else {
      m_transforms.push_back(StaticTransformConfig{
          .property = TRANSFORM_TYPE_BY_NAME.at(property),
          .value = transformConfig["value"].getDouble()});
    }
  }
}

folly::dynamic TransformAnimatedNode::getTransform() const {
  Transform transform;
  for (auto config : m_transforms) {
    double value;
    Transform_Operation property;
    if (std::holds_alternative<StaticTransformConfig>(config)) {
      auto staticConfig = std::get<StaticTransformConfig>(config);
      value = staticConfig.value;
      property = staticConfig.property;
    } else {
      auto animatedConfig = std::get<AnimatedTransformConfig>(config);
      auto& node = m_nodesManager.getValueNodeByTag(animatedConfig.nodeTag);
      value = node.getOutputAsDouble();
      property = animatedConfig.property;
      float scaleRatioDPI;
      scaleRatioDPI = m_nodesManager.getScaleRatioDPI(property);
      if(scaleRatioDPI) {
        node.setFrameRate(scaleRatioDPI);        
      }
    }
        
    transform = applyTransformOperation(transform, property, value);
  }
  return folly::dynamic::array(
      folly::dynamic::object("matrix", transformToDynamic(transform)));
}

} // namespace rnoh
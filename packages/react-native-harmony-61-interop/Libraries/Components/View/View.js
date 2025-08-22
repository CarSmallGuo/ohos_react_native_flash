/**
 * Copyright (c) 2025 Huawei Technologies Co., Ltd.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

// @ts-check
import { forwardRef, createElement } from "react";
import RNView from "@react-native-oh/react-native-harmony/Libraries/Components/View/View";
import convertAccessibilityStates from "../../Utilities/convertAccessibilityStates";

const View = forwardRef(function View(props, ref) {
  const convertedProps = convertAccessibilityStates(props);
  return createElement(RNView, { ...convertedProps, ref });
});
View.displayName = "View";

module.exports = View;

/**
 * Copyright (c) 2025 Huawei Technologies Co., Ltd.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

// @ts-check
import { forwardRef, createElement } from "react";
import RNView from "@react-native-oh/react-native-harmony/Libraries/Components/View/View";

/**
 * Map legacy RN61 accessibilityStates array to modern accessibilityState object.
 * If both are provided, values from accessibilityState take precedence.
 */
export default function convertAccessibilityStates(props) {
  const states = ["selected", "disabled"];
  if (!props) return props;

  const { accessibilityStates, accessibilityState, ...rest } = props;
  const legacyState =
    Array.isArray(accessibilityStates) && accessibilityStates.length
      ? Object.fromEntries(
          accessibilityStates
            .filter((state) => states.includes(state))
            .map((state) => [state, true])
        )
      : undefined;

  if (legacyState || accessibilityState) {
    return {
      ...rest,
      accessibilityState: {
        ...(legacyState || {}),
        ...(accessibilityState || {}),
      },
    };
  }
  return rest;
}

const View = forwardRef(function View(props, ref) {
  const convertedProps = convertAccessibilityStates(props);
  return createElement(RNView, { ...convertedProps, ref });
});
View.displayName = "View";

module.exports = View;

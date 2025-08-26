/**
 * Copyright (c) 2025 Huawei Technologies Co., Ltd.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

/**
 * Map legacy RN61 accessibilityStates array to modern accessibilityState object.
 * If both are provided, values from accessibilityState take precedence.
 */
export default function convertAccessibilityStates(props) {
  const statesSupportedIn61 = [
    "selected",
    "disabled",
    "checked",
    "unchecked",
    "busy",
    "expanded",
    "collapsed",
    "hasPopup",
  ];

  if (!props) return props;

  const { accessibilityStates, accessibilityState, ...rest } = props;
  const legacyState =
    Array.isArray(accessibilityStates) && accessibilityStates.length
      ? Object.fromEntries(
          accessibilityStates
            .filter((state) => statesSupportedIn61.includes(state))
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

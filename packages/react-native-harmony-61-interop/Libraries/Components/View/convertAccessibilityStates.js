/**
 * Map legacy RN61 accessibilityStates array to modern accessibilityState object.
 * If both are provided, values from accessibilityState take precedence.
 */
export default function convertAccessibilityStates(props) {
  const states = [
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

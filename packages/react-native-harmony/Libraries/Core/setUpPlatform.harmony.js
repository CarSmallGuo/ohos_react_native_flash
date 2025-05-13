const {
  setRuntimeConfigProvider,
} = require('../NativeComponent/NativeComponentRegistry');

setRuntimeConfigProvider((viewConfigName) => {
  return {
    /**
     * A ViewConfig describe what a component can send "to" and "from" the native side.
     * On iOS/Android ViewConfigs for core components are configured in JS.
     *
     * In RNOH, ViewConfigs for core components are defined on the native in ComponentJSIBinders.
     * Native ViewConfigs for RNOH:
     * 1) reduce patches on RN side
     * 2) improve consistency by using the same approach that is used by third party components
     *
     * After updating RNOH to 0.77 and enabling bridgless, RNOH needs to inform RN explicitely to continue using native ViewConfigs.
     *
     * ReactNativeFeatureFlags.js::useNativeViewConfigsInBridgelessMode can't be used here, because this code is executed before TurboModules can be used.
     */
    native: true,
    verify: false,
  };
});

const {mergeConfig, getDefaultConfig} = require('@react-native/metro-config');
const {
  createHarmonyMetroConfig,
} = require('@react-native-oh/react-native-harmony/metro.config');
const pathUtils = require('node:path');

module.exports = mergeConfig(
  getDefaultConfig(__dirname),
  createHarmonyMetroConfig({
    reactNativeHarmonyPackageName: '@react-native-oh/react-native-harmony',
  }),
  {
    transformer: {
      getTransformOptions: async () => ({
        transform: {
          experimentalImportSupport: false,
          inlineRequires: true,
        },
      }),
    },
    watchFolders: [
      /**
       * 1. By default, Metro doesn't see files above the project root.
       */
      pathUtils.resolve(__dirname, '..'),
    ],
    resolver: {
      /**
       * 2. In this setup, project needs to explicitly tell Metro where are the node_modules. Files above the project root should use the dependencies from RNOH project.
       */
      nodeModulesPaths: [pathUtils.resolve(__dirname, 'node_modules')],
    },
  },
);

const pathUtils = require('node:path');

let harmony;
try {
  // TODO: Replace with @react-native-oh/react-native-harmony-cli after moving this code to Gitee
  harmony = require('@rnoh/react-native-harmony-cli');
} catch (err) {
  if (typeof err === 'object' && err?.code === 'MODULE_NOT_FOUND') {
    // TODO: Replace with @react-native-oh/react-native-harmony-cli after moving this code to Gitee
    console.warn(
      'react-native-harmony is installed but @rnoh/react-native-harmony-cli is not. "*-harmony" commands are unavailable. Please install @rnoh/react-native-harmony-cli in your project. This change was introduced in React native 0.76.\n'
    );
  }
  throw err;
}

/**
 * Package name shouldn't be hardcoded because this package can be installed under an alias.
 */
const rnohNpmPackageName =
  deriveFullNpmPackageNameFromDirname(__dirname) ?? 'react-native-harmony';

/**
 * @type {import("@react-native-community/cli-types").Config}
 */
const config = {
  commands: harmony?.config?.commands ?? [],
  platforms: {
    harmony: {
      npmPackageName: rnohNpmPackageName,
      projectConfig: () => ({}),
      dependencyConfig: () => ({}),
    },
  },
};

module.exports = config;

/**
 * @param {string} dirname
 * @return {string | null}
 */
function deriveFullNpmPackageNameFromDirname(dirname) {
  const pathSegments = dirname.split(pathUtils.sep);
  if (pathSegments.includes('node_modules')) {
    const nodeModulesIndex = pathSegments.indexOf('node_modules');
    const organizationNameAndPackageName = pathSegments.slice(
      nodeModulesIndex + 1
    );
    if (organizationNameAndPackageName.length !== 2) {
      return null;
    }
    return organizationNameAndPackageName.join('/');
  } else {
    return pathUtils.basename(dirname);
  }
}

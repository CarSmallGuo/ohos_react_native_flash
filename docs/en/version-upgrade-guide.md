# RN Framework Version Upgrade Guide

This document provides guidance for two upgrade scenarios. The [Minor Version Upgrade](#minor-version-upgrade) section covers upgrade scenarios like 0.72.46 to 0.72.75, while the [Major Version Upgrade](#major-version-upgrade) section covers upgrades from 0.72.x to 0.77.x.

# Minor Version Upgrade

> Note: If you were previously using local dependencies, please first refer to [How to switch from local dependencies to remote dependencies](#how-to-switch-from-local-dependencies-to-remote-dependencies) to make the switch.

1. Based on the version number in [Release Notes](./release-notes.md), upgrade the version of `@rnoh/react-native-openharmony` in the `dependencies` field of `entry/oh-package.json5`;
2. Delete `entry/oh_modules` and click `File->Sync and Refresh Project`;
3. Upgrade the version of `@react-native-oh/react-native-harmony` dependency in the `package.json` in the root directory of the RN project;
4. Re-run `npm i` in the root directory of the RN project;

## How to switch from local dependencies to remote dependencies
### In native project
1. Delete the `dependencies` field in `entry/oh-package.json5`, example:
```diff
{
...
  "dependencies": {
- "@rnoh/react-native-openharmony": "./libs/react_native_openharmony-X.X.X.X.har"
  },
...
}
```
2. Execute the following command in the `entry` directory:
```bash
ohpm i @rnoh/react-native-openharmony@x.x.x
```
### In RN project
1. Delete the `dependencies` field in the `package.json` in the root directory of the RN project, example:

```diff
...
  "dependencies": {
- "react-native-harmony": "file:../react-native-harmony/rnoh-react-native-harmony-x.x.x.tgz",
  },
...
```
2. Run the dependency installation command in the `AwesomeProject` directory:
  
```bash
npm i @react-native-oh/react-native-harmony@x.x.x
```
or
```bash
yarn add @react-native-oh/react-native-harmony@x.x.x
```
3. Modify the `metro.config.js` file, example:
 
```diff
...
-  const {createHarmonyMetroConfig} = require('react-native-harmony/metro.config');
+  const {createHarmonyMetroConfig} = require('@react-native-oh/react-native-harmony/metro.config');
...
  module.exports = mergeConfig(getDefaultConfig(__dirname), createHarmonyMetroConfig({
-    reactNativeHarmonyPackageName: 'react-native-harmony',
+    reactNativeHarmonyPackageName: '@react-native-oh/react-native-harmony',
  }), config);
```
> Note: If the imported package depends on other packages, please refer to [How to import rnoh dependencies in third-party libraries or custom modules](./common-development-scenarios.md#how-to-import-rnoh-dependencies-in-third-party-libraries-or-custom-modules) 

## How to use local installation of HarmonyOS dependencies
### In native project
1. Place the dependency package in a custom path, example: `NativeProject/libs/react_native_openharmony-X.X.X.X.har`.
 
2. Modify the `dependencies` field in `entry/oh-package.json5`, example:
 
```diff
{
...
  "dependencies": {
+ "@rnoh/react-native-openharmony": "./libs/react_native_openharmony-X.X.X.X.har"
  },
...
}
```
### In RN project
1. Modify the `dependencies` field in the `package.json` in the root directory of the RN project, example:

```diff
...
  "dependencies": {
+ "react-native-harmony": "file:../react-native-harmony/rnoh-react-native-harmony-x.x.x.tgz",
  },
...
```

2. Ensure that there is a folder named react-native-harmony-cli in the parent directory where your rnoh-react-native-harmony-x.x.x.tgz file is located, and place the corresponding version of rnoh-react-native-harmony-cli-x.x.x.tgz file in that folder.

3. Modify the `metro.config.js` file, example:
 
```diff
...
-  const {createHarmonyMetroConfig} = require('@react-native-oh/react-native-harmony/metro.config');
+  const {createHarmonyMetroConfig} = require('react-native-harmony/metro.config');
...
  module.exports = mergeConfig(getDefaultConfig(__dirname), createHarmonyMetroConfig({
-    reactNativeHarmonyPackageName: '@react-native-oh/react-native-harmony',
+    reactNativeHarmonyPackageName: 'react-native-harmony',
  }), config);
```
> Note: If the imported package depends on other packages, please refer to [How to import rnoh dependencies in third-party libraries or custom modules](./common-development-scenarios.md#how-to-import-rnoh-dependencies-in-third-party-libraries-or-custom-modules). 

# Major Version Upgrade

This section describes how to upgrade a HarmonyOS RN project from 0.72.x to 0.77.x

1. Upgrade the following community dependency versions
    
    ```json
    {
        ...
        "dependencies": {
            "react": "18.3.1",
            "react-native": "0.77.1"
        },
        "devDependencies": {
            "@react-native-community/cli": "15.0.1",
            "@react-native/babel-preset": "0.77.1",
        },
    }
    ```
    
    - All dependencies listed above need to be added if they don't exist in the current 72 project, and versions should be consistent with those listed
    - TIP: In vscode, you can copy all devDependencies to the devDependencies of the project to be upgraded, duplicate keys will be crossed out, delete the old ones to complete dependency addition and upgrade
    - You can refer to the upstream community template application's [package.json](https://raw.githubusercontent.com/react-native-community/rn-diff-purge/release/0.77.1/RnDiffApp/package.json) to update more development dependencies
    - `metro-react-native-babel-preset` is no longer needed due to upstream refactoring and can be deleted
2. Upgrade/add RNOH frontend dependencies. After completion, run `npm i` to install dependencies
    - Upgrade dependencies: "react-native-harmony" or "@xxx/react-native-harmony"
       >Note: Keep the original package name. If the original react-native-harmony didn't have an @organization prefix, don't add it when upgrading. If it had one originally, keep the previous "@xxx/react-native-harmony" name
    - Add devDependencies: "@react-native-oh/react-native-harmony-cli"
    - For specific version numbers, please refer to [RNOH Version Planning](https://gitcode.com/openharmony-sig/ohos_react_native/wiki/RNOH版本演进规划和分支策略.md)
3. Two configuration modifications due to upstream community refactoring, where the second modification is optional. Note that only the listed fields should be changed, and if there were other fields configured originally, they should remain unchanged
    1. babel.config.js
        - If the file exists, modify the `presets` field in it, replacing 'module:metro-react-native-babel-preset' with 'module:@react-native/babel-preset'
        - If the file doesn't exist, create the file with the content provided below
        
        ```jsx
        module.exports = {
          presets: ['module:@react-native/babel-preset'],
        };
        ```
        
    2. (Optional) tsconfig.json
        - Add devDependencies `"@react-native/typescript-config": "0.77.1"` in package.json
        - Modify the `extend` field in tsconfig.json, change to
        
        ```json
        {
            "extends": "@react-native/typescript-config/tsconfig.json"
        }
        ```
4. Package frontend bundle
5. Modify the version of @rnoh/react-native-openharmony dependency configured in all oh-package.json5 files in the HarmonyOS project. For specific version numbers, please refer to [RNOH Version Planning](https://gitcode.com/openharmony-sig/ohos_react_native/wiki/RNOH版本演进规划和分支策略.md)
6. Run `ohpm i` in the HarmonyOS project directory or click `File->Sync and Refresh Project` in DevEco Studio to install dependencies
7. Package the application hap file, install and test

Reference:

- Modifications in the sample project generated by community cli from version 0.72.5 to 0.77.1: [https://react-native-community.github.io/upgrade-helper/?from=0.72.5&to=0.77.1](https://react-native-community.github.io/upgrade-helper/?from=0.72.5&to=0.77.1)
- [Upstream breaking changes from 0.72.5 to 0.77.1](./upstream-community-non-compatible-changes)

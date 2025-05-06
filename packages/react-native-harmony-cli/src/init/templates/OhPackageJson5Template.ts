/**
 * Copyright (c) 2024 Huawei Technologies Co., Ltd.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE-MIT file in the root directory of this source tree.
 */

import mustache from 'mustache';

const TEMPLATE = `
{
  name: "example-name",
  description: "example description",
  version: "1.0.0",
  modelVersion: "5.0.0",
  license: "ISC",
  repository: {},
  dependencies: {
    "@rnoh/react-native-openharmony": "file:../node_modules/{{{rnohNpmPackageName}}}/harmony/react_native_openharmony.har",
    },
  devDependencies: {
    "@ohos/hypium": "1.0.6",
  },
  overrides: {
    "@rnoh/react-native-openharmony": "file:../node_modules/{{{rnohNpmPackageName}}}/harmony/react_native_openharmony.har",
  },
}
`;

export class OhPackageJson5Template {
  constructor(private rnohNpmPackageName: string) {}

  build(): string {
    return mustache.render(TEMPLATE.trimStart(), {
      rnohNpmPackageName: this.rnohNpmPackageName,
    });
  }
}

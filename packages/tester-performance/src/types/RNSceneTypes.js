/**
 * Copyright (c) 2024 Huawei Technologies Co., Ltd.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE-MIT file in the root directory of this source tree.
 */

import * as React from "react";

export type RNSceneNode = $ReadOnly<{|
  title: string,
  description?: string,
  render: () => React.Node,
  pages: Array<RNSceneNode>,
|}>;

export type RNSceneNavigationState = {
  activeModuleTitle: null | string,
  levelNumber: null | number,
};

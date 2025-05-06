/**
 * Copyright (c) 2024 Huawei Technologies Co., Ltd.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE-MIT file in the root directory of this source tree.
 */

import { HostComponent, ViewProps } from "react-native";
import codegenNativeComponent from "react-native/Libraries/Utilities/codegenNativeComponent";

export interface BlankNativeProps extends ViewProps {}
export type BlankProps = BlankNativeProps;

export default codegenNativeComponent<BlankNativeProps>(
  "Blank",
) as HostComponent<BlankNativeProps>;

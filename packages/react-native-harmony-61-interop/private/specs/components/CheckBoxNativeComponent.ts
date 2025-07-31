/*
 * Copyright (c) 2025 Huawei Device Co., Ltd. All rights reserved
 * Use of this source code is governed by a MIT license that can be
 * found in the LICENSE file.
 */

import codegenNativeComponent from 'react-native/Libraries/Utilities/codegenNativeComponent';
import type { ViewProps, HostComponent } from 'react-native';

export interface RNCheckBoxProps extends ViewProps {}

export default codegenNativeComponent<RNCheckBoxProps>(
  'RNCheckBox'
) as HostComponent<RNCheckBoxProps>;

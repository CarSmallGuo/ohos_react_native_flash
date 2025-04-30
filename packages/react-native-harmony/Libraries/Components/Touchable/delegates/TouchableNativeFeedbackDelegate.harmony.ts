/**
 * Copyright (c) 2024 Huawei Technologies Co., Ltd.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE-MIT file in the root directory of this source tree.
 */

import { BaseTouchableNativeFeedbackDelegate } from '@react-native-oh/react-native-core/Libraries/Components/Touchable/delegates/BaseTouchableNativeFeedbackDelegate';

export default class TouchableNativeFeedbackDelegate extends BaseTouchableNativeFeedbackDelegate {
  override getExtraProps(): Record<string, any> {
    return { collapsable: false };
  }
}

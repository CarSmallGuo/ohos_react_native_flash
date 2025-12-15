/**
 * Copyright (c) 2025 Huawei Technologies Co., Ltd.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

import React, { forwardRef } from 'react';
import RNOHTextInput from '@react-native-oh/react-native-harmony/Libraries/Components/TextInput/TextInput';

/**
 * Wraps RNOHTextInput to alias autoCompleteType prop as autoComplete
 */
const TextInput = forwardRef((props, ref) => {
  const { autoCompleteType, ...otherProps } = props;

  const autoComplete = autoCompleteType ? autoCompleteType : props.autoComplete;

  return <RNOHTextInput ref={ref} {...otherProps} autoComplete={autoComplete} />;
});

TextInput.displayName = 'TextInput';

export default TextInput;
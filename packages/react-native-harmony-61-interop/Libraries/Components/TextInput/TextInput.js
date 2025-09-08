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
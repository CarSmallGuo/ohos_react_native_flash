import React from 'react';
import {Image as RNImage, ImageProps} from 'react-native';

export function Image(props: ImageProps) {
  return <RNImage {...props} />;
}


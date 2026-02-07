import React from 'react';
import {Image as RNImage, ImageProps} from 'react-native';
import {AVIFImage} from './AVIFImage';

export function Image(props: ImageProps) {
  return <AVIFImage {...props} />;
}

export {RNImage};


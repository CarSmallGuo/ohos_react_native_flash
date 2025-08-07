/**
 * [INTEROP-PATCH]
 * This file is a patch for the internal 'ImageSourceUtils.js' module.
 * It intercepts the 'getImageSourcesFromImageProps' function to add logging.
 */
const RNOHImageSourceUtils = require('@react-native-oh/react-native-harmony/Libraries/Image/ImageSourceUtils');

export function getImageSourcesFromImageProps(imageProps) {
  console.log(
    '[INTEROP-PATCH] getImageSourcesFromImageProps',
  );

  return RNOHImageSourceUtils.getImageSourcesFromImageProps(imageProps);
} 
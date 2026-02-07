import React from 'react';
import {
  Image,
  ImageProps,
  ImageSourcePropType,
  ReactNativeViewAttributes,
  registerViewConfig,
} from 'react-native';

const DATA_AVIF_REGEX = /^data:image\/avif(?:;[^,]*)?,/i;
const AVIF_URI_SUFFIX_REGEX = /\.avif($|[?#])/i;

type NativeAVIFImageProps = ImageProps;
let NativeAVIFImage: React.ComponentType<NativeAVIFImageProps> | undefined;

function getNativeAVIFImage(): React.ComponentType<NativeAVIFImageProps> | undefined {
  if (NativeAVIFImage) {
    return NativeAVIFImage;
  }
  try {
    NativeAVIFImage = registerViewConfig('AVIFImage', () => ({
      uiViewClassName: 'AVIFImage',
      bubblingEventTypes: {},
      directEventTypes: {},
      validAttributes: {
        ...ReactNativeViewAttributes.UIView,
        source: true,
        resizeMode: true,
      },
    }));
  } catch (error) {
    if (
      error instanceof Error &&
      error.message.includes('Tried to register two views')
    ) {
      return NativeAVIFImage;
    }
    throw error;
  }
  return NativeAVIFImage;
}

function extractUri(source: ImageSourcePropType | undefined): string | undefined {
  if (!source) {
    return undefined;
  }
  if (typeof source === 'number') {
    return Image.resolveAssetSource(source)?.uri;
  }
  if (Array.isArray(source)) {
    for (const item of source) {
      const uri = item?.uri;
      if (typeof uri === 'string' && uri.length > 0) {
        return uri;
      }
    }
    return undefined;
  }
  const uri = source.uri;
  return typeof uri === 'string' && uri.length > 0 ? uri : undefined;
}

function isAvifSource(source: ImageSourcePropType | undefined): boolean {
  const uri = extractUri(source);
  if (!uri) {
    return false;
  }
  return DATA_AVIF_REGEX.test(uri) || AVIF_URI_SUFFIX_REGEX.test(uri);
}

export function AVIFImage(props: ImageProps) {
  if (!isAvifSource(props.source)) {
    return <Image {...props} />;
  }

  const NativeComponent = getNativeAVIFImage();
  if (!NativeComponent) {
    return <Image {...props} />;
  }

  return <NativeComponent {...props} />;
}

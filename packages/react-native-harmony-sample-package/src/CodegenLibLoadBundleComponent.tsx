import React from 'react';
import ArkTSLoadBundleNativeComponent from './specs/codegen-lib/CodegenLibArkTSLoadBundleNativeComponent'; 
import { Int32 } from 'react-native/Libraries/Types/CodegenTypes';

export function CodegenLibLoadBundleComponent({
  bundleUrl,
  onLoad,
}: {
    bundleUrl: string;
    onLoad: (bundleSize: Int32) => void;
}) {
    return (
      <ArkTSLoadBundleNativeComponent
        bundleUrl={bundleUrl}
        onLoad={(e) => {
          onLoad(e.nativeEvent.bundleSize);
        }}
      />
    );
}

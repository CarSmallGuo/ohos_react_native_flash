import React from 'react';
import ArkTSLoadBundleNativeComponent from './specs/codegen-lib/CodegenLibArkTSLoadBundleNativeComponent'; 

export function CodegenLibLoadBundleComponent({
  bundleUrl,
  onLoad,
}: {
    bundleUrl: string;
    onLoad: (result: boolean) => void;
}) {
    return (
      <ArkTSLoadBundleNativeComponent
        bundleUrl={bundleUrl}
        onLoad={(e) => {
          onLoad(e.nativeEvent.result);
        }}
      />
    );
}

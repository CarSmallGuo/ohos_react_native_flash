import { ViewProps, HostComponent } from 'react-native';
import codegenNativeComponent from 'react-native/Libraries/Utilities/codegenNativeComponent';
import type { DirectEventHandler, Int32 } from 'react-native/Libraries/Types/CodegenTypes';

export interface LoadEvent {
  bundleSize: Int32;
}

export interface CodegenLibArkTSLoadBundleNativeComponentProps extends ViewProps {
   bundleUrl: string;
   onLoad: DirectEventHandler<LoadEvent>
}

export default codegenNativeComponent<CodegenLibArkTSLoadBundleNativeComponentProps>(
  'CodegenLibArkTSLoadBundleNativeComponent'
) as HostComponent<CodegenLibArkTSLoadBundleNativeComponentProps>;

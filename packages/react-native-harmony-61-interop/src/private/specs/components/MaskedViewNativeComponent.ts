import codegenNativeComponent from 'react-native/Libraries/Utilities/codegenNativeComponent';
import type { ViewProps, HostComponent } from 'react-native';

interface RNCMaskedViewProps extends ViewProps {}

export default codegenNativeComponent<RNCMaskedViewProps>(
  'RNCMaskedView'
) as HostComponent<RNCMaskedViewProps>;



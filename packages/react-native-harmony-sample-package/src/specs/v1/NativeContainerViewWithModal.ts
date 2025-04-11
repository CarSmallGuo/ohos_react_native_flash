import { HostComponent, ViewProps } from "react-native";
import codegenNativeComponent from "react-native/Libraries/Utilities/codegenNativeComponent";

export interface NativeContainerViewWithModalProps extends ViewProps {}

export default codegenNativeComponent<NativeContainerViewWithModalProps>(
  "ContainerViewWithModal",
) as HostComponent<NativeContainerViewWithModalProps>;

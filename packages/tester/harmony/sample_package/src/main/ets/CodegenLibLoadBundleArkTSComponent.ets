import { MetroJSBundleProvider, RNComponentContext, RNViewBase } from '@rnoh/react-native-openharmony';
import {
  CodegenLibArkTSLoadBundleNativeComponent as GENERATED
} from "./generated/components/CodegenLibArkTSLoadBundleNativeComponent"

const TAG = 'CodegenLibLoadBundleArkTSComponent';

@Component
export struct CodegenLibLoadBundleArkTSComponent {
  public static readonly NAME = GENERATED.NAME
  public ctx!: RNComponentContext
  public tag: number = 0
  @State private descriptorWrapper: GENERATED.DescriptorWrapper = {} as GENERATED.DescriptorWrapper
  private eventEmitter: GENERATED.EventEmitter | undefined = undefined
  private cleanUpCallbacks: (() => void)[] = []

  aboutToAppear() {
    console.log(TAG, 'aboutToAppear');
    this.eventEmitter = new GENERATED.EventEmitter(this.ctx.rnInstance, this.tag)
    this.onDescriptorWrapperChange(this.ctx.descriptorRegistry.findDescriptorWrapperByTag<GENERATED.DescriptorWrapper>(this.tag)!)
    this.cleanUpCallbacks.push(this.ctx.descriptorRegistry.subscribeToDescriptorChanges(this.tag,
      (_descriptor, newDescriptorWrapper) => {
        this.onDescriptorWrapperChange(newDescriptorWrapper! as GENERATED.DescriptorWrapper)
      }
    ))
  }

  async onDescriptorWrapperChange(descriptorWrapper: GENERATED.DescriptorWrapper) {
    this.descriptorWrapper = descriptorWrapper;
    try {
      const url = this.descriptorWrapper.props.bundleUrl;
      console.log(TAG, 'load bundle url:' + url);
      let bundleSize = 0;
      if (url) {
        const bundleProvider = new MetroJSBundleProvider(url);
        const buff: ArrayBuffer = await bundleProvider.getBundle();
        bundleSize = buff.byteLength;
        console.log(TAG, 'load bundle bundleSize:' + bundleSize);
      }
      this.eventEmitter!.emit("load", {
        bundleSize: bundleSize
      });
    } catch (err) {
      console.error(TAG, 'load bundle err:' + JSON.stringify(err));
    }
  }

  aboutToDisappear() {
    this.cleanUpCallbacks.forEach(cb => cb());
    console.log(TAG, 'aboutToDisappear');
  }

  build() {
    RNViewBase({ ctx: this.ctx, tag: this.tag }) {
      Text(this.descriptorWrapper.props.bundleUrl)
      this.ctx.wrappedRNChildrenBuilder.builder(this.ctx, this.tag)
    }
  }
}

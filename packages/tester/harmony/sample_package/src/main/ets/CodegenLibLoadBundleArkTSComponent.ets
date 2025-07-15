import { MetroJSBundleProvider, RNComponentContext, RNViewBase } from '@rnoh/react-native-openharmony';
import {
  CodegenLibArkTSLoadBundleNativeComponent as GENERATED
} from "./generated/components/CodegenLibArkTSLoadBundleNativeComponent";
import { BusinessError } from '@kit.BasicServicesKit';
import util from '@ohos.util';
import { socket } from '@kit.NetworkKit';

const TAG = 'CodegenLibLoadBundleArkTSComponent';
const tcpServer: socket.TCPSocketServer = socket.constructTCPSocketServerInstance();
const PORT = 8888;

@Component
export struct CodegenLibLoadBundleArkTSComponent {
  public static readonly NAME = GENERATED.NAME;
  public ctx!: RNComponentContext;
  public tag: number = 0;
  @State private descriptorWrapper: GENERATED.DescriptorWrapper = {} as GENERATED.DescriptorWrapper;
  private eventEmitter: GENERATED.EventEmitter | undefined = undefined;
  private cleanUpCallbacks: (() => void)[] = [];
  private serverIsRunning: boolean = false;
  private fileSize: number = 0;
  private connections: socket.TCPSocketConnection[] =[];

  aboutToAppear() {
    console.log(TAG, 'aboutToAppear');
    this.eventEmitter = new GENERATED.EventEmitter(this.ctx.rnInstance, this.tag);
    this.onDescriptorWrapperChange(this.ctx.descriptorRegistry.findDescriptorWrapperByTag<GENERATED.DescriptorWrapper>(this.tag)!);
    this.cleanUpCallbacks.push(this.ctx.descriptorRegistry.subscribeToDescriptorChanges(this.tag,
      (_descriptor, newDescriptorWrapper) => {
        this.onDescriptorWrapperChange(newDescriptorWrapper! as GENERATED.DescriptorWrapper)
      }
    ));
    this.startTcpFileServer();
    setTimeout(() => {
      this.loadBundle();
    }, 1000);
  }

  aboutToDisappear() {
    console.log(TAG, 'aboutToDisappear');
    this.cleanUpCallbacks.forEach(cb => cb());
    this.stopTcpFileServer();
  }

  async onDescriptorWrapperChange(descriptorWrapper: GENERATED.DescriptorWrapper) {
    this.descriptorWrapper = descriptorWrapper;
  }

  private startTcpFileServer() {
    tcpServer.listen({ address: '0.0.0.0', port: PORT, family: 1 })
      .then(() => {
        this.serverIsRunning = true;
        console.log(TAG, `Tcp Server listening on ${PORT}`);
      })
      .catch((e: BusinessError) => {
        this.serverIsRunning = false;
        console.error(TAG, 'Tcp Server listening fail' + JSON.stringify(e));
      });

    tcpServer.on('connect', (client: socket.TCPSocketConnection) => {
      client.on('message', async (msgInfo: socket.SocketMessageInfo) => {
        const reqText = this.ab2str(msgInfo.message);
        const match = reqText.match(/^GET\s+\/([^\s]+)/);
        const fileName = match ? match[1] : '';
        try {
          const fileData = await this.readFileAssets(fileName);
          this.fileSize = fileData.length;
          const response =
            `HTTP/1.1 200 OK\r\nContent-Length: ${fileData.length}\r\nContent-Type: application/octet-stream\r\nContent-Disposition: attachment; filename="${fileName}"\r\n\r\n${fileData}`;
          console.log(TAG, 'HttpServer readFile success', 'fileSize:' + this.fileSize);
          client.send({ data: this.str2ab(response) } as socket.TCPSendOptions)
            .then(() => {
              console.log(TAG, 'file send successfully');
            })
            .catch((e: BusinessError) => {
              console.error(TAG, 'file send fail:' + JSON.stringify(e));
            });
        } catch (err) {
          console.error(TAG, 'read file fail' + JSON.stringify(err));
          const response = `HTTP/1.1 404 Not Found\r\nContent-Length: 0\r\n\r\n`;
          client.send({ data: this.str2ab(response) } as socket.TCPSendOptions)
            .then(() => {
              console.log(TAG, '404 response send');
            })
            .catch((e: BusinessError) => {
              console.error(TAG, 'send fail' + JSON.stringify(e));
            });
        }
      });
      client.on('error', (err: BusinessError)=>{
        console.error(TAG, 'client error' + JSON.stringify(err));
      });
      client.on('close', ()=>{
        console.log(TAG, 'client close');
      });
      this.connections.push(client);
    });
    tcpServer.on('error', (err: BusinessError) => {
      console.error(TAG, 'TCP Server error: ' + JSON.stringify(err));
    });
  }

  private stopTcpFileServer() {
    this.connections.forEach(client=>{
      client.close();
      client.off('message');
      client.off('error');
      client.off('close');
    })
    tcpServer.off('connect');
    tcpServer.off('error');
    this.serverIsRunning = false;
    console.log(TAG, 'TCP Server closed');
  }

  readFileAssets(path: string): Promise<string> {
    console.log(TAG, 'Reading file from path:', path)
    return new Promise((resolve, reject) => {
      this.ctx.uiAbilityContext.resourceManager.getRawFileContent(path, (err: BusinessError, value: Uint8Array) => {
        if (err) {
          reject(err);
        } else {
          resolve(this.parsingRawFile(value));
        }
      });
    });
  }

  private parsingRawFile(rawFile: Uint8Array): string {
    let base64 = new util.Base64Helper();
    let result = base64.encodeToStringSync(rawFile);
    return result;
  }

  private ab2str(buf: ArrayBuffer): string {
    let s = '';
    const v = new Uint8Array(buf);
    for (let i = 0; i < v.length; ++i) {
      s += String.fromCharCode(v[i]);
    }
    return s;
  }

  private str2ab(str: string): ArrayBuffer {
    const buf = new ArrayBuffer(str.length);
    const v = new Uint8Array(buf);
    for (let i = 0; i < str.length; ++i) {
      v[i] = str.charCodeAt(i);
    }
    return buf;
  }

  private async loadBundle() {
    if (!this.serverIsRunning) {
      return;
    }
    try {
      const url = this.descriptorWrapper.props.bundleUrl;
      console.log(TAG, 'load bundle url:' + url);
      let bundleSize = 0;
      if (url) {
        const bundleProvider = new MetroJSBundleProvider(url);
        const buff: ArrayBuffer = await bundleProvider.getBundle();
        bundleSize = buff.byteLength;
        console.log(TAG, 'load bundle fileSize:' + bundleSize);
      }
      this.eventEmitter!.emit("load", {
        result: this.fileSize === bundleSize
      });
    } catch (err) {
      console.error(TAG, 'load bundle err:' + JSON.stringify(err));
    }
  }

  build() {
    RNViewBase({ ctx: this.ctx, tag: this.tag }) {
      this.ctx.wrappedRNChildrenBuilder.builder(this.ctx, this.tag)
    }
  }
}
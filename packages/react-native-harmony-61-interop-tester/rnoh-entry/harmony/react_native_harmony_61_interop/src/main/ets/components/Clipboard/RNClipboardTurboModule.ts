/**
 * MIT License
 *
 * Copyright (C) 2023 Huawei Device Co., Ltd.
 *
 * Permission is hereby granted, free of charge, to any person obtaining a copy
 * of this software and associated documentation files (the "Software"), to deal
 * in the Software without restriction, including without limitation the rights
 * to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
 * copies of the Software, and to permit persons to whom the Software is
 * furnished to do so, subject to the following conditions:
 *
 * The above copyright notice and this permission notice shall be included in all
 * copies or substantial portions of the Software.
 *
 * THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
 * IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
 * FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
 * AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
 * LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
 * OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
 * SOFTWARE.
 */

import { AnyThreadTurboModule, AnyThreadTurboModuleContext } from '@rnoh/react-native-openharmony/ts';
import { pasteboard, BusinessError } from '@kit.BasicServicesKit';
import util from '@ohos.util';
import image from '@ohos.multimedia.image';
import abilityAccessCtrl, { Permissions } from '@ohos.abilityAccessCtrl';
import url from '@ohos.url';

import { RNCClipboardTurboModule } from '../../generated/turboModules/RNCClipboardTurboModule';

const TAG = "RNClipboardTurboModule"
const prefixPNG = "data:image/png;base64,"
const prefixJPG = "data:image/jpg;base64,"
const PERMISSIONS: Array<Permissions> = [
  'ohos.permission.READ_PASTEBOARD'
]

export class RNClipboardTurboModule extends AnyThreadTurboModule implements RNCClipboardTurboModule.Spec {
  constructor(protected ctx: AnyThreadTurboModuleContext) {
    super(ctx);
  }

  getConstants() {
    return {};
  }

  static NAME = 'RNCClipboardTurboModule' as const;

  getString(): Promise<string> {
    return new Promise<string>((resolve, reject) => {
      this.requestPermission().then(res => {
        if (res) {
          let systemPasteboard = pasteboard.getSystemPasteboard();
          systemPasteboard.getData().then((pasteData) => {
            let text = pasteData.getPrimaryText();
            resolve(text);
          }).catch((err) => {
            reject(err);
          })
        } else {
          reject({
            code: 0,
            message: "User refuses authorization"
          })
        }
      })
    });
  }

  getStrings(): Promise<string[]> {
    return new Promise<string[]>((resolve, reject) => {
      this.requestPermission().then(res => {
        if (res) {
          let systemPasteboard = pasteboard.getSystemPasteboard();
          systemPasteboard.getData().then((pasteData) => {
            let count = pasteData.getRecordCount();
            let resultSet = []
            for (let index = 0; index < count; index++) {
              let record = pasteData.getRecord(index)
              if (record.mimeType == pasteboard.MIMETYPE_TEXT_PLAIN) {
                resultSet.push(record.plainText)
              }
            }
            resolve(resultSet)
          }).catch((err) => {
            reject(err)
          })
        } else {
          reject({
            code: 0,
            message: "User refuses authorization"
          })
        }
      })
    });
  }

  setString(content: string) {
    let systemPasteboard = pasteboard.getSystemPasteboard();
    let dataText = content;
    let pasteData = pasteboard.createData(pasteboard.MIMETYPE_TEXT_PLAIN, dataText);
    systemPasteboard.setData(pasteData).then((data) => {
    }).catch((err) => {
    });
    return;
  }

  hasString(): Promise<boolean> {
    return new Promise<boolean>((resolve, reject) => {
      this.requestPermission().then(res => {
        if (res) {
          let systemPasteboard = pasteboard.getSystemPasteboard();
          systemPasteboard.getData().then((pasteData) => {
            let count = pasteData.getRecordCount();
            resolve(count > 0)
          }).catch((err) => {
            reject(err)
          })
        } else {
          reject({
            code: 0,
            message: "User refuses authorization"
          })
        }
      })
    });
  }

  hasNumber(): Promise<boolean> {
    return new Promise<boolean>((resolve, reject) => {
      this.requestPermission().then(res => {
        if (res) {
          let systemPasteboard = pasteboard.getSystemPasteboard();
          let reg = /^[\d]*$/;
          systemPasteboard.getData().then((pasteData) => {
            let count = pasteData.getRecordCount();
            let result = false
            for (let index = 0; index < count; index++) {
              let record = pasteData.getRecord(index);
              if (record.mimeType == pasteboard.MIMETYPE_TEXT_PLAIN && reg.test(record.plainText)) {
                result = true
                break
              }
            }
            resolve(result)
          }).catch((err) => {
            reject(err)
          })
        } else {
          reject({
            code: 0,
            message: "User refuses authorization"
          })
        }
      })
    });
  }

  // ios
  getImagePNG(): Promise<string> {
    return new Promise<string>((resolve, reject) => {
      this.requestPermission().then(res => {
        if (res) {
          let systemPasteboard = pasteboard.getSystemPasteboard();

          systemPasteboard.getData().then((pasteData) => {
            let pixMap = pasteData.getPrimaryPixelMap();
            //packer方式
            const imagePackerApi = image.createImagePacker();
            let packOpt: image.PackingOption = {
              format: "image/png",
              quality: 96
            }
            imagePackerApi.packing(pixMap, packOpt).then(data => {
              let uint8Array = new Uint8Array(data);
              let base64Helper = new util.Base64Helper();
              let base64Str = base64Helper.encodeToStringSync(uint8Array, util.Type.BASIC)
              let finalStr = prefixPNG + base64Str
              resolve(finalStr)
            }).catch((err) => {
              reject(err)
            })
            imagePackerApi.release().then(() => {
            }).catch((error: BusinessError) => {
            })

          }).catch((err) => {
            reject(err)
          })
        } else {
          reject({
            code: 0,
            message: "User refuses authorization"
          })
        }
      });
    });
  }

  // ios
  getImageJPG(): Promise<string> {
    return new Promise<string>((resolve, reject) => {
      this.requestPermission().then(res => {
        if (res) {
          let systemPasteboard = pasteboard.getSystemPasteboard();

          systemPasteboard.getData().then((pasteData) => {
            let pixMap = pasteData.getPrimaryPixelMap();

            //packer方式
            const imagePackerApi = image.createImagePacker();
            let packOpt: image.PackingOption = {
              format: "image/jpeg",
              quality: 96
            }
            imagePackerApi.packing(pixMap, packOpt).then(data => {
              let uint8Array = new Uint8Array(data);
              let base64Helper = new util.Base64Helper();
              let base64Str = base64Helper.encodeToStringSync(uint8Array, util.Type.BASIC)
              let finalStr = prefixJPG + base64Str
              resolve(finalStr)
            }).catch((err) => {
              reject(err)
            })
            imagePackerApi.release().then(() => {
            }).catch((error: BusinessError) => {
            })

          }).catch((err) => {
            reject(err)
          })
        } else {
          reject({
            code: 0,
            message: "User refuses authorization"
          })
        }
      });
    });
  }

  setImage(content: string) {
    let iconBase64 = content

    let base64 = new util.Base64Helper();
    let uint8 = base64.decodeSync(iconBase64, util.Type.BASIC)
    let arrayBuffer = uint8.buffer.slice(uint8.byteOffset, uint8.byteLength + uint8.byteOffset)
    let imageSource: image.ImageSource = image.createImageSource(arrayBuffer);

    imageSource.getImageInfo().then(value => {
      let hValue = Math.round(value.size.height);
      let wValue = Math.round(value.size.width);
      let defaultSize: image.Size = {
        height: hValue,
        width: wValue
      };
      let opts: image.DecodingOptions = {
        editable: true,
        desiredSize: defaultSize
      };
      imageSource.createPixelMap(opts).then((pixMap) => {
        let iconPixelMap = pixMap
        imageSource.release()

        let systemPasteboard = pasteboard.getSystemPasteboard();
        systemPasteboard.getData().then((pasteData) => {
          let record = pasteboard.createRecord(pasteboard.MIMETYPE_PIXELMAP, iconPixelMap)
          pasteData.addRecord(record)

          systemPasteboard.setData(pasteData).then((data: void) => {
          }).catch((err) => {
          })
        }).catch((err) => {
        })
      })
    })

  }

  getImage(): Promise<string> {
    return new Promise<string>((resolve, reject) => {
      resolve("demo-todo")
    });
  }

  setStrings(content: string[]) {
    let systemPasteboard = pasteboard.getSystemPasteboard();
    systemPasteboard.clear().then(() => {
      systemPasteboard.getData().then((pasteData) => {
        for (let i = 0; i < content.length; i++) {
          pasteData.addRecord(pasteboard.MIMETYPE_TEXT_PLAIN, content[i]);
        }

        // setData
        systemPasteboard.setData(pasteData).then((data: void) => {
        }).catch((err) => {
        });
      }).catch((err) => {
      })
    }).catch((err: BusinessError) => {
      console.error(`Failed to clear the PasteData. Cause: ${err.message}`);
    });
    return;
  }

  hasImage(): Promise<boolean> {
    return new Promise<boolean>((resolve, reject) => {
      this.requestPermission().then(res => {
        if (res) {
          let systemPasteboard = pasteboard.getSystemPasteboard();
          systemPasteboard.getData().then((pasteData) => {
            let pixelMapObj = pasteData.getPrimaryPixelMap();
            let result = false
            if (pixelMapObj) {
              result = true
            }
            resolve(result)
          }).catch((err) => {
            reject(err)
          })
        } else {
          reject({
            code: 0,
            message: "User refuses authorization"
          })
        }
      });
    });
  }

  hasURL(): Promise<boolean> {
    return new Promise<boolean>((resolve, reject) => {
      this.requestPermission().then(res => {
        if (res) {
          let systemPasteboard = pasteboard.getSystemPasteboard();
          systemPasteboard.getData().then((pasteData) => {
            let count = pasteData.getRecordCount();
            let result = false;
            let isValidUrl = (string) => {
              try {
                url.URL.parseURL(string);
                return true;
              } catch (err) {
                return false;
              }
            };
            for (let index = 0; index < count; index++) {
              let record = pasteData.getRecord(index);
              if (record.mimeType == pasteboard.MIMETYPE_TEXT_URI) {
                if (isValidUrl(record.uri)) {
                  result = true
                  break
                }
              } else if (record.mimeType == pasteboard.MIMETYPE_TEXT_PLAIN) {
                if (isValidUrl(record.plainText)) {
                  result = true
                  break
                }
              }
            }
            resolve(result)
          }).catch((err) => {
            reject(err)
          });
        } else {
          reject({
            code: 0,
            message: "User refuses authorization"
          })
        }
      });
    });
  }

  hasWebURL(): Promise<boolean> {
    return new Promise<boolean>((resolve, reject) => {
      this.requestPermission().then(res => {
        if (res) {
          let systemPasteboard = pasteboard.getSystemPasteboard();
          systemPasteboard.getData().then((pasteData) => {
            let count = pasteData.getRecordCount();
            let result = false
            let reg = /(http|ftp|https):\/\/[\w\-_]+(\.[\w\-_]+)+([\w\-\.,@?^=%&:/~\+#]*[\w\-\@?^=%&/~\+#])?/;

            for (let index = 0; index < count; index++) {
              let record = pasteData.getRecord(index);
              if (record.mimeType == pasteboard.MIMETYPE_TEXT_URI) {
                if (reg.test(record.uri)) {
                  result = true
                  break
                }
              } else if (record.mimeType == pasteboard.MIMETYPE_TEXT_PLAIN) {
                if (reg.test(record.plainText)) {
                  result = true
                  break
                }
              }

            }
            resolve(result)
          }).catch((err) => {
            reject(err)
          });
        } else {
          reject({
            code: 0,
            message: "User refuses authorization"
          })
        }
      });
    });
  }

  requestPermission(): Promise<boolean> {
    return new Promise<boolean>((resolve) => {
      abilityAccessCtrl.createAtManager()
        .requestPermissionsFromUser(this.ctx.uiAbilityContext, PERMISSIONS).then(result => {
        if (result.authResults[0] == 0) {
          resolve(true);
        } else {
          resolve(false);
        }
      }).catch(() => {
        resolve(false);
      })
    });
  }
}
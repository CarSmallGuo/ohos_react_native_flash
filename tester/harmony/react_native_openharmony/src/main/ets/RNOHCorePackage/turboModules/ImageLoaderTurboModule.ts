/**
 * Copyright (c) 2024 Huawei Technologies Co., Ltd.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE-MIT file in the root directory of this source tree.
 */

import { UITurboModule } from '../../RNOH/TurboModule';
import {
  RemoteImageDiskCache,
  RemoteImageLoader, RemoteImageMemoryCache,
  RemoteImageLoaderError
} from '../../RemoteImageLoader';
import { UITurboModuleContext } from '../../RNOH/RNOHContext';
import image from '@ohos.multimedia.image';
import { RemoteImageSource } from '../../RemoteImageLoader/RemoteImageSource';
import {fileIo} from '@kit.CoreFileKit';
import {media} from '@kit.MediaKit';

export class ImageLoaderTurboModule extends UITurboModule {
  static NAME = "ImageLoader" as const

  private imageLoader: RemoteImageLoader
  private fd: number = 1
  private diskCache: RemoteImageDiskCache
  constructor(protected ctx: UITurboModuleContext) {
    super(ctx)
    this.diskCache = new RemoteImageDiskCache(128, ctx.uiAbilityContext.cacheDir);
    this.imageLoader = new RemoteImageLoader(
      new RemoteImageMemoryCache(128), this.diskCache ,
      ctx.uiAbilityContext, ({ remoteUri, fileUri }) => {
      ctx.rnInstance.postMessageToCpp('UPDATE_IMAGE_SOURCE_MAP', {
        remoteUri,
        fileUri,
      });
    })
  }
  // 获取缩略图
  protected fetchVideoImage(uri: string): string {
    if (this.diskCache.has(uri)) {
      // todo 相对路径 & http
      const {directory, fileName} = this.processFilePath(uri);
      const filePath = directory + fileName + '-cache.jpg';
      return filePath
    }
    this.getVideoImage(uri);

    return '';

  }

  protected async getVideoImage(uri) {
    let fd;
    if(uri.startsWith("asset:")) {
      uri = uri.replace("asset://", "assets/")
      try {
        fd = this.ctx.uiAbilityContext.resourceManager.getRawFdSync(uri).fd;
      }catch(e) {
        console.log(e)
      }
    }else{
      fd = fileIo.openSync(uri, fileIo.OpenMode.READ_ONLY).fd;
    }
    this.fd = fd;
    // 创建AVImageGenerator对象。
    let avImageGenerator: media.AVImageGenerator
    try{
      avImageGenerator = await media.createAVImageGenerator();
    }catch(e) {
      console.log(e)
    }
    // 设置fdSrc。
    avImageGenerator.fdSrc = {fd: this.fd};
    // 初始化入参。
    let timeUs = 0;
    let queryOption = media.AVImageQueryOptions.AV_IMAGE_QUERY_NEXT_SYNC;
    let param: media.PixelMapParams = {
      width: 200,
      height: 200,
    };
    // 获取缩略图（promise模式）。
    let pixelMap
    try{
      pixelMap = await avImageGenerator.fetchFrameByTime(
        timeUs,
        queryOption,
        param,
      );
    }catch(e) {
      console.log(e)
    }

    // 释放资源（promise模式）。
    avImageGenerator.release();
    let imagePackerApi: image.ImagePacker = image.createImagePacker();
    let packOpts: image.PackingOption = {format: 'image/jpeg', quality: 100};
    if (pixelMap != undefined) {
      await imagePackerApi
        .packing(pixelMap, packOpts)
        .then((data: ArrayBuffer) => {
          const {directory, fileName} = this.processFilePath(uri);
          let filePath = directory + fileName + '-cache.jpg';
          let fd = fileIo.openSync(filePath, fileIo.OpenMode.READ_WRITE | fileIo.OpenMode.CREATE);
          fileIo.write(fd.fd, data);
          const cUri = 'file://' + filePath;
          this.diskCache.set(uri, true);
          this.ctx.rnInstance.postMessageToCpp('UPDATE_VIDEO_IMAGE', {
            uri: cUri,
          });
        });
    }

  }
  private processFilePath(filePath: string): {
    directory: string;
    fileName: string;
  } {
    // 移除可能存在的file://前缀
    const pathWithoutProtocol = filePath.replace(/^file:\/\//, '');

    // 找到最后一个斜杠的位置
    const lastSlashIndex = pathWithoutProtocol.lastIndexOf('/');

    // 提取目录部分（如/data/storage/el2/base/haps/entry/files/）
    const directory =
      lastSlashIndex !== -1
        ? pathWithoutProtocol.substring(0, lastSlashIndex + 1) // 保留末尾的斜杠
        : '';

    // 提取带扩展名的文件名（如test.jpg）
    const fileNameWithExt =
      lastSlashIndex !== -1
        ? pathWithoutProtocol.substring(lastSlashIndex + 1)
        : pathWithoutProtocol;

    // 提取不带扩展名的文件名（如test）
    const fileName = fileNameWithExt.split('.').shift() || '';
    return {
      directory,
      fileName
    };

  }
  /**
   * called from cpp
   */
  protected getPrefetchResult(uri: string): string | undefined {
    return this.imageLoader.getPrefetchResult(uri);
  }

  public getConstants() {
    return {}
  }

  public async getSize(uri: string): Promise<number[]> {
    if (uri && uri.length > 0) {
      const imageSource = await this.imageLoader.getImageSource(uri)
      const imageInfo = await imageSource.getImageSource().getImageInfo()
      return [imageInfo.size.width, imageInfo.size.height]
    } else {
      throw 'Cannot get the size of an image for an empty URI'
    }
  }

  public async getSizeWithHeaders(uri: string, headers: Object): Promise<{
    width: number,
    height: number
  } & Record<string, any>> {
    let srcHeaders = headers as Record<string, any>
    let destHeaders: Record<string, any> = {}

    if (srcHeaders['crossOrigin'] === 'use-credentials') {
      destHeaders['Access-Control-Allow-Credentials'] = 'true'
    }

    if (srcHeaders['referrerPolicy'] !== undefined) {
      destHeaders['Referrer-Policy'] = srcHeaders['referrerPolicy']
    }

    const imageSource = await this.imageLoader.getImageSource(uri, destHeaders)
    const imageInfo = await imageSource.getImageSource().getImageInfo()
    return Promise.resolve({ width: imageInfo.size.width, height: imageInfo.size.height })
  }

  public async prefetchImage(uri: string, requestId: number): Promise<boolean> {
    return this.imageLoader.prefetch(uri, requestId);
  }

  public abortPrefetch(requestId: number): void {
    this.imageLoader.abortPrefetch(requestId)
  }

  public prefetchImageWithMetadata(uri: string, queryRootName: string, rootTag: number): Promise<boolean> {
    this.ctx.logger.warn("ImageLoader::prefetchImageWithMetadata is not supported")
    return Promise.resolve(false)
  }

  public queryCache(uris: Array<string>): Promise<Object> {
    const cachedUriEntries = uris.map(uri =>
      [uri, this.imageLoader.queryCache(uri)]
    ).filter(([_uri, value]) => value !== undefined);
    const cachedUriMap = Object.fromEntries(cachedUriEntries)
    return Promise.resolve(cachedUriMap)
  }

  public async getRemoteImageSource(uri:string): Promise<RemoteImageSource> {
    try {
      const imageSource = await this.imageLoader.getImageSource(uri);
      return imageSource;
    }
    catch (e) {
      if (!(e instanceof RemoteImageLoaderError) && e instanceof Object && e.message) {
        throw new RemoteImageLoaderError(`Failed to load the image: ${e.message}`);
      }
      if (typeof e === 'string') {
        throw new RemoteImageLoaderError(e);
      }
      throw e;
    }
  }

  public async getImageSource(uri: string): Promise<image.ImageSource> {
    return (await this.getRemoteImageSource(uri)).getImageSource()
  }

  public async getPixelMap(uri: string): Promise<image.PixelMap> {
    try {
      return await this.imageLoader.getPixelMap(uri);
    }
    catch (e) {
      if (!(e instanceof RemoteImageLoaderError) && e instanceof Object && e.message) {
        throw new RemoteImageLoaderError(`Failed to load the image: ${e.message}`);
      }
      if (typeof e === 'string') {
        throw new RemoteImageLoaderError(e);
      }
      throw e;
    }
  }

}
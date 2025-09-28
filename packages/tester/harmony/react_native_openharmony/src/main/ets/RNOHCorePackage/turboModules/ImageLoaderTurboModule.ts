/**
 * Copyright (c) 2024 Huawei Technologies Co., Ltd.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

import { UITurboModule } from '../../RNOH/TurboModule';
import {
  RemoteImageDiskCache,
  RemoteImageLoader, RemoteImageMemoryCache
} from '../../RemoteImageLoader';
import { UITurboModuleContext } from '../../RNOH/RNOHContext';
import image from '@ohos.multimedia.image';
import {fileIo} from '@kit.CoreFileKit';
import {media} from '@kit.MediaKit';

export class ImageLoaderTurboModule extends UITurboModule {
  static NAME = "ImageLoader" as const

  private imageLoader: RemoteImageLoader
  private videoImageLoader: RemoteImageLoader
  private fd: number | undefined = 1
  private diskCache: RemoteImageDiskCache
  private cacheDir: string
  private imageSuffix = '.jpg'

  constructor(protected ctx: UITurboModuleContext) {
    super(ctx)
    this.imageLoader = new RemoteImageLoader(
      new RemoteImageMemoryCache(128), new RemoteImageDiskCache(128, `${ctx.uiAbilityContext.cacheDir}/rn_image_cache`),
      ctx.uiAbilityContext, ({ remoteUri, fileUri }) => {
      ctx.rnInstance.postMessageToCpp('UPDATE_IMAGE_SOURCE_MAP', {
        remoteUri,
        fileUri,
      });
    })
    this.cacheDir = `${ctx.uiAbilityContext.cacheDir}/rn_video_image_cache`;
    this.diskCache = new RemoteImageDiskCache(128, this.cacheDir);
  }
    // 获取缩略图
  protected fetchVideoImage(uri: string): void {
    if (this.diskCache.has(uri, this.imageSuffix)) {
      const filePath = this.getCacheFilePath(uri);
      this.ctx.rnInstance.postMessageToCpp('UPDATE_VIDEO_IMAGE', {
        cacheDir: this.cacheDir,
        uri: filePath,
        suffix: this.imageSuffix
      });
    }else {
      this.getVideoImage(uri);
    }
  }
  // 提取公共方法：生成缓存文件路径
  private getCacheFilePath(uri: string): string {
    const filePath = this.diskCache.getVideoImagePath(uri) + this.imageSuffix;
    return filePath;
  }
  protected async getVideoImage(uri) {
    try {
      // 如果存在已经截图的第一帧图片，则直接向c侧发送消息
      if (this.diskCache.has(uri, this.imageSuffix)) {
        const filePath = this.getCacheFilePath(uri);
        this.ctx.rnInstance.postMessageToCpp('UPDATE_VIDEO_IMAGE', {
          cacheDir: this.cacheDir,
          uri: filePath,
          suffix: this.imageSuffix
        });
        return;
      }
      let fd;
      // 获取视频的metadata，用来处理生成图片的宽高 start
      let avMetadataExtractor = await media.createAVMetadataExtractor();
      fd = fileIo.openSync(uri, fileIo.OpenMode.READ_ONLY);
      this.fd = fd;
      avMetadataExtractor.fdSrc = fd;
      let metadata = await avMetadataExtractor.fetchMetadata();
      avMetadataExtractor.release();
      // end
      // 创建AVImageGenerator对象。
      let avImageGenerator: media.AVImageGenerator = await media.createAVImageGenerator();
      // 设置fdSrc。
      avImageGenerator.fdSrc = fd;
      // 初始化入参。
      let timeUs: number = 1000;
      let queryOption: media.AVImageQueryOptions = media.AVImageQueryOptions.AV_IMAGE_QUERY_NEXT_SYNC;
      let param: media.PixelMapParams = {
        width : Number(metadata.videoWidth) || 100,
        height : Number(metadata.videoHeight) || 100,
      };
      // 获取缩略图（promise模式）。
      let pixelMap = await avImageGenerator.fetchFrameByTime(
        timeUs,
        queryOption,
        param,
      );
      // 释放资源（promise模式）。
      avImageGenerator.release();
      let imagePackerApi: image.ImagePacker = image.createImagePacker();
      let packOpts: image.PackingOption = {format: 'image/jpeg', quality: 100};
      if (pixelMap != undefined) {
        await imagePackerApi
          .packing(pixelMap, packOpts)
          .then(async (data: ArrayBuffer) => {
            const filePath = this.getCacheFilePath(uri);
            let fd = fileIo.openSync(filePath, fileIo.OpenMode.READ_WRITE | fileIo.OpenMode.CREATE);
            await fileIo.write(fd.fd, data);
            this.diskCache.set(uri);
            this.ctx.rnInstance.postMessageToCpp('UPDATE_VIDEO_IMAGE', {
              cacheDir: this.cacheDir,
              uri: filePath,
              suffix: this.imageSuffix
            });
          });
      }
    } catch (e) {
      console.log(JSON.stringify(e))
    }
  }
  /**
   * called from cpp
   */
  protected getPrefetchResult(uri: string): string | undefined {
    return this.imageLoader.getPrefetchResult(uri);
  }

  public abortRequest(requestId: number): void {
    this.imageLoader.abortRequest(requestId)
  }

  public getConstants() {
    return {}
  }

  public async getSize(uri: string): Promise<{
    width: number,
    height: number
  }> {
    if (uri && uri.length > 0) {
      const imageSource = await this.imageLoader.getImageSource(uri)
      const imageInfo = await imageSource.getImageSource().getImageInfo()
      return { width: imageInfo.size.width, height: imageInfo.size.height }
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

  public async prefetchImage(uri: string, requestId: number = 0): Promise<boolean> {
    return this.imageLoader.prefetch(uri, requestId).catch(err => {
      if (err?.code === 'E_PREFETCH_ABORT') {
        return false;
      }
      return Promise.reject(err);
    });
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
}
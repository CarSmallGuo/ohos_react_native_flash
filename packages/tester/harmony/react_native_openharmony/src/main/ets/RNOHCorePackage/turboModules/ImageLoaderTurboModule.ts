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
  private diskCache: RemoteImageDiskCache
  private cacheDir: string
  private static readonly VIDEO_FORMATS: string[] = [
    ".mp4", ".mov", ".avi", ".mpeg", ".mpg", ".mkv", ".flv", ".wmv",
    ".m2ts", ".vob", ".ts", ".webm", ".m3u8", ".mpd", ".3gp", ".3g2",
    ".rm", ".rmvb", ".f4v", ".mxf"
  ];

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
    this.cacheDir = `${ctx.uiAbilityContext.cacheDir}/rn_video_thumbnail_cache`;
    this.diskCache = new RemoteImageDiskCache(128, this.cacheDir);
  }
  protected fetchVideoImage(uri: string): string {
    if (this.diskCache.has(uri)) {
      return this.getCacheFilePath(uri);
    }else {
      this.getVideoImage(uri);
      return 'pending';
    }
  }
  private getCacheFilePath(uri: string): string {
    const filePath = this.diskCache.getVideoImagePath(uri);
    return filePath;
  }
  protected async getVideoImage(uri) {
    try {
      let fd;
      let avMetadataExtractor = await media.createAVMetadataExtractor();
      fd = fileIo.openSync(uri, fileIo.OpenMode.READ_ONLY);
      this.fd = fd;
      avMetadataExtractor.fdSrc = fd;
      let metadata = await avMetadataExtractor.fetchMetadata();
      avMetadataExtractor.release();
      let avImageGenerator: media.AVImageGenerator = await media.createAVImageGenerator();
      avImageGenerator.fdSrc = fd;
      let timeUs: number = 1000;
      let queryOption: media.AVImageQueryOptions = media.AVImageQueryOptions.AV_IMAGE_QUERY_NEXT_SYNC;
      let param: media.PixelMapParams = {
        width : Number(metadata.videoWidth) || 100,
        height : Number(metadata.videoHeight) || 100,
      };
      let pixelMap = await avImageGenerator.fetchFrameByTime(
        timeUs,
        queryOption,
        param,
      );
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
            this.ctx.rnInstance.postMessageToCpp('UPDATE_IMAGE_SOURCE_MAP', {
              remoteUri: uri,
              fileUri: filePath,
            });
          });
      }
    } catch (e) {
      console.log(JSON.stringify(e))
    }
  }
  private endsWithIgnoreCase(str: string, suffix: string): boolean {
    if (str.length < suffix.length) return false;
    const strSuffix = str.slice(-suffix.length).toLowerCase();
    return strSuffix === suffix.toLowerCase();
  }

  private isVideoUri(uri: string): boolean {
    if (!uri) return false; 
    
    const paramIndex = uri.indexOf('?');
    const cleanUri = paramIndex === -1 ? uri : uri.substring(0, paramIndex);

    return ImageLoaderTurboModule.VIDEO_FORMATS.some(format =>
      this.endsWithIgnoreCase(cleanUri, format)
    );
  }
  /**
   * called from cpp
   */
  protected getPrefetchResult(uri: string): string | undefined {
    if (this.isVideoUri(uri)) {
      return this.fetchVideoImage(uri);
    }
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
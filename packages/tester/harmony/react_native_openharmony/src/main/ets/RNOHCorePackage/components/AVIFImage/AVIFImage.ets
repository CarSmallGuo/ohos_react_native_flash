/**
 * Copyright (c) 2026 Huawei Technologies Co., Ltd.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

import image from '@ohos.multimedia.image';
import fs from '@ohos.file.fs';
import util from '@ohos.util';
import { fetchDataFromUrl } from '../../../RNOH/HttpRequestHelper';
import { ComponentBuilderContext, Descriptor, RNComponentContext } from '../../../RNOH';
import { RNViewBase } from '../RNViewBase';
import { ViewDynamicProps } from '../RNViewBase/types';
import { AvifAnimatedDecoder, createAvifAnimatedDecoder } from '../../../RemoteImageLoader/AvifHybridDecoder';

type AVIFImageDescriptor = Descriptor<'AVIFImage', ViewDynamicProps>;

@Builder
export function buildAVIFImage(ctx: ComponentBuilderContext) {
  RNAVIFImage({
    ctx: ctx.rnComponentContext,
    tag: ctx.tag,
  });
}

@Component
export struct RNAVIFImage {
  public static readonly NAME: string = 'AVIFImage';

  @Require ctx!: RNComponentContext;
  @Require tag: number = 0;

  @State private descriptor: AVIFImageDescriptor = {} as AVIFImageDescriptor;
  @State private pixelMap: image.PixelMap | undefined = undefined;
  @State private imageFit: ImageFit = ImageFit.Cover;

  private unregisterDescriptorChangesListener?: () => void = undefined;
  private base64Helper: util.Base64Helper = new util.Base64Helper();
  private decoder?: AvifAnimatedDecoder = undefined;
  private currentFrameIndex: number = 0;
  private completedLoopCount: number = 0;
  private maxLoops: number = Number.POSITIVE_INFINITY;
  private playbackTimerId: number | undefined = undefined;
  private generation: number = 0;
  private resolvedSourceUri?: string = undefined;

  aboutToAppear() {
    this.onDescriptorChange(this.ctx.descriptorRegistry.getDescriptor<AVIFImageDescriptor>(this.tag));
    this.unregisterDescriptorChangesListener = this.ctx.descriptorRegistry.subscribeToDescriptorChanges(this.tag, (descriptor) => {
      this.onDescriptorChange(descriptor as AVIFImageDescriptor);
    });
  }

  aboutToDisappear() {
    this.unregisterDescriptorChangesListener?.();
    this.stopPlaybackAndReleaseResources();
  }

  private onDescriptorChange(descriptor: AVIFImageDescriptor) {
    this.descriptor = descriptor;
    this.imageFit = this.resolveImageFit();

    const nextUri = this.resolveSourceUri();
    if (!nextUri || nextUri === this.resolvedSourceUri) {
      return;
    }
    this.resolvedSourceUri = nextUri;
    void this.startPlayback(nextUri);
  }

  private resolveSourceUri(): string | undefined {
    const rawProps = this.descriptor.rawProps as Record<string, unknown>;
    const source = rawProps['source'];
    if (!source) {
      return undefined;
    }
    if (Array.isArray(source)) {
      for (const sourceEntry of source) {
        if (sourceEntry && typeof sourceEntry === 'object') {
          const uri = (sourceEntry as Record<string, unknown>)['uri'];
          if (typeof uri === 'string' && uri.length > 0) {
            return uri;
          }
        }
      }
      return undefined;
    }
    if (typeof source === 'object') {
      const uri = (source as Record<string, unknown>)['uri'];
      if (typeof uri === 'string' && uri.length > 0) {
        return uri;
      }
    }
    return undefined;
  }

  private resolveImageFit(): ImageFit {
    const rawProps = this.descriptor.rawProps as Record<string, unknown>;
    const resizeMode = rawProps['resizeMode'];
    if (resizeMode === 'contain') {
      return ImageFit.Contain;
    }
    if (resizeMode === 'stretch') {
      return ImageFit.Fill;
    }
    if (resizeMode === 'center') {
      return ImageFit.None;
    }
    if (resizeMode === 'repeat') {
      return ImageFit.ScaleDown;
    }
    return ImageFit.Cover;
  }

  private async startPlayback(uri: string): Promise<void> {
    this.stopPlaybackAndReleaseResources();
    this.generation += 1;
    const currentGeneration = this.generation;

    try {
      const bytes = await this.loadBytesByUri(uri);
      if (currentGeneration !== this.generation) {
        return;
      }

      const decoder = await createAvifAnimatedDecoder(bytes);
      if (currentGeneration !== this.generation) {
        decoder.release();
        return;
      }

      this.decoder = decoder;
      const animatedInfo = decoder.getAnimatedInfo();
      this.currentFrameIndex = 0;
      this.completedLoopCount = 0;
      this.maxLoops = animatedInfo.repetitionCount > 0
        ? animatedInfo.repetitionCount + 1
        : Number.POSITIVE_INFINITY;

      await this.renderFrame(this.currentFrameIndex, currentGeneration);

      if (animatedInfo.frameCount > 1) {
        this.scheduleNextFrame(currentGeneration, animatedInfo.frameDurations);
      }
    } catch (err) {
      this.ctx.logger.error(`AVIFImage failed to start playback: ${err}`);
    }
  }

  private scheduleNextFrame(generation: number, frameDurations: Array<number>) {
    if (generation !== this.generation || !this.decoder) {
      return;
    }

    const durationSec = frameDurations[this.currentFrameIndex] ?? 0.1;
    const delayMs = Math.max(16, Math.round(durationSec * 1000));
    this.playbackTimerId = setTimeout(() => {
      void this.advanceAndRenderFrame(generation, frameDurations);
    }, delayMs) as number;
  }

  private async advanceAndRenderFrame(generation: number, frameDurations: Array<number>) {
    if (generation !== this.generation || !this.decoder) {
      return;
    }

    const frameCount = this.decoder.getAnimatedInfo().frameCount;
    this.currentFrameIndex = (this.currentFrameIndex + 1) % frameCount;
    if (this.currentFrameIndex === 0) {
      this.completedLoopCount += 1;
      if (this.completedLoopCount >= this.maxLoops) {
        return;
      }
    }

    await this.renderFrame(this.currentFrameIndex, generation);
    this.scheduleNextFrame(generation, frameDurations);
  }

  private async renderFrame(frameIndex: number, generation: number): Promise<void> {
    if (generation !== this.generation || !this.decoder) {
      return;
    }

    const frame = this.decoder.decodeFrame(frameIndex);
    const options: image.InitializationOptions = {
      editable: false,
      pixelFormat: 3,
      size: {
        width: frame.width,
        height: frame.height,
      },
    };
    const nextPixelMap = await image.createPixelMap(frame.rgba, options);
    if (generation !== this.generation) {
      nextPixelMap.release();
      return;
    }

    const previousPixelMap = this.pixelMap;
    this.pixelMap = nextPixelMap;
    previousPixelMap?.release();
  }

  private stopPlaybackAndReleaseResources() {
    if (this.playbackTimerId !== undefined) {
      clearTimeout(this.playbackTimerId);
      this.playbackTimerId = undefined;
    }
    this.decoder?.release();
    this.decoder = undefined;
    this.currentFrameIndex = 0;
    this.completedLoopCount = 0;
    this.maxLoops = Number.POSITIVE_INFINITY;
    this.pixelMap?.release();
    this.pixelMap = undefined;
  }

  private async loadBytesByUri(uri: string): Promise<ArrayBuffer> {
    if (uri.startsWith('data:')) {
      const delimiterIndex = uri.indexOf(',');
      if (delimiterIndex === -1) {
        throw new Error('Invalid data URI');
      }
      const encodedPart = uri.slice(delimiterIndex + 1);
      const bytes = this.base64Helper.decodeSync(encodedPart);
      return bytes.buffer.slice(bytes.byteOffset, bytes.byteOffset + bytes.byteLength);
    }

    if (uri.startsWith('http://') || uri.startsWith('https://')) {
      const response = await fetchDataFromUrl(uri, { usingCache: true });
      return response.result;
    }

    if (uri.startsWith('asset://')) {
      const relativePath = uri.slice('asset://'.length);
      const rawFilePath = `assets/${relativePath}`;
      const bytes = this.ctx.uiAbilityContext.resourceManager.getRawFileContentSync(rawFilePath);
      return bytes.buffer.slice(bytes.byteOffset, bytes.byteOffset + bytes.byteLength);
    }

    const filePath = uri.startsWith('file://') ? uri.slice('file://'.length) : uri;
    const file = await fs.open(filePath, fs.OpenMode.READ_ONLY);
    try {
      const stat = await fs.stat(filePath);
      const bytes = new ArrayBuffer(stat.size);
      await fs.read(file.fd, bytes);
      return bytes;
    } finally {
      fs.close(file);
    }
  }

  build() {
    RNViewBase({ ctx: this.ctx, tag: this.tag }) {
      if (this.pixelMap) {
        Image(this.pixelMap)
          .width('100%')
          .height('100%')
          .objectFit(this.imageFit);
      }
    }
  }
}

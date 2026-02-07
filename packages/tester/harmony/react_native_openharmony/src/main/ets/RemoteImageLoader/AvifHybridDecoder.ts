/**
 * Copyright (c) 2024 Huawei Technologies Co., Ltd.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

import type { CJAvifDecoder, CJReturnValue, CustomLib } from '@cangjie-tpc/avifhybrid';

type AvifDecoderCtor = new () => CJAvifDecoder;

export type AvifFrame = {
  width: number;
  height: number;
  rgba: ArrayBuffer;
};

export type AvifAnimatedInfo = {
  frameCount: number;
  frameDurations: Array<number>;
  repetitionCount: number;
};

export class AvifAnimatedDecoder {
  public readonly width: number;
  public readonly height: number;
  public readonly frameCount: number;
  public readonly frameDurations: Array<number>;
  public readonly repetitionCount: number;

  constructor(private decoder: CJAvifDecoder, private released: boolean = false) {
    this.width = decoder.getWidth();
    this.height = decoder.getHeight();
    this.frameCount = decoder.getFrameCount();
    this.frameDurations = decoder.getFrameDurations() ?? [];
    this.repetitionCount = decoder.getRepetitionCount();
  }

  public decodeFrame(index: number): AvifFrame {
    this.assertNotReleased();
    const normalizedIndex = this.frameCount <= 0 ? 0 : (index % this.frameCount);
    const result: CJReturnValue = this.decoder.nthFrameffi(
      normalizedIndex,
      this.width,
      this.height,
    );
    if (!result?.issuccess || !result.color) {
      throw new Error(`Failed to decode AVIF frame. code=${result?.code ?? -1}`);
    }
    return {
      width: this.width,
      height: this.height,
      rgba: result.color,
    };
  }

  public getAnimatedInfo(): AvifAnimatedInfo {
    this.assertNotReleased();
    return {
      frameCount: this.frameCount,
      frameDurations: this.frameDurations,
      repetitionCount: this.repetitionCount,
    };
  }

  public release() {
    if (this.released) {
      return;
    }
    this.released = true;
    this.decoder.release();
  }

  private assertNotReleased() {
    if (this.released) {
      throw new Error('AVIF decoder has already been released');
    }
  }
}

const DATA_AVIF_REGEX = /^data:image\/avif(?:;[^,]*)?,/i;
const AVIF_URI_SUFFIX_REGEX = /\.avif($|[?#])/i;
let decoderCtorPromise: Promise<AvifDecoderCtor | undefined> | undefined;

async function getDecoderCtor(): Promise<AvifDecoderCtor | undefined> {
  if (!decoderCtorPromise) {
    decoderCtorPromise = (async () => {
      try {
        const mod = await import('@cangjie-tpc/avifhybrid') as unknown as CustomLib & Record<string, unknown>;
        const maybeCtor = mod?.CJAvifDecoder
          ?? (mod?.default as Record<string, unknown> | undefined)?.CJAvifDecoder;
        if (typeof maybeCtor === 'function') {
          return maybeCtor as unknown as AvifDecoderCtor;
        }
      } catch (_) {
      }
      return undefined;
    })();
  }
  return decoderCtorPromise;
}

function createDecoderOrThrow(decoderCtor: AvifDecoderCtor, bytes: ArrayBuffer): CJAvifDecoder {
  const decoder = new decoderCtor();
  if (decoder.isAvifImageffi(bytes) !== 1) {
    throw new Error('Input is not an AVIF image');
  }
  const handle = decoder.createWithThread(bytes, 0) ?? decoder.create(bytes);
  if (!handle) {
    throw new Error('Failed to create AVIF decoder');
  }
  if (decoder.getWidth() <= 0 || decoder.getHeight() <= 0) {
    decoder.release();
    throw new Error(`Invalid AVIF size: ${decoder.getWidth()}x${decoder.getHeight()}`);
  }
  return decoder;
}

export function isAvifUri(uri: string): boolean {
  if (!uri) {
    return false;
  }
  return DATA_AVIF_REGEX.test(uri) || AVIF_URI_SUFFIX_REGEX.test(uri);
}

export async function createAvifAnimatedDecoder(
  bytes: ArrayBuffer,
): Promise<AvifAnimatedDecoder> {
  const decoderCtor = await getDecoderCtor();
  if (!decoderCtor) {
    throw new Error('AVIF decoder module is unavailable');
  }
  const decoder = createDecoderOrThrow(decoderCtor, bytes);
  return new AvifAnimatedDecoder(decoder);
}

export async function decodeAvifToRGBA(
  bytes: ArrayBuffer,
): Promise<AvifFrame> {
  const decoder = await createAvifAnimatedDecoder(bytes);
  try {
    return decoder.decodeFrame(0);
  } finally {
    decoder.release();
  }
}

/**
 * Copyright (c) 2024 Huawei Technologies Co., Ltd.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

import type {
  CJAvifDecoder,
  CJReturnValue,
  CustomLib,
} from '@cangjie-tpc/avifhybrid';

type AvifDecoderCtor = new () => CJAvifDecoder;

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

export function isAvifUri(uri: string): boolean {
  if (!uri) {
    return false;
  }
  return DATA_AVIF_REGEX.test(uri) || AVIF_URI_SUFFIX_REGEX.test(uri);
}

export async function getAvifImageSize(
  bytes: ArrayBuffer,
): Promise<{ width: number; height: number }> {
  const Ctor = await getDecoderCtor();
  if (!Ctor) {
    throw new Error('AVIF decoder module is unavailable');
  }

  const decoder = new Ctor();
  let created = false;
  try {
    if (decoder.isAvifImageffi(bytes) !== 1) {
      throw new Error('Input is not an AVIF image');
    }
    const handle = decoder.createWithThread(bytes, 0) ?? decoder.create(bytes);
    created = !!handle;
    if (!created) {
      throw new Error('Failed to create AVIF decoder');
    }
    const width = decoder.getWidth();
    const height = decoder.getHeight();
    if (width <= 0 || height <= 0) {
      throw new Error(`Invalid AVIF size: ${width}x${height}`);
    }
    return { width, height };
  } finally {
    if (created) {
      decoder.release();
    }
  }
}

export async function decodeAvifToRGBA(bytes: ArrayBuffer): Promise<{
  width: number;
  height: number;
  rgba: ArrayBuffer;
}> {
  const Ctor = await getDecoderCtor();
  if (!Ctor) {
    throw new Error('AVIF decoder module is unavailable');
  }

  const decoder = new Ctor();
  let created = false;
  try {
    if (decoder.isAvifImageffi(bytes) !== 1) {
      throw new Error('Input is not an AVIF image');
    }

    const handle = decoder.createWithThread(bytes, 0) ?? decoder.create(bytes);
    created = !!handle;
    if (!created) {
      throw new Error('Failed to create AVIF decoder');
    }

    const width = decoder.getWidth();
    const height = decoder.getHeight();
    if (width <= 0 || height <= 0) {
      throw new Error(`Invalid AVIF size: ${width}x${height}`);
    }

    const result: CJReturnValue = decoder.decodeffi(bytes, width, height);
    if (!result?.issuccess || !result?.color) {
      throw new Error(`Failed to decode AVIF. code=${result?.code ?? -1}`);
    }
    return { width, height, rgba: result.color };
  } finally {
    if (created) {
      decoder.release();
    }
  }
}

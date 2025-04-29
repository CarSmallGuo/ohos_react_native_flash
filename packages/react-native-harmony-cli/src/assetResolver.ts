import type { AssetData } from 'metro';
import { get } from 'node:http';
import { console } from 'node:inspector';

export type Asset = AssetData;

/**
 * Keep this method in sync with the one use in @rnoh/react-native-harmony/Libraries/Image/AssetSourceResolver.harmony.ts.
 * Consider moving this file to its own NPM package if keeping those functions in sync becomes problematic.
 */
export function getAssetDestRelativePath(asset: Asset, scale: number): string {
  const fileName = getResourceIdentifier(asset, scale);
  return `${fileName}.${asset.type}`;
}

function getResourceIdentifier(asset: Asset, scale: number): string {
  const folderPath = getBasePath(asset);
  const scaleSuffix = scale > 1 ? `_${scale}x` : '';

  return `${folderPath}/${asset.name}`
    .toLowerCase()
    .replace(/\//g, '_')
    .replace(/([^a-z0-9_])/g, '')
    .replace(/^assets_/, '')
    .concat(scaleSuffix);
}

function getBasePath(asset: Asset): string {
  let basePath = asset.httpServerLocation;
  if (basePath[0] === '/') {
    basePath = basePath.substr(1);
  }
  return basePath;
}

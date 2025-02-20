import {
  getAssetDestRelativePath,
  Asset,
} from '@react-native-oh/react-native-harmony-cli/src/assetResolver';
import {
  getBasePath,
} from '@react-native/assets-registry/path-support';
import { Platform, PixelRatio } from 'react-native';
import { pickScale } from "react-native/Libraries/Image/AssetUtils"

type ResolvedAssetSource = {
  readonly __packager_asset: boolean;
  readonly width?: number;
  readonly height?: number;
  readonly uri: string;
  readonly scale: number;
};

function getAssetPath(asset: Asset): string {
  const assetDir = getBasePath(asset);
  const scale = pickScale(asset.scales, PixelRatio.get())
  return assetDir + '/' + asset.name + (scale > 1 ? `@${scale}x` : '') + '.' + asset.type;
}

class AssetSourceResolver {
  constructor(
    private serverUrl: string | undefined,
    private jsbundleUrl: string | undefined,
    private asset: Asset
  ) {}

  isLoadedFromServer(): boolean {
    return !!this.serverUrl;
  }

  public defaultAsset(): ResolvedAssetSource {
    if (this.isLoadedFromServer()) {
      return this.assetServerURL();
    }

    return {
      __packager_asset: this.asset.__packager_asset,
      uri: `asset://${getAssetDestRelativePath(this.asset)}`,
      scale: 1,
      width: this.asset.width,
      height: this.asset.height,
    };
  }

  /**
   * Returns an absolute URL which can be used to fetch the asset
   * from the devserver
   */
  assetServerURL(): ResolvedAssetSource {
    if (!this.serverUrl) {
      throw new Error('need server to load from');
    }

    return this.fromSource(
      this.serverUrl +
      getAssetPath(this.asset) +
        '?platform=' +
        Platform.OS +
        '&hash=' +
        this.asset.hash,
    );
  }

  fromSource(source: string): ResolvedAssetSource {
    const scale = pickScale(this.asset.scales, PixelRatio.get())

    return {
      __packager_asset: true,
      width: this.asset.width * scale,
      height: this.asset.height * scale,
      uri: source,
      scale,
    };
  }
}

module.exports = AssetSourceResolver;

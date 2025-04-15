/**
 * Copyright (c) 2024 Huawei Technologies Co., Ltd.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

import type { UITurboModuleContext, SafeAreaInsets } from "../../RNOH/ts";
import { UITurboModule } from "../../RNOH/ts";
import { StatusBarTurboModule } from "./StatusBarTurboModule"


export interface StatusBarStatusProvider {
  isStatusBarHidden(): boolean
}

export class SafeAreaTurboModule extends UITurboModule {
  public static readonly NAME = 'SafeAreaTurboModule';

  private initialInsets: SafeAreaInsets

  static async create(ctx: UITurboModuleContext, statusBarTurboModule: StatusBarTurboModule) {
    return new SafeAreaTurboModule(ctx, statusBarTurboModule)
  }

  constructor(ctx: UITurboModuleContext, statusBarTurboModule: StatusBarTurboModule) {
    super(ctx)
    this.initialInsets = ctx.safeAreaInsetsProvider.safeAreaInsets;
    ctx.safeAreaInsetsProvider.eventEmitter.subscribe("SAFE_AREA_INSETS_CHANGE", this.onSafeAreaChange.bind(this))
    // Hiding/Showing StatusBar is reflected immediately in SafeAreaView
    statusBarTurboModule.subscribe("SYSTEM_BAR_VISIBILITY_CHANGE", () => ctx.safeAreaInsetsProvider.onSafeAreaChange())
  }

  private onSafeAreaChange(insets: SafeAreaInsets) {
    this.ctx.rnInstance.emitDeviceEvent("SAFE_AREA_INSETS_CHANGE", insets);
    this.ctx.rnInstance.postMessageToCpp("SAFE_AREA_INSETS_CHANGE", insets);
  }

  public getInitialInsets(): SafeAreaInsets {
    return this.initialInsets
  }
}

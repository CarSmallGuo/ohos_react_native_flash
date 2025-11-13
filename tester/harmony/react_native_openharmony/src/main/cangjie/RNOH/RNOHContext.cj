package reactnative_ohcj.RNOH

import ohos.ability.*
import ohos.ark_interop_helper.*

public class RNOHContext {
    public let stageContext: ?StageContext
    public let uiAbilityContext: ?UIAbilityContext
    public let cacheDir: String

    public init(stageContext!: StageContext, uiAbilityContext!: UIAbilityContext, cacheDir!: String) {
        this.stageContext = stageContext
        this.uiAbilityContext = uiAbilityContext
        this.cacheDir = cacheDir
    }
}
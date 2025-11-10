package reactnative_ohcj.RNOH

import ohos.ability.*
import ohos.ark_interop_helper.*

public class RNOHContext {
    let _stageContext: ?StageContext
    let _uiAbilityContext: ?UIAbilityContext
    let _cacheDir: String

    public init(stageContext!: StageContext, uiAbilityContext!: UIAbilityContext, cacheDir!: String) {
        _stageContext = stageContext
        _uiAbilityContext = uiAbilityContext
        _cacheDir = cacheDir
    }

    public prop stageContext: StageContext {
        get() {
            _stageContext.getOrThrow()
        }
    }

    public prop uiAbilityContext: UIAbilityContext {
        get() {
            _uiAbilityContext.getOrThrow()
        }
    }

    public prop cacheDir: String {
        get(){
            _cacheDir
        }
    }
}
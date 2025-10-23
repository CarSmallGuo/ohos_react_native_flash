package reactnative_ohcj.RNOH

import ohos.ability.*
import ohos.ark_interop_helper.*

public class RNOHContext {
    let _stageContext: ?StageContext
    let _uiAbilityContext: ?UIAbilityContext

    public init(stageContext!: StageContext, uiAbilityContext!: UIAbilityContext) {
        _stageContext = stageContext
        _uiAbilityContext = uiAbilityContext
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
}
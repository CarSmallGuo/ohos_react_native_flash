#pragma once

#include "RNOH/ArkTSTurboModule.h"

namespace rnoh {

class JSI_EXPORT RNCAsyncStorage : public ArkTSTurboModule {
public:
    RNCAsyncStorage(const ArkTSTurboModule::Context ctx, const std::string name);
};

} // namespace rnoh